// Package modsnap keeps copies of the mods of an instance from before they
// were changed, and brings them back.
//
// A copy has what the package manager and the player's imports put there: the
// mod folders with their settings, the files of LeviLamina beside the game,
// and the package state. It leaves out what mods write while the game runs
// (data, cache and logs folders), and restoring leaves that as it is; worlds
// and packs are not touched either.
package modsnap

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"time"

	"github.com/LiteLDev/lip/sdk/go/packagefile"
	"github.com/liteldev/LeviLauncher/internal/apppath"
	"github.com/liteldev/LeviLauncher/internal/fsx"
	"github.com/liteldev/LeviLauncher/internal/pkgmgr"
)

// DirName is the folder with the copies in the state folder of an instance.
const DirName = "mod-snapshots"

// Keep is how many copies of an instance are kept.
const Keep = 5

// Change is one thing that was about to change.
type Change struct {
	Name string `json:"name"`
	From string `json:"from,omitempty"`
	To   string `json:"to,omitempty"`
}

// Info describes a copy.
type Info struct {
	ID      string    `json:"id"`
	Created time.Time `json:"created"`
	// Reason is the change it was made for: update, install, remove,
	// import, loader or restore.
	Reason  string   `json:"reason"`
	Changes []Change `json:"changes"`
	// Mods is the number of mod folders, Size what the copy takes on the
	// disk on its own: files that did not change since the copy before it
	// are shared with it.
	Mods int   `json:"mods"`
	Size int64 `json:"size"`
	// Loader is whether the game was changed to load LeviLamina.
	Loader bool `json:"loader"`
}

var (
	// ErrNotFound is an id without a copy.
	ErrNotFound = errors.New("there is no such copy of the mods")
	// ErrNoOriginal means that LeviLamina cannot be taken out of the game.
	ErrNoOriginal = errors.New("the original Minecraft.Windows.exe from before LeviLamina was installed is missing or belongs to another version")
	validID     = regexp.MustCompile(`^\d{8}-\d{6}(-\d+)?$`)
	now         = time.Now
)

func root(instanceDir string) string {
	return filepath.Join(apppath.InstanceStateDir(instanceDir), DirName)
}

// List returns the copies of an instance, newest first.
func List(instanceDir string) ([]Info, error) {
	entries, err := os.ReadDir(root(instanceDir))
	if err != nil {
		if os.IsNotExist(err) {
			return []Info{}, nil
		}
		return nil, err
	}
	out := []Info{}
	for _, e := range entries {
		if !e.IsDir() || !validID.MatchString(e.Name()) {
			continue
		}
		var info Info
		b, err := os.ReadFile(filepath.Join(root(instanceDir), e.Name(), "info.json"))
		if err != nil || json.Unmarshal(b, &info) != nil {
			continue
		}
		info.ID = e.Name()
		out = append(out, info)
	}
	sort.Slice(out, func(i, j int) bool {
		if !out[i].Created.Equal(out[j].Created) {
			return out[i].Created.After(out[j].Created)
		}
		return out[i].ID > out[j].ID
	})
	return out, nil
}

// Delete removes a copy.
func Delete(instanceDir, id string) error {
	if !validID.MatchString(id) {
		return ErrNotFound
	}
	dir := filepath.Join(root(instanceDir), id)
	if _, err := os.Stat(dir); err != nil {
		return ErrNotFound
	}
	return os.RemoveAll(dir)
}

// Prune removes the oldest copies until keep are left.
func Prune(instanceDir string, keep int) error {
	list, err := List(instanceDir)
	if err != nil {
		return err
	}
	for i := keep; i < len(list); i++ {
		if err := Delete(instanceDir, list[i].ID); err != nil {
			return err
		}
	}
	return nil
}

// tracked is the set of files the package state of dir names, by folded
// workspace-relative path.
func tracked(dir string) (map[string]string, error) {
	sf, err := packagefile.ReadState(dir)
	if err != nil {
		return nil, err
	}
	out := map[string]string{}
	if sf == nil {
		return out, nil
	}
	for _, p := range sf.Packages {
		for _, f := range p.Files {
			if !filepath.IsAbs(filepath.FromSlash(f)) && filepath.IsLocal(filepath.FromSlash(f)) {
				out[strings.ToLower(f)] = f
			}
		}
	}
	return out, nil
}

