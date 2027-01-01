package pkgmgr

import (
	"errors"
	"os"
	"path/filepath"
	"slices"
	"testing"
)

func TestImportedModConflicts(t *testing.T) {
	const head = "Cannot install github.com/a/B 1.0.6: it would overwrite files that belong to other installed packages: "
	const tail = ". Uninstall those packages first, or ask the authors of the packages to resolve the conflict."
	for name, tc := range map[string]struct {
		msg  string
		want []string
	}{
		"imported":        {head + "mods/B/B.dll (owned by levimc.internal/mcmod/B), mods/b/READ ME.md (owned by levimc.internal/mcmod/B)" + tail, []string{"mods/B/"}},
		"two":             {head + "mods/B/B.dll (owned by levimc.internal/mcmod/B), mods/C/C.dll (owned by levimc.internal/mcmod/C)" + tail, []string{"mods/B/", "mods/C/"}},
		"another package": {head + "mods/B/B.dll (owned by levimc.internal/mcmod/B), mods/C/C.dll (owned by github.com/c/C)" + tail, nil},
		"outside mods":    {head + "x/B.dll (owned by levimc.internal/mcmod/B)" + tail, nil},
		"escape":          {head + "mods/../B.dll (owned by levimc.internal/mcmod/B)" + tail, nil},
		"other error":     {"no network", nil},
	} {
		if got := ImportedModConflicts(errors.New(tc.msg)); !slices.Equal(got, tc.want) {
			t.Errorf("%s: %q", name, got)
		}
	}
	if ImportedModConflicts(nil) != nil {
		t.Error("nil error")
	}
}

func TestKeepSettings(t *testing.T) {
	dir := t.TempDir()
	write := func(rel, data string) {
		p := filepath.Join(dir, rel)
		if err := os.MkdirAll(filepath.Dir(p), 0o755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(p, []byte(data), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	read := func(rel string) string { b, _ := os.ReadFile(filepath.Join(dir, rel)); return string(b) }
	write("config/config.json", "mine")
	write("config.toml", "mine")
	write("lang/ja.json", "old")
	write("manifest.json.close", "old")
	k, err := keepSettings(dir)
	if err != nil {
		t.Fatal(err)
	}
	write("config/config.json", "default")
	write("config/new.json", "default")
	write("config.toml", "default")
	write("lang/ja.json", "new")
	write("manifest.json", "new")
	if err := k.restore(); err != nil {
		t.Fatal(err)
	}
	for rel, want := range map[string]string{"config/config.json": "mine", "config.toml": "mine", "config/new.json": "default",
		"lang/ja.json": "new", "manifest.json": "new"} {
		if got := read(rel); got != want {
			t.Errorf("%s = %q, want %q", rel, got, want)
		}
	}
	if _, err := keepSettings(filepath.Join(dir, "missing")); err != nil {
		t.Errorf("no folder: %v", err)
	}
}
