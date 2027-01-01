package cli

import (
	"context"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"time"

	"github.com/liteldev/LeviLauncher/internal/apppath"
	"github.com/liteldev/LeviLauncher/internal/modindex"
	"github.com/liteldev/LeviLauncher/internal/modsnap"
	"github.com/liteldev/LeviLauncher/internal/pkgmgr"
	"github.com/liteldev/LeviLauncher/internal/utils"
	"github.com/liteldev/LeviLauncher/internal/versions"
)

func init() {
	Register(&Command{
		Path:    "instance clone",
		Summary: "copy a whole instance (game, mods, own data) to a new one",
		Args:    "<instance> <new-name>",
		Description: `Copies the instance's folder to a new instance: the game, the loader, mods,
settings and, for an instance with its own data, its worlds and packs. Old
game logs are not copied. The copy is not registered with Windows. The game
must not be running. Ctrl-C or an error removes the unfinished copy.

--without leaves parts of it out. Without mods, the mod loader stays.`,
		Examples: []string{"instance clone Survival \"Survival test\"", "instance clone Survival Clean --without mods,worlds"},
		Flags: []*Flag{StringFlag("without", "", "<parts>",
			"parts to leave out, separated by commas: "+strings.Join(cloneParts, ", "))},
		MinArgs: 2, MaxArgs: 2,
		Run: runInstanceClone,
	})
}

// cloneParts are the values of --without.
var cloneParts = []string{"worlds", "mods", "options", "resource-packs", "behavior-packs", "servers", "screenshots"}

// clonePartOf returns the part of an instance with its own data that a file or
// folder belongs to, or "". Mods are not told by their files: see
// cloneRemoveMods.
func clonePartOf(rel string) string {
	rel = strings.ToLower(filepath.ToSlash(rel))
	if rel == "minecraft bedrock/screenshots" {
		return "screenshots"
	}
	_, in, ok := strings.Cut(rel, "com.mojang/")
	if !ok {
		return ""
	}
	switch in {
	case "minecraftworlds":
		return "worlds"
	case "minecraftpe/options.txt":
		return "options"
	case "resource_packs", "development_resource_packs":
		return "resource-packs"
	case "behavior_packs", "development_behavior_packs":
		return "behavior-packs"
	case "minecraftpe/external_servers.txt", "minecraftpe/external_servers.txt_leviold":
		return "servers"
	case "screenshots":
		return "screenshots"
	}
	return ""
}

// cloneRemoveMods removes every mod but the loader from a new copy, the ones
// of the package manager through it, as 'mod remove' does.
func cloneRemoveMods(c *Ctx, inst Instance) error {
	v, err := modLoadView(c, inst, !inst.IsUWP(), false, false)
	if err != nil {
		return err
	}
	if !inst.IsUWP() && (v.catErr != nil || v.stateErr != "") {
		if err := modRemoveOfflineGuard(c, v); err != nil {
			return err
		}
	}
	removed := map[string]bool{}
	// Dependencies go with the mods that need them.
	for i := range v.listing.Groups {
		g := &v.listing.Groups[i]
		if !g.Explicit {
			continue
		}
		if _, _, err := modRemoveOne(c, inst, modRemovePlan{target: modTarget{ref: g.Identifier, group: g}, packageID: g.Identifier}); err != nil {
			return err
		}
		for _, folder := range g.Folders {
			removed[folder] = true
		}
	}
	for _, item := range v.listing.Items {
		if _, _, err := modRemoveOne(c, inst, modRemovePlan{target: modTarget{ref: item.Folder, folders: []string{item.Folder}}}); err != nil {
			return err
		}
		removed[item.Folder] = true
	}
	if err := os.Remove(modLocksPath(inst)); err != nil && !os.IsNotExist(err) {
		return cloneError(c.Context(), err)
	}
	// Removing a mod keeps its settings, in case it comes back. The copy
	// starts without them.
	for _, m := range v.visible {
		folder := modindex.ModFolder(m.ModInfo)
		dir := filepath.Join(inst.Dir, "mods", folder)
		if folder == "" || filepath.Base(folder) != folder ||
			!removed[folder] && (utils.FileExists(filepath.Join(dir, "manifest.json")) || utils.FileExists(filepath.Join(dir, "manifest.json.close"))) {
			continue
		}
		if err := os.RemoveAll(dir); err != nil {
			return cloneError(c.Context(), err)
		}
	}
	return nil
}

type instCloneResult struct {
	From  string `json:"from"`
	Name  string `json:"name"`
	Path  string `json:"path"`
	Files int64  `json:"files"`
	Bytes int64  `json:"bytes"`
}