// belongs reports whether the file rel of the instance is part of a copy.
func belongs(rel string, tracked map[string]string) bool {
	low := strings.ToLower(rel)
	_, owned := tracked[low]
	parts := strings.Split(low, "/")
	if parts[0] == "mods" {
		if owned || len(parts) < 4 {
			return true // also mods/X/<file>
		}
		return parts[2] != "data" && parts[2] != "cache" && parts[2] != "logs"
	}
	// Worlds and packs stay as they are, and the game itself is patched
	// again when it starts.
	return owned && parts[0] != "minecraft bedrock" && parts[0] != ".lip" && parts[0] != ".levilauncher" &&
		!strings.HasPrefix(low, "minecraft.windows.exe")
}

// files returns the files of the instance that are part of a copy, by
// folded path.
func files(ctx context.Context, instanceDir string) (map[string]string, error) {
	owned, err := tracked(instanceDir)
	if err != nil {
		return nil, err
	}
	out := map[string]string{}
	for low, rel := range owned {
		if strings.HasPrefix(low, "mods/") || !belongs(rel, owned) {
			continue
		}
		if info, err := os.Stat(filepath.Join(instanceDir, filepath.FromSlash(rel))); err == nil && info.Mode().IsRegular() {
			out[low] = rel
		}
	}
	mods := filepath.Join(instanceDir, "mods")
	err = filepath.WalkDir(mods, func(path string, d fs.DirEntry, err error) error {
		if err != nil {
			if path == mods && os.IsNotExist(err) {
				return filepath.SkipAll
			}
			return err
		}
		if ctx.Err() != nil {
			return ctx.Err()
		}
		if !d.Type().IsRegular() || fsx.IsTempName(d.Name()) {
			return nil
		}
		rel, err := filepath.Rel(instanceDir, path)
		if err != nil {
			return err
		}
		if rel = filepath.ToSlash(rel); belongs(rel, owned) {
			out[strings.ToLower(rel)] = rel
		}
		return nil
	})
	return out, err
}

// Progress reports the bytes looked at so far.
type Progress func(done, total int64)

// Create copies the mods of an instance as they are now. No package operation
// may run on the instance meanwhile.
func Create(ctx context.Context, instanceDir, reason string, changes []Change, progress Progress) (info Info, err error) {
	set, err := files(ctx, instanceDir)
	if err != nil {
		return info, err
	}
	earlier, _ := List(instanceDir)
	created := now()
	info = Info{ID: created.Format("20060102-150405"), Created: created, Reason: reason, Changes: append([]Change{}, changes...)}
	for base, n := info.ID, 2; ; n++ {
		if _, err := os.Stat(filepath.Join(root(instanceDir), info.ID)); os.IsNotExist(err) {
			break
		}
		info.ID = fmt.Sprintf("%s-%d", base, n)
	}
	if err := os.MkdirAll(root(instanceDir), 0o755); err != nil {
		return info, err
	}
	staging, err := fsx.MkdirTemp(root(instanceDir), info.ID)
	if err != nil {
		return info, err
	}
	defer func() {
		if err != nil {
			_ = os.RemoveAll(staging)
		}
	}()

	var total, done int64
	for _, rel := range set {
		if fi, err := os.Stat(filepath.Join(instanceDir, filepath.FromSlash(rel))); err == nil {
			total += fi.Size()
		}
	}
	mods := map[string]bool{}
	for low, rel := range set {
		if ctx.Err() != nil {
			return info, ctx.Err()
		}
		if parts := strings.Split(low, "/"); parts[0] == "mods" && len(parts) > 2 {
			mods[parts[1]] = true
		}
		local := filepath.FromSlash(rel)
		src, dst := filepath.Join(instanceDir, local), filepath.Join(staging, "files", local)
		fi, err := os.Stat(src)
		if err != nil {
			return info, err
		}
		done += fi.Size()
		if progress != nil {
			progress(done, total)
		}
		if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
			return info, err
		}
		// The files of a copy never change, so copies can share them. The
		// files of the instance do, so they are never shared.
		shared := false
		for _, e := range earlier {
			old := filepath.Join(root(instanceDir), e.ID, "files", local)
			if ofi, err := os.Stat(old); err == nil && ofi.Size() == fi.Size() && ofi.ModTime().Equal(fi.ModTime()) && os.Link(old, dst) == nil {
				shared = true
				break
			}
		}
		if shared {
			continue
		}
		if err := copyFile(ctx, src, dst); err != nil {
			return info, err
		}
		info.Size += fi.Size()
	}
	info.Mods, info.Loader = len(mods), loadsLoader(filepath.Join(instanceDir, gameExe))

	// The archives of imported mods are named by their content and are only
	// ever added or removed, never written: these can be shared.
	archives := filepath.Join(instanceDir, ".lip", "local")
	if entries, err := os.ReadDir(archives); err == nil {
		if err := os.MkdirAll(filepath.Join(staging, "local"), 0o755); err != nil {
			return info, err
		}
		for _, e := range entries {
			if !e.Type().IsRegular() {
				continue
			}
			src, dst := filepath.Join(archives, e.Name()), filepath.Join(staging, "local", e.Name())
			if os.Link(src, dst) == nil {
				continue
			}
			if err := copyFile(ctx, src, dst); err != nil {
				return info, err
			}
			if fi, err := e.Info(); err == nil {
				info.Size += fi.Size()
			}
		}
	}
	state, err := os.ReadFile(filepath.Join(instanceDir, filepath.FromSlash(packagefile.StateFileName)))
	if err == nil {
		err = os.WriteFile(filepath.Join(staging, "state.json"), state, 0o644)
	}
	if err != nil && !os.IsNotExist(err) {
		return info, err
	}
	b, err := json.MarshalIndent(info, "", "  ")
	if err != nil {
		return info, err
	}
	if err := os.WriteFile(filepath.Join(staging, "info.json"), b, 0o644); err != nil {
		return info, err
	}
	return info, os.Rename(staging, filepath.Join(root(instanceDir), info.ID))
}

