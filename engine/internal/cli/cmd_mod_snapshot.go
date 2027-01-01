package cli

import (
	"context"
	"errors"
	"fmt"
	"io"

	"github.com/liteldev/LeviLauncher/internal/modsnap"
	"github.com/liteldev/LeviLauncher/internal/pkgmgr"
)

func init() {
	Register(&Command{
		Path:    "mod snapshots",
		Summary: "list the kept copies of an instance's mods",
		Description: fmt.Sprintf(`Commands that change mods keep a copy of them first when they are given
--snapshot. The newest %d copies are kept. 'mod rollback' brings one back.`, modsnap.Keep),
		Examples: []string{"mod snapshots -i Survival"},
		Run:      runModSnapshots,
	})
	Register(&Command{
		Path:    "mod rollback",
		Summary: "bring the mods back to a kept copy",
		Args:    "<id>",
		Description: `Puts the mods, their settings, whether they are on, and LeviLamina back as
they were (see 'mod snapshots' for the ids). What the mods wrote while the
game ran, worlds and packs stay as they are now. The mods as they are now are
kept as a copy first, so this can be undone as well. The game must not run.`,
		Examples: []string{"mod rollback 20270101-120000 -i Survival"},
		MinArgs:  1, MaxArgs: 1,
		Run: runModRollback,
	})
	Register(&Command{
		Path:     "mod forget",
		Summary:  "delete kept copies of an instance's mods",
		Args:     "<id>...",
		Examples: []string{"mod forget 20270101-120000 --yes"},
		MinArgs:  1, MaxArgs: Unlimited,
		Run: runModForget,
	})
}

func snapshotFlag() *Flag {
	return BoolFlag("snapshot", "", "keep a copy of the mods first, for 'mod rollback'")
}

func snapshotError(err error) error {
	switch {
	case errors.Is(err, context.Canceled):
		return err
	case errors.Is(err, modsnap.ErrNoOriginal):
		return Errorf(ExitConflict, "ERR_SNAPSHOT_NO_ORIGINAL", "%v", err)
	case errors.Is(err, modsnap.ErrNotFound):
		return Errorf(ExitNotFound, "ERR_SNAPSHOT_NOT_FOUND", "%v", err)
	}
	return Errorf(ExitFailure, "ERR_SNAPSHOT_FAILED", "the mods could not be saved or brought back: %v", err)
}

func createSnapshot(c *Ctx, inst Instance, reason string, changes []modsnap.Change) (info modsnap.Info, err error) {
	p := c.Progress()
	p.Phase("Keeping a copy of the mods of %s", inst.Name)
	defer p.Done()
	err = pkgmgr.WithInstanceLock(c.Context(), inst.Dir, func(dir string) error {
		info, err = modsnap.Create(c.Context(), dir, reason, changes, func(done, total int64) { p.Bytes(done, total) })
		return err
	})
	return info, err
}

// snapshotBefore keeps a copy of the mods of inst when --snapshot is given,
// once per command. Call done after the change: a copy of what did not change
// is of no use and is removed again.
func snapshotBefore(c *Ctx, inst Instance, reason string, changes ...modsnap.Change) (done func(), err error) {
	if !c.Bool("snapshot") || c.snapshotted {
		return func() {}, nil
	}
	info, err := createSnapshot(c, inst, reason, changes)
	if err != nil {
		if c.Context().Err() != nil {
			return nil, c.Context().Err()
		}
		return nil, snapshotError(err)
	}
	c.snapshotted = true
	return func() {
		var err error
		if modsnap.Unchanged(context.Background(), inst.Dir, info.ID) {
			err = modsnap.Delete(inst.Dir, info.ID)
		} else {
			err = modsnap.Prune(inst.Dir, modsnap.Keep)
		}
		if err != nil {
			c.Verbosef("cannot remove an old copy of the mods: %v", err)
		}
	}, nil
}

func runModSnapshots(c *Ctx) error {
	inst, err := c.ResolveInstance("")
	if err != nil {
		return err
	}
	list, err := modsnap.List(inst.Dir)
	if err != nil {
		return snapshotError(err)
	}
	ids := make([]string, len(list))
	for i, s := range list {
		ids[i] = s.ID
	}
	return c.Render(list, ids, func(w io.Writer) error {
		if len(list) == 0 {
			c.Notice("No copies of the mods of %s.", inst.Name)
			return nil
		}
		rows := make([][]string, len(list))
		for i, s := range list {
			rows[i] = []string{s.ID, Ago(s.Created), s.Reason, fmt.Sprint(s.Mods), Size(s.Size)}
		}
		return Table(w, []string{"ID", "CREATED", "BEFORE", "MODS", "SIZE"}, rows)
	})
}

func runModRollback(c *Ctx) error {
	inst, err := c.ResolveInstance("")
	if err != nil {
		return err
	}
	if err := giNotRunning(inst, "the mods"); err != nil {
		return err
	}
	list, err := modsnap.List(inst.Dir)
	if err != nil {
		return snapshotError(err)
	}
	var target *modsnap.Info
	for i := range list {
		if list[i].ID == c.Arg(0) {
			target = &list[i]
		}
	}
	if target == nil {
		return snapshotError(modsnap.ErrNotFound)
	}
	if err := c.Confirm(fmt.Sprintf("Bring the mods of %s back to %s?", inst.Name, target.Created.Local().Format("2006-01-02 15:04"))); err != nil {
		return err
	}
	// The way back from here. Older copies are removed only afterwards: the
	// one to restore may be the oldest.
	before := modsnap.Info{}
	for _, s := range list {
		if modsnap.Unchanged(c.Context(), inst.Dir, s.ID) {
			before = s // kept already
			break
		}
	}
	created := before.ID == ""
	if created {
		if before, err = createSnapshot(c, inst, "restore", nil); err != nil {
			return snapshotError(err)
		}
	}
	p := c.Progress()
	p.Phase("Bringing back the mods of %s", inst.Name)
	err = pkgmgr.WithInstanceLock(c.Context(), inst.Dir, func(dir string) error {
		return modsnap.Restore(c.Context(), dir, target.ID, func(done, total int64) { p.Bytes(done, total) })
	})
	p.Done()
	if err != nil {
		if created && modsnap.Unchanged(context.Background(), inst.Dir, before.ID) {
			_ = modsnap.Delete(inst.Dir, before.ID)
		}
		return snapshotError(err)
	}
	if err := modsnap.Prune(inst.Dir, modsnap.Keep); err != nil {
		c.Verbosef("cannot remove an old copy of the mods: %v", err)
	}
	c.Notice("The mods of %s are back as they were; to undo this: %s mod rollback %s -i %s", inst.Name, ProgramName, before.ID, quoteArg(inst.Name))
	return c.Render(struct {
		Restored string `json:"restored"`
		Before   string `json:"before"`
	}{target.ID, before.ID}, []string{before.ID}, nil)
}

func runModForget(c *Ctx) error {
	inst, err := c.ResolveInstance("")
	if err != nil {
		return err
	}
	if err := c.Confirm(fmt.Sprintf("Delete %d kept copies of the mods of %s?", len(c.Args), inst.Name)); err != nil {
		return err
	}
	for _, id := range c.Args {
		if err := modsnap.Delete(inst.Dir, id); err != nil {
			return snapshotError(err)
		}
	}
	return c.Render(c.Args, c.Args, nil)
}