func runInstanceClone(c *Ctx) (err error) {
	inst, err := LookupInstance(c.Arg(0))
	if err != nil {
		return err
	}
	without := map[string]bool{}
	for _, part := range strings.FieldsFunc(c.String("without"), func(r rune) bool { return r == ',' || r == ' ' }) {
		if !slices.Contains(cloneParts, part) {
			return UsageError("--without %s: no such part; use %s", part, strings.Join(cloneParts, ", "))
		}
		without[part] = true
	}
	name := strings.TrimSpace(c.Arg(1))
	if code := instValidateName(name); code != "" {
		e := Backend(code)
		if code == "ERR_NAME_EXISTS" {
			e.Message = fmt.Sprintf("an instance named %q already exists", name)
		}
		return e
	}
	if pids := instRunningPIDs(inst); len(pids) > 0 {
		return instRunningError(inst, pids)
	}
	dest := filepath.Join(filepath.Dir(inst.Dir), name)
	// Mkdir, not MkdirAll: a folder that is already there is never written
	// to, nor removed below.
	if err := os.Mkdir(dest, 0o755); err != nil {
		return Errorf(ExitConflict, "ERR_CREATE_TARGET_DIR", "cannot create %s: %v", dest, err)
	}
	defer func() {
		if err != nil {
			_ = os.RemoveAll(dest)
		}
	}()

	p := c.Progress()
	p.Phase("Copying %s", inst.Name)
	res := instCloneResult{From: inst.Name, Name: name, Path: dest}
	files, total, err := cloneScan(c.Context(), inst.Dir, func(rel string) bool {
		return strings.EqualFold(rel, "logs") || strings.EqualFold(rel, filepath.Join(apppath.InstanceStateDirName, modsnap.DirName)) || without[clonePartOf(rel)]
	})
	if err != nil {
		return cloneError(c.Context(), err)
	}
	for _, rel := range files {
		n, err := cloneFile(c.Context(), filepath.Join(inst.Dir, rel), filepath.Join(dest, rel))
		if err != nil {
			return cloneError(c.Context(), err)
		}
		res.Files++
		res.Bytes += n
		p.Bytes(res.Bytes, total)
	}
	if err := pkgmgr.RepairLocalRefs(dest); err != nil {
		return cloneError(c.Context(), err)
	}
	meta := inst.Meta
	meta.Name, meta.Registered, meta.CreatedAt = name, false, time.Now()
	if err := versions.WriteMeta(dest, meta); err != nil {
		return cloneError(c.Context(), err)
	}
	p.Done()
	if without["mods"] {
		copied := inst
		copied.Name, copied.Dir, copied.Meta = name, dest, meta
		if err := cloneRemoveMods(c, copied); err != nil {
			return err
		}
	}
	c.Notice("Copied %q to %q", inst.Name, name)
	return c.Render(res, []string{name}, nil)
}

func cloneError(ctx context.Context, err error) error {
	if ctx.Err() != nil {
		return ctx.Err()
	}
	return Errorf(ExitFailure, "ERR_COPY_FAILED", "the instance could not be copied: %v", err)
}

// cloneScan lists the files to copy, relative to root, and their total size.
// Links and junctions are left out: they lead outside the instance.
// skip leaves out a file or folder, given its path relative to root.
func cloneScan(ctx context.Context, root string, skip func(rel string) bool) (files []string, total int64, err error) {
	err = filepath.WalkDir(root, func(path string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		if ctx.Err() != nil {
			return ctx.Err()
		}
		rel, err := filepath.Rel(root, path)
		if err != nil {
			return err
		}
		if skip != nil && rel != "." && skip(rel) {
			if d.IsDir() {
				return filepath.SkipDir
			}
			return nil
		}
		if d.IsDir() {
			return nil
		}
		if !d.Type().IsRegular() {
			return nil
		}
		info, err := d.Info()
		if err != nil {
			return err
		}
		files = append(files, rel)
		total += info.Size()
		return nil
	})
	return files, total, err
}

func cloneFile(ctx context.Context, src, dst string) (int64, error) {
	in, err := os.Open(src)
	if err != nil {
		return 0, err
	}
	defer in.Close()
	if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
		return 0, err
	}
	out, err := os.Create(dst)
	if err != nil {
		return 0, err
	}
	n, err := io.Copy(out, ctxReader{ctx, in})
	if cerr := out.Close(); err == nil {
		err = cerr
	}
	if err != nil {
		return n, err
	}
	if info, err := in.Stat(); err == nil {
		_ = os.Chtimes(dst, info.ModTime(), info.ModTime())
	}
	return n, nil
}

// ctxReader stops a long copy when ctx ends.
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
