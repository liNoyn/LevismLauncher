package cli

import (
	"bytes"
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"strconv"
	"strings"

	"github.com/liteldev/LeviLauncher/internal/fsx"
	"github.com/liteldev/LeviLauncher/internal/utils"
)

func init() {
	for _, on := range []bool{true, false} {
		word, summary := "enable", "turn packs on, for all worlds or in one"
		if !on {
			word, summary = "disable", "turn packs off without removing them"
		}
		Register(&Command{
			Path:    "pack " + word,
			Summary: summary,
			Args:    "<pack>...",
			Description: `Without --world this changes the global resources of the player, as in the
game's settings; only resource packs can be global. With --world it changes
the resource and behavior packs of that world. The settings of a pack that
is turned off (its place and its subpack) are kept for when it is turned on
again. Asks for confirmation while Minecraft is running on this data.`,
			Examples: []string{"pack " + word + ` "Faithful 32x"`, "pack " + word + ` "Ore Boost" --world abc123= -p Steve`},
			Flags:    []*Flag{StringFlag("world", "", "<world>", "only in this world (ID or unique name)")},
			MinArgs:  1, MaxArgs: Unlimited,
			Run: func(c *Ctx) error { return runPackToggle(c, on) },
		})
	}
}

// packListFile is the file with the active packs of a kind: of the player,
// or of the world in worldDir.
func packListFile(playerDir, worldDir, kind string) string {
	switch {
	case worldDir != "" && (kind == packKindResource || kind == packKindBehavior):
		return filepath.Join(worldDir, "world_"+kind+"_packs.json")
	case worldDir == "" && playerDir != "" && kind == packKindResource:
		return filepath.Join(playerDir, "global_resource_packs.json")
	}
	return ""
}

// activePack is an entry of such a file. Fields this launcher does not know
// are kept.
type activePack map[string]json.RawMessage

func (p activePack) id() string {
	var id string
	_ = json.Unmarshal(p["pack_id"], &id)
	return id
}

func packReadActive(path string) ([]activePack, error) {
	b, err := os.ReadFile(path)
	if os.IsNotExist(err) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	b = utils.JsonCompatBytes(b)
	if len(bytes.TrimSpace(b)) == 0 {
		return nil, nil
	}
	var out []activePack
	if err := json.Unmarshal(b, &out); err != nil {
		return nil, err
	}
	return out, nil
}

func packIndex(list []activePack, uuid string) int {
	return slices.IndexFunc(list, func(p activePack) bool { return strings.EqualFold(p.id(), uuid) })
}

func packWriteJSON(path string, v any) error {
	b, err := json.MarshalIndent(v, "", "\t")
	if err != nil {
		return err
	}
	return fsx.WriteFileAtomic(path, append(b, '\n'), 0o644)
}

// packTurnedOff is what is kept of a pack that was turned off.
type packTurnedOff struct {
	Entry activePack `json:"entry"`
	Index int        `json:"index"`
}

// packToggleIn turns packs on or off in one file, and returns the UUIDs
// that changed.
func packToggleIn(path string, packs []packEntry, on bool) ([]string, error) {
	list, err := packReadActive(path)
	if err != nil {
		return nil, err
	}
	offPath := path + "_levioff"
	off := map[string]packTurnedOff{}
	if b, err := os.ReadFile(offPath); err == nil {
		_ = json.Unmarshal(b, &off)
	}
	var changed []string
	for _, p := range packs {
		key, at := strings.ToLower(p.UUID), packIndex(list, p.UUID)
		if on == (at >= 0) {
			continue
		}
		changed = append(changed, p.UUID)
		if !on {
			off[key] = packTurnedOff{Entry: list[at], Index: at}
			list = slices.Delete(list, at, at+1)
			continue
		}
		// The first pack of the list is on top, where the game puts a pack
		// that is turned on.
		entry, index := activePack{}, 0
		if was, ok := off[key]; ok && was.Entry != nil {
			entry, index = was.Entry, max(0, min(was.Index, len(list)))
			delete(off, key)
		}
		entry["pack_id"], _ = json.Marshal(p.UUID)
		entry["version"], _ = json.Marshal(packVersionValue(p.Version))
		list = slices.Insert(list, index, entry)
	}
	if len(changed) == 0 {
		return nil, nil
	}
	if old, err := os.ReadFile(path); err == nil {
		if _, err := os.Stat(path + "_leviold"); os.IsNotExist(err) {
			if err := fsx.WriteFileAtomic(path+"_leviold", old, 0o644); err != nil {
				return nil, err
			}
		}
	}
	// First what was turned off, so that an error in between loses nothing.
	if err := packWriteJSON(offPath, off); err != nil {
		return nil, err
	}
	return changed, packWriteJSON(path, append([]activePack{}, list...))
}

