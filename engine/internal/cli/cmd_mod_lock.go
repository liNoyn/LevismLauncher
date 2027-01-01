package cli

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"slices"

	"github.com/liteldev/LeviLauncher/internal/apppath"
	"github.com/liteldev/LeviLauncher/internal/fsx"
	"github.com/liteldev/LeviLauncher/internal/modindex"
)

func init() {
	args := func(on bool) func(*Ctx) error { return func(c *Ctx) error { return runModLock(c, on) } }
	Register(&Command{
		Path:    "mod lock",
		Summary: "keep mods at their version",
		Args:    "<mod>...",
		Description: `A locked mod is left out of 'mod update' and is not reported as outdated.
It can still be changed with 'mod install <mod>@<version>'. The LeviLauncher
window does not know these locks.`,
		Examples: []string{"mod lock LiteLDev/LegacyMoney", "mod lock Lamium -i Survival"},
		MinArgs:  1, MaxArgs: Unlimited,
		Run: args(true),
	})
	Register(&Command{
		Path:     "mod unlock",
		Summary:  "let 'mod update' update mods again",
		Args:     "<mod>...",
		Examples: []string{"mod unlock LiteLDev/LegacyMoney"},
		MinArgs:  1, MaxArgs: Unlimited,
		Run: args(false),
	})
}

func modLocksPath(inst Instance) string {
	return filepath.Join(apppath.InstanceStateDir(inst.Dir), "locked-mods.json")
}

// modReadLocks returns the lookup keys of the locked packages.
func modReadLocks(inst Instance) ([]string, error) {
	b, err := os.ReadFile(modLocksPath(inst))
	if os.IsNotExist(err) {
		return nil, nil
	}
	var keys []string
	if err == nil {
		err = json.Unmarshal(b, &keys)
	}
	if err != nil {
		return nil, Errorf(ExitFailure, "ERR_READ_FILE", "cannot read the locked mods of %s: %v", inst.Name, err)
	}
	return keys, nil
}

// packageOf is the catalogue package a mod reference stands for, or "".
func (t modTarget) packageOf() string {
	switch {
	case t.group != nil:
		return t.group.Identifier
	case t.item != nil && t.item.State.Source == modindex.SourceUnique:
		return t.item.State.Identifier
	}
	return t.packageID
}

func runModLock(c *Ctx, on bool) error {
	inst, err := c.ResolveInstance("")
	if err != nil {
		return err
	}
	if err := modRequireGDK(inst); err != nil {
		return err
	}
	v, err := modLoadView(c, inst, true, false, false)
	if err != nil {
		return err
	}
	targets, err := v.resolveMods(c, c.Args)
	if err != nil {
		return err
	}
	keys, err := modReadLocks(inst)
	if err != nil {
		return err
	}
	b := newModBatch(c, len(targets))
	for _, t := range targets {
		id := t.packageOf()
		if id == "" {
			b.fail(t.label(), Errorf(ExitUsage, "ERR_NOT_IN_CATALOG", "%s is not a mod of the catalogue, so it is never updated", t.label()))
			continue
		}
		key, status := modindex.LookupKey(id), "unlocked"
		keys = slices.DeleteFunc(keys, func(k string) bool { return k == key })
		if on {
			keys, status = append(keys, key), "locked"
		}
		b.ok(modBatchResult{Item: t.label(), Status: status}, t.label(), fmt.Sprintf("%s %s", status, t.label()))
	}
	slices.Sort(keys)
	data, err := json.Marshal(append([]string{}, keys...))
	if err == nil {
		err = fsx.WriteFileAtomic(modLocksPath(inst), data, 0o644)
	}
	if err != nil {
		return Errorf(ExitFailure, "ERR_WRITE_FILE", "cannot save the locked mods of %s: %v", inst.Name, err)
	}
	return b.done()
}
