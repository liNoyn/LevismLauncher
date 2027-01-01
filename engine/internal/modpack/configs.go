// Package modpack exports a game instance as a modpack: a package ZIP
// archive with lip.toml at its root (LiteLDev/LeviLauncher#311). Everything
// installed from outside the instance (remote packages, LeviLamina among
// them) becomes an exact-version dependency; only what exists nowhere else
// (worlds, packs and mods added by hand, files of local packages) and the
// configuration of mods is put into the archive.
package modpack

import (
	"bytes"
	"io/fs"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
)

// configExtensions are the formats of configuration files (lip-tui(1),
// "Configuration").
var configExtensions = []string{".json", ".toml"}

// ModConfigFiles is ModConfigs.Files of lip (lip-tui(1), "Configuration"):
// the configuration files of the mod directory modDir, relative to it and
// '/'-separated: the JSON and TOML files below config/, and config.json and
// config.toml. Some mods keep them in data/, so data/config.json and
// data/config.toml count, too; the other files there are not configuration.
func ModConfigFiles(modDir string) []string {
	var files []string
	configDir := filepath.Join(modDir, "config")
	_ = filepath.WalkDir(configDir, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			if p == configDir {
				return filepath.SkipDir
			}
			return nil
		}
		if d.Type().IsRegular() && isConfigName(d.Name()) {
			if rel, err := filepath.Rel(modDir, p); err == nil {
				files = append(files, filepath.ToSlash(rel))
			}
		}
		return nil
	})
	sort.Strings(files)
	for _, name := range []string{"config.json", "config.toml", "data/config.json", "data/config.toml"} {
		if info, err := os.Stat(filepath.Join(modDir, filepath.FromSlash(name))); err == nil && info.Mode().IsRegular() {
			files = append(files, name)
		}
	}
	return files
}

// IsConfigPath reports whether a workspace-relative path is a configuration
// file of a mod: mods/<mod>/config/**/*.{json,toml},
// mods/<mod>/config.{json,toml} or mods/<mod>/data/config.{json,toml}.
func IsConfigPath(rel string) bool {
	segments := strings.Split(rel, "/")
	if len(segments) < 3 || !strings.EqualFold(segments[0], "mods") {
		return false
	}
	switch {
	case len(segments) == 3, len(segments) == 4 && strings.EqualFold(segments[2], "data"):
		name := segments[len(segments)-1]
		return strings.EqualFold(name, "config.json") || strings.EqualFold(name, "config.toml")
	default:
		return strings.EqualFold(segments[2], "config") && isConfigName(segments[len(segments)-1])
	}
}

func isConfigName(name string) bool {
	ext := strings.ToLower(filepath.Ext(name))
	for _, e := range configExtensions {
		if ext == e {
			return true
		}
	}
	return false
}

// Why a configuration file is better not shared (ConfigFile.Private).
const (
	PrivatePlace = "place" // it is about servers, worlds or accounts
	PrivatePath  = "path"  // it has a folder of the user in it
)

// ConfigFile is a file of a KindConfig item.
type ConfigFile struct {
	// ID chooses the file alone, e.g. "config:Lamium/config/servers.json".
	ID string `json:"id"`
	// Path is relative to the mod folder.
	Path string `json:"path"`
	Size int64  `json:"size"`
	// Private is PrivatePlace, PrivatePath or "".
	Private string `json:"private,omitempty"`
}

var nameWords = regexp.MustCompile(`[a-z]+`)

var privateWords = map[string]bool{
	"server": true, "servers": true, "worlds": true, "waypoint": true, "waypoints": true,
	"recipes": true, // of ItemScroller, one file for each world
	"account": true, "accounts": true, "token": true, "tokens": true,
}

// namesPlaces reports whether a path in a mod folder tells that the file is
// about servers, worlds or accounts of the player.
func namesPlaces(rel string) bool {
	for _, w := range nameWords.FindAllString(strings.ToLower(rel), -1) {
		if privateWords[w] {
			return true
		}
	}
	return false
}

// maxSearchedConfig bounds the configuration files that are read.
const maxSearchedConfig = 8 << 20

// namesHome reports whether the file at path has a saved path in it that is
// in the folder home of the user, or of any user.
func namesHome(path, home string) bool {
	if info, err := os.Stat(path); err != nil || info.Size() > maxSearchedConfig {
		return false
	}
	data, err := os.ReadFile(path)
	if err != nil {
		return false
	}
	flat := func(b []byte) []byte {
		b = bytes.ToLower(b)
		b = bytes.ReplaceAll(b, []byte(`\\`), []byte("/"))
		return bytes.ReplaceAll(b, []byte(`\`), []byte("/"))
	}
	data = flat(data)
	return bytes.Contains(data, []byte(":/users/")) || home != "" && bytes.Contains(data, flat([]byte(home)))
}

func privateReason(modDir, rel, home string) string {
	switch {
	case namesPlaces(rel):
		return PrivatePlace
	case namesHome(filepath.Join(modDir, filepath.FromSlash(rel)), home):
		return PrivatePath
	}
	return ""
}

// without is the item with only the configuration files sel chooses; not ok
// when none is left.
func (it Item) without(sel Selection) (_ Item, ok bool) {
	if it.Kind != KindConfig || sel == nil {
		return it, true
	}
	all := it
	it.Files, it.Configs, it.Size = nil, nil, 0
	for i, c := range all.Configs {
		if sel(c.ID) {
			it.Files = append(it.Files, all.Files[i])
			it.Configs = append(it.Configs, c)
			it.Size += c.Size
		}
	}
	return it, len(it.Files) > 0
}

// Select is the items of the plan that sel leaves in the export.
func Select(items []Item, sel Selection) []Item {
	var out []Item
	for _, it := range items {
		if !it.Required && !sel(it.ID) || it.Owner != "" && !sel(it.Owner) {
			continue
		}
		if it, ok := it.without(sel); ok {
			out = append(out, it)
		}
	}
	return out
}