// Restore brings the mods of an instance back to the copy id. The game must
// not be running, and no package operation may run meanwhile.
func Restore(ctx context.Context, instanceDir, id string, progress Progress) (err error) {
	if !validID.MatchString(id) {
		return ErrNotFound
	}
	snap := filepath.Join(root(instanceDir), id)
	var info Info
	if b, err := os.ReadFile(filepath.Join(snap, "info.json")); err != nil || json.Unmarshal(b, &info) != nil {
		return ErrNotFound
	}
	exe := filepath.Join(instanceDir, gameExe)
	patched := loadsLoader(exe)
	if patched && !info.Loader && !isOriginalOf(exe+".bak", exe) {
		return ErrNoOriginal
	}
	current, err := files(ctx, instanceDir)
	if err != nil {
		return err
	}
	type file struct {
		rel  string
		size int64
	}
	var changed []file
	kept := map[string]bool{}
	var total, done int64
	base := filepath.Join(snap, "files")
	err = filepath.WalkDir(base, func(path string, d fs.DirEntry, err error) error {
		if err != nil {
			if path == base && os.IsNotExist(err) {
				return filepath.SkipAll
			}
			return err
		}
		if !d.Type().IsRegular() {
			return nil
		}
		rel, err := filepath.Rel(base, path)
		if err != nil {
			return err
		}
		fi, err := d.Info()
		if err != nil {
			return err
		}
		kept[strings.ToLower(filepath.ToSlash(rel))] = true
		if live, err := os.Stat(filepath.Join(instanceDir, rel)); err == nil && live.Mode().IsRegular() &&
			live.Size() == fi.Size() && live.ModTime().Equal(fi.ModTime()) {
			return nil
		}
		changed = append(changed, file{rel, fi.Size()})
		total += fi.Size()
		return nil
	})
	if err != nil {
		return err
	}

	// First everything that can fail for want of space or rights: the files
	// are complete beside the instance before any of it changes.
	staging, err := fsx.MkdirTemp(root(instanceDir), "restore")
	if err != nil {
		return err
	}
	defer os.RemoveAll(staging)
	for _, f := range changed {
		dst := filepath.Join(staging, f.rel)
		if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
			return err
		}
		if err := copyFile(ctx, filepath.Join(base, f.rel), dst); err != nil {
			return err
		}
		done += f.size
		if progress != nil {
			progress(done, total)
		}
	}

	state, err := os.ReadFile(filepath.Join(snap, "state.json"))
	if err != nil && !os.IsNotExist(err) {
		return err
	}
	merged, err := pkgmgr.MergeModState(instanceDir, state)
	if err != nil {
		return err
	}

	// From here on it is not interrupted.
	for low, rel := range current {
		if kept[low] {
			continue
		}
		path := filepath.Join(instanceDir, filepath.FromSlash(rel))
		if err := os.Remove(path); err != nil && !os.IsNotExist(err) {
			return err
		}
		removeEmptyParents(filepath.Dir(path), instanceDir)
	}
	for _, f := range changed {
		dst := filepath.Join(instanceDir, f.rel)
		if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
			return err
		}
		// Never written in place: other instances may share the old file.
		if err := os.Rename(filepath.Join(staging, f.rel), dst); err != nil {
			return err
		}
	}
	switch {
	case patched && !info.Loader:
		// As the package does when it is uninstalled.
		if err := os.Rename(exe+".bak", exe); err != nil {
			return err
		}
	case !patched && info.Loader:
		if err := addLoader(instanceDir); err != nil {
			return err
		}
	}
	if entries, err := os.ReadDir(filepath.Join(snap, "local")); err == nil {
		archives := filepath.Join(instanceDir, ".lip", "local")
		if err := os.MkdirAll(archives, 0o755); err != nil {
			return err
		}
		for _, e := range entries {
			src, dst := filepath.Join(snap, "local", e.Name()), filepath.Join(archives, e.Name())
			if _, err := os.Stat(dst); err == nil || os.Link(src, dst) == nil {
				continue
			}
			if err := copyFile(context.Background(), src, dst); err != nil {
				return err
			}
		}
	}
	return pkgmgr.WriteModState(instanceDir, merged)
}

