package modpack

import (
	"archive/zip"
	"bytes"
	"hash/crc32"
	"io"
	"os"
	"path"
	"path/filepath"
	"strings"

	"github.com/LiteLDev/lip/sdk/go/packagefile"
)

// The package state tells what was installed once. What an export shares is
// what the instance has now: a world or pack that was deleted since, or that
// is in the data of another instance, is not in it, and a mod whose files
// were replaced by hand is shared with the files it has.

// dataRoots are the folders with the worlds and packs the instance uses.
func (src Source) dataRoots() []string {
	var out []string
	for _, dir := range []string{src.BehaviorPacks, src.ResourcePacks, src.SkinPacks, src.WorldsDir} {
		if dir == "" {
			continue
		}
		root := filepath.Dir(dir) // com.mojang
		if users := filepath.Dir(filepath.Dir(filepath.Dir(root))); strings.EqualFold(filepath.Base(users), "Users") {
			root = users // of all players
		}
		out = append(out, root)
	}
	return out
}

// current is the full path of a file or folder of the state file when the
// instance uses it and it still is there, else "".
func (src Source) current(recorded string) string {
	p := filepath.FromSlash(strings.TrimSuffix(recorded, "/"))
	if !filepath.IsAbs(p) {
		p = filepath.Join(src.InstanceDir, p)
	} else {
		roots := append(src.dataRoots(), src.InstanceDir)
		used := false
		for _, root := range roots {
			used = used || strings.HasPrefix(fold(filepath.Clean(p)), fold(filepath.Clean(root))+string(filepath.Separator))
		}
		if !used {
			return ""
		}
	}
	if _, err := os.Stat(p); err != nil {
		return ""
	}
	return p
}

// gone reports whether nothing of the package is in the instance any more.
func (src Source) gone(p *packagefile.StatePackage) bool {
	for _, f := range p.Files {
		if src.current(f) != "" {
			return false
		}
	}
	return len(p.Files) > 0
}

// modFoldersOf are the mod folders of a package.
func modFoldersOf(p *packagefile.StatePackage) []string {
	var out []string
	seen := map[string]bool{}
	for _, f := range p.Files {
		parts := strings.Split(f, "/")
		if len(parts) > 2 && strings.EqualFold(parts[0], "mods") && !seen[fold(parts[1])] {
			seen[fold(parts[1])] = true
			out = append(out, parts[1])
		}
	}
	return out
}

// turnedOff reports whether every mod of the package is turned off.
func (src Source) turnedOff(p *packagefile.StatePackage) bool {
	folders := modFoldersOf(p)
	for _, folder := range folders {
		manifest := filepath.Join(src.InstanceDir, "mods", folder, "manifest.json")
		if isFile(manifest) || !isFile(manifest+".close") {
			return false
		}
	}
	return len(folders) > 0
}

// maxModArchive bounds the .mcmod that is read to compare it.
const maxModArchive = 512 << 20

// modArchive is the .mcmod src in the archive at path; nil when it cannot be
// read. prefix is the folder in it that is the mod folder ("" or "X/").
func modArchive(archive, src string) (inner *zip.Reader, prefix string) {
	zr, err := zip.OpenReader(archive)
	if err != nil {
		return nil, ""
	}
	defer zr.Close()
	for _, f := range zr.File {
		if f.Name != src || f.UncompressedSize64 > maxModArchive {
			continue
		}
		in, err := f.Open()
		if err != nil {
			return nil, ""
		}
		data, err := io.ReadAll(in)
		in.Close()
		if err != nil {
			return nil, ""
		}
		if inner, err = zip.NewReader(bytes.NewReader(data), int64(len(data))); err != nil {
			return nil, ""
		}
		for _, g := range inner.File {
			if path.Base(g.Name) == "manifest.json" && strings.Count(g.Name, "/") <= 1 {
				return inner, strings.TrimSuffix(g.Name, "manifest.json")
			}
		}
	}
	return nil, ""
}

// keptOfRaw tells the files of a mod folder no package installed that belong
// to the mod. What it ships is not known, so only what surely is not of it
// stays out: caches, logs, lists of servers and worlds, and the
// configuration, which an export shares on its own.
func keptOfRaw(rel string) bool {
	top, _, nested := strings.Cut(fold(rel), "/")
	switch {
	case IsConfigPath("mods/x/" + rel), nested && (top == "cache" || top == "logs"):
		return false
	case !nested || top == "data" || top == "config":
		ext := path.Ext(fold(rel))
		return ext != ".log" && (ext == ".dll" || !namesPlaces(rel))
	}
	return true
}

// replacedMod compares the mod in dir with the .mcmod it was installed from.
// When its manifest or a .dll is another one, keep tells the files of the
// folder that belong to the mod: not what it wrote while the game ran, nor
// its configuration, which an export shares on its own.
func replacedMod(archive, src, dir string) (keep func(rel string) bool, replaced bool) {
	inner, prefix := modArchive(archive, src)
	if inner == nil {
		return nil, false
	}
	shipped := map[string]bool{}
	for _, f := range inner.File {
		rel, ok := strings.CutPrefix(f.Name, prefix)
		if !ok || strings.HasSuffix(rel, "/") {
			continue
		}
		shipped[fold(rel)] = true
		if rel != "manifest.json" && !strings.EqualFold(path.Ext(rel), ".dll") {
			continue
		}
		now, err := os.ReadFile(filepath.Join(dir, filepath.FromSlash(rel)))
		if os.IsNotExist(err) && rel == "manifest.json" {
			now, err = os.ReadFile(filepath.Join(dir, "manifest.json.close"))
		}
		replaced = replaced || err == nil && crc32.ChecksumIEEE(now) != f.CRC32
	}
	return func(rel string) bool {
		if shipped[fold(rel)] {
			return true
		}
		switch top, _, nested := strings.Cut(fold(rel), "/"); {
		case nested:
			return top != "data" && top != "cache" && top != "logs" && top != "config"
		default:
			return !strings.HasSuffix(top, ".log") && !IsConfigPath("mods/x/"+rel) && !namesPlaces(top)
		}
	}, replaced
}
