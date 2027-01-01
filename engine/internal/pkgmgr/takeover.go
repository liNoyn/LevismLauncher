package pkgmgr

import (
	"bytes"
	"context"
	"io/fs"
	"os"
	"path/filepath"
	"regexp"
	"strings"

	"github.com/LiteLDev/lip/sdk/go/engine"
	"github.com/liteldev/LeviLauncher/internal/fsx"
)

// A mod imported from a file is recorded as a package of its own
// (levimc.internal/mcmod/<folder>), so the package manager refuses to install
// the catalogue's package of the same mod: both have the same files. Taking
// over gives the files to the catalogue's package.

// conflictFile matches one file of the package manager's conflict message:
// "mods/X/X.dll (owned by levimc.internal/mcmod/X)".
var conflictFile = regexp.MustCompile(`([^\s:,][^:,]*?) \(owned by ([^)]+)\)`)

const importedModPrefix = "levimc.internal/mcmod/"

// ImportedModConflicts returns the mod folders ("mods/X/") that keep a
// package from being installed only because they were imported from files, or
// nil when err is something else or another kind of package is in the way.
func ImportedModConflicts(err error) []string {
	if err == nil {
		return nil
	}
	_, list, ok := strings.Cut(formatEngineError(err), "it would overwrite files that belong to other installed packages:")
	if !ok {
		return nil
	}
	var folders []string
	seen := map[string]bool{}
	for _, m := range conflictFile.FindAllStringSubmatch(list, -1) {
		parts := strings.Split(m[1], "/")
		if !strings.HasPrefix(strings.ToLower(m[2]), importedModPrefix) ||
			len(parts) < 3 || !strings.EqualFold(parts[0], "mods") || !filepath.IsLocal(parts[1]) {
			return nil
		}
		folder := parts[0] + "/" + parts[1] + "/"
		if key := strings.ToLower(folder); !seen[key] {
			seen[key] = true
			folders = append(folders, folder)
		}
	}
	return folders
}

// TakeOverPackages installs packages over mods that were imported from files
// into folders ("mods/X/"). The settings of these mods are kept.
func TakeOverPackages(ctx context.Context, workDir string, packages, folders []string) error {
	pkgs := normalizePackages(packages)
	return runPackageTask(ctx, "Install", workDir, pkgs, true, true, func(ctx context.Context, e packageEngine) error {
		dir, err := resolveWorkDir(workDir)
		if err != nil {
			return err
		}
		var kept []keptMod
		for _, folder := range folders {
			k, err := keepSettings(filepath.Join(dir, filepath.FromSlash(folder)))
			if err != nil {
				return err
			}
			kept = append(kept, k)
		}
		// Only the record goes; the files stay. When the install fails, the
		// next operation records the mods again (Engine.Adopt).
		for _, folder := range folders {
			if _, err := e.ReleaseLocalOwner(ctx, folder); err != nil {
				return err
			}
		}
		if err := e.Install(ctx, pkgs, engine.OperationOptions{IgnoreScripts: skipHooks(ctx)}); err != nil {
			return err
		}
		for _, k := range kept {
			if err := k.restore(); err != nil {
				return err
			}
		}
		return nil
	})
}

// keptMod is what of a mod folder has to survive a new version.
type keptMod struct {
	dir      string
	settings map[string][]byte
}

// maxSettingsFile is above any settings file; bigger ones are data that no
// package ships.
const maxSettingsFile = 8 << 20

func keepSettings(dir string) (keptMod, error) {
	k := keptMod{dir: dir, settings: map[string][]byte{}}
	err := filepath.WalkDir(dir, func(path string, d fs.DirEntry, err error) error {
		if err != nil || !d.Type().IsRegular() {
			return err
		}
		rel, err := filepath.Rel(dir, path)
		if err != nil || !isSettingsFile(filepath.ToSlash(rel)) {
			return err
		}
		if info, err := d.Info(); err != nil || info.Size() > maxSettingsFile {
			return err
		}
		k.settings[rel], err = os.ReadFile(path)
		return err
	})
	if os.IsNotExist(err) {
		err = nil
	}
	return k, err
}

// isSettingsFile tells a file the player or the mod changes from one that
// only comes with the mod, by its path in the mod's folder.
func isSettingsFile(rel string) bool {
	rel = strings.ToLower(rel)
	if top, _, nested := strings.Cut(rel, "/"); nested {
		return top == "config" || top == "data"
	}
	name := strings.TrimSuffix(rel, filepath.Ext(rel))
	switch filepath.Ext(rel) {
	case ".json", ".toml", ".yaml", ".yml", ".ini", ".cfg":
		return name == "config" || name == "settings" || name == "options"
	}
	return false
}

func (k keptMod) restore() error {
	for rel, data := range k.settings {
		path := filepath.Join(k.dir, rel)
		if now, err := os.ReadFile(path); err == nil && bytes.Equal(now, data) {
			continue
		}
		if err := fsx.WriteFileAtomic(path, data, 0o644); err != nil {
			return err
		}
	}
	return nil
}
