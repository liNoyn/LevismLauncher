package mods

import (
	"os"
	"path/filepath"
	"slices"
	"testing"
)

func TestKeepOff(t *testing.T) {
	dir := t.TempDir()
	write := func(rel, data string) {
		p := filepath.Join(dir, "mods", rel)
		if err := os.MkdirAll(filepath.Dir(p), 0o755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(p, []byte(data), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	write("Off/manifest.json.close", "1")
	write("On/manifest.json", "1")
	write("Stale/manifest.json", "2") // the game loads it, whatever is left over
	write("Stale/manifest.json.close", "1")
	off := OffFolders(dir)
	if !slices.Equal(off, []string{"Off"}) {
		t.Fatalf("off: %v", off)
	}
	write("Off/manifest.json", "2") // an update
	if err := KeepOff(dir, append(off, "Gone")); err != nil {
		t.Fatal(err)
	}
	if b, _ := os.ReadFile(filepath.Join(dir, "mods", "Off", "manifest.json.close")); string(b) != "2" {
		t.Errorf("manifest of the mod that is off: %q", b)
	}
	if _, err := os.Stat(filepath.Join(dir, "mods", "Off", "manifest.json")); err == nil {
		t.Error("the update turned the mod on")
	}
}