// Unchanged reports whether the mods are still as in the copy id.
func Unchanged(ctx context.Context, instanceDir, id string) bool {
	snap := filepath.Join(root(instanceDir), id)
	was, _ := os.ReadFile(filepath.Join(snap, "state.json"))
	is, _ := os.ReadFile(filepath.Join(instanceDir, filepath.FromSlash(packagefile.StateFileName)))
	if !bytes.Equal(was, is) {
		return false
	}
	current, err := files(ctx, instanceDir)
	if err != nil {
		return false
	}
	n := 0
	base := filepath.Join(snap, "files")
	err = filepath.WalkDir(base, func(path string, d fs.DirEntry, err error) error {
		if err != nil {
			if path == base && os.IsNotExist(err) {
				return filepath.SkipAll
			}
			return err
		}
		if d.IsDir() {
			return nil
		}
		n++
		rel, err := filepath.Rel(base, path)
		if err != nil {
			return err
		}
		a, err := d.Info()
		if err != nil {
			return err
		}
		b, err := os.Stat(filepath.Join(instanceDir, rel))
		if err != nil {
			return err
		}
		if a.Size() != b.Size() || !a.ModTime().Equal(b.ModTime()) {
			return errors.New("changed")
		}
		return nil
	})
	return err == nil && n == len(current)
}

func removeEmptyParents(dir, stop string) {
	for len(dir) > len(stop) && !strings.EqualFold(filepath.Base(dir), "mods") {
		if os.Remove(dir) != nil {
			return // not empty
		}
		dir = filepath.Dir(dir)
	}
}

type ctxReader struct {
	ctx context.Context
	r   io.Reader
}

func (r ctxReader) Read(b []byte) (int, error) {
	if err := r.ctx.Err(); err != nil {
		return 0, err
	}
	return r.r.Read(b)
}

// copyFile copies src to the new file dst with its time.
func copyFile(ctx context.Context, src, dst string) error {
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	out, err := os.OpenFile(dst, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0o644)
	if err != nil {
		return err
	}
	_, err = io.Copy(out, ctxReader{ctx, in})
	if cerr := out.Close(); err == nil {
		err = cerr
	}
	if err != nil {
		return err
	}
	fi, err := in.Stat()
	if err != nil {
		return err
	}
	return os.Chtimes(dst, fi.ModTime(), fi.ModTime())
}