// packVersionValue is a dotted version as the game writes it: [1, 2, 0].
func packVersionValue(version string) any {
	parts := strings.Split(version, ".")
	out := make([]int, 0, 3)
	for _, p := range parts {
		n, err := strconv.Atoi(p)
		if err != nil {
			return version
		}
		out = append(out, n)
	}
	for len(out) < 3 {
		out = append(out, 0)
	}
	return out
}

// packActiveScope finds the player's folder and the world of --world.
func packActiveScope(c *Ctx, inst Instance) (playerDir, worldDir string, player Player, err error) {
	if player, err = c.ResolvePlayer(inst); err != nil {
		return "", "", player, err
	}
	roots := contentRoots(inst)
	playerDir = contentPlayerDir(roots, player.ID, "minecraftpe")
	if ref := strings.TrimSpace(c.String("world")); ref != "" {
		w, err := worldFind(worldScan(contentPlayerDir(roots, player.ID, "minecraftWorlds")), ref, inst.Name)
		if err != nil {
			return "", "", player, err
		}
		worldDir = w.Path
	}
	return playerDir, worldDir, player, nil
}

// packMarkEnabled sets Enabled of the packs that can be turned on and off.
func packMarkEnabled(playerDir, worldDir string, packs []packEntry) error {
	lists := map[string][]activePack{}
	for i := range packs {
		path := packListFile(playerDir, worldDir, packs[i].Kind)
		if path == "" || packs[i].UUID == "" {
			continue
		}
		list, ok := lists[path]
		if !ok {
			var err error
			if list, err = packReadActive(path); err != nil {
				return Errorf(ExitFailure, "ERR_READ_FILE", "cannot read %s: %v", path, err)
			}
			lists[path] = list
		}
		on := packIndex(list, packs[i].UUID) >= 0
		packs[i].Enabled = &on
	}
	return nil
}

func runPackToggle(c *Ctx, on bool) error {
	inst, err := c.ResolveInstance("")
	if err != nil {
		return err
	}
	playerDir, worldDir, player, err := packActiveScope(c, inst)
	if err != nil {
		return err
	}
	packs, err := packFindAll(packScan(inst, player.ID), c.Args, inst.Name, true)
	if err != nil {
		return err
	}
	byFile := map[string][]packEntry{}
	var files []string
	for _, p := range packs {
		path := packListFile(playerDir, worldDir, p.Kind)
		if path == "" || p.UUID == "" {
			e := UsageError("%s cannot be turned on or off here", packLabel(p))
			if p.Kind == packKindBehavior {
				e = e.WithHint("behavior packs belong to a world: pass --world")
			}
			return e
		}
		if byFile[path] == nil {
			files = append(files, path)
		}
		byFile[path] = append(byFile[path], p)
	}
	// The game reads these files when it starts, and writes them when its
	// own settings change.
	if pids := contentRunningPIDs(inst); len(pids) > 0 {
		if err := c.Confirm(fmt.Sprintf("Minecraft is running (PID %s) with the same data. The change takes effect when the game is started again, and is lost when the packs are changed in the running game. Change the packs anyway?", joinInts(pids))); err != nil {
			return err
		}
	}
	status := "disabled"
	if on {
		status = "enabled"
	}
	b := newContentBatch(c, len(packs), status)
	for _, path := range files {
		changed, err := packToggleIn(path, byFile[path], on)
		for _, p := range byFile[path] {
			it := contentItem{Item: p.ID, ID: p.ID, Name: p.Name, Kind: p.Kind, qid: p.ID}
			switch {
			case err != nil:
				it.err = Errorf(ExitFailure, "ERR_WRITE_FILE", "cannot change %s: %v", path, err)
			case slices.Contains(changed, p.UUID):
				it.Status, it.line = status, fmt.Sprintf("%s %s", status, packLabel(p))
			default:
				it.Status, it.line = "unchanged", fmt.Sprintf("%s is already %s", packLabel(p), status)
			}
			b.add(it)
		}
	}
	return b.finish()
}
