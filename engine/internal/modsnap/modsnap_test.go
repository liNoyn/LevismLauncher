package modsnap

import (
	"context"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func write(t *testing.T, dir, rel, data string) {
	t.Helper()
	p := filepath.Join(dir, filepath.FromSlash(rel))
	if err := os.MkdirAll(filepath.Dir(p), 0o755); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(p, []byte(data), 0o644); err != nil {
		t.Fatal(err)
	}
}

func tree(t *testing.T, dir string) map[string]string {
	t.Helper()
	out := map[string]string{}
	_ = filepath.WalkDir(dir, func(p string, d os.DirEntry, err error) error {
		rel, _ := filepath.Rel(dir, p)
		rel = filepath.ToSlash(rel)
		if err != nil || d.IsDir() || strings.HasPrefix(rel, ".levilauncher") {
			return nil
		}
		b, _ := os.ReadFile(p)
		out[rel] = string(b)
		return nil
	})
	return out
}

func same(a, b map[string]string) bool {
	if len(a) != len(b) {
		return false
	}
	for k, v := range a {
		if w, ok := b[k]; !ok || w != v {
			return false
		}
	}
	return true
}

func TestRestore(t *testing.T) {
	ctx, dir := context.Background(), t.TempDir()
	write(t, dir, "mods/A/manifest.json", "a1")
	write(t, dir, "mods/A/A.dll", "dll1")
	write(t, dir, "mods/A/config/config.json", "mine")
	write(t, dir, "mods/A/data/save.db", "old")
	write(t, dir, "mods/Off/manifest.json.close", "off")
	write(t, dir, "Minecraft Bedrock/world", "w1")
	before := tree(t, dir)
	info, err := Create(ctx, dir, "update", []Change{{Name: "A", From: "1", To: "2"}}, nil)
	if err != nil {
		t.Fatal(err)
	}
	if info.Mods != 2 || !Unchanged(ctx, dir, info.ID) {
		t.Fatalf("info = %+v", info)
	}

	write(t, dir, "mods/A/manifest.json", "a2")
	write(t, dir, "mods/A/A.dll", "dll2-longer")
	write(t, dir, "mods/A/config/config.json", "reset!")
	write(t, dir, "mods/A/new/x.txt", "x")
	write(t, dir, "mods/B/manifest.json", "b")
	if err := os.Remove(filepath.Join(dir, "mods", "Off", "manifest.json.close")); err != nil {
		t.Fatal(err)
	}
	write(t, dir, "mods/Off/manifest.json", "off")
	// What was played since stays.
	write(t, dir, "mods/A/data/save.db", "new")
	write(t, dir, "Minecraft Bedrock/world", "w2")
	if Unchanged(ctx, dir, info.ID) {
		t.Fatal("changes not seen")
	}
	if err := Restore(ctx, dir, info.ID, nil); err != nil {
		t.Fatal(err)
	}
	before["mods/A/data/save.db"], before["Minecraft Bedrock/world"] = "new", "w2"
	if got := tree(t, dir); !same(got, before) {
		t.Fatalf("got %v, want %v", got, before)
	}
	for _, gone := range []string{"B", "A/new"} {
		if _, err := os.Stat(filepath.Join(dir, "mods", gone)); err == nil {
			t.Errorf("mods/%s is still there", gone)
		}
	}
	if !Unchanged(ctx, dir, info.ID) {
		t.Error("restored mods count as changed")
	}
}

// Writing to a restored file must not reach the copy, nor a later copy.
func TestCopiesAreIndependent(t *testing.T) {
	ctx, dir := context.Background(), t.TempDir()
	write(t, dir, "mods/A/manifest.json", "one")
	first, err := Create(ctx, dir, "update", nil, nil)
	if err != nil {
		t.Fatal(err)
	}
	second, err := Create(ctx, dir, "update", nil, nil)
	if err != nil || second.ID == first.ID || second.Size != 0 {
		t.Fatalf("second = %+v, %v", second, err)
	}
	for range 2 {
		write(t, dir, "mods/A/manifest.json", "two")
		if err := Restore(ctx, dir, second.ID, nil); err != nil {
			t.Fatal(err)
		}
		if got := tree(t, dir)["mods/A/manifest.json"]; got != "one" {
			t.Fatalf("got %q", got)
		}
	}
	// Removing one copy leaves the other whole.
	if err := Delete(dir, first.ID); err != nil {
		t.Fatal(err)
	}
	write(t, dir, "mods/A/manifest.json", "three")
	if err := Restore(ctx, dir, second.ID, nil); err != nil || tree(t, dir)["mods/A/manifest.json"] != "one" {
		t.Fatal(err)
	}
}

func TestPruneAndIDs(t *testing.T) {
	dir := t.TempDir()
	write(t, dir, "mods/A/manifest.json", "one")
	defer func(f func() time.Time) { now = f }(now)
	at := time.Date(2027, 1, 1, 12, 0, 0, 0, time.Local)
	now = func() time.Time { at = at.Add(time.Minute); return at }
	for range 7 {
		if _, err := Create(context.Background(), dir, "update", nil, nil); err != nil {
			t.Fatal(err)
		}
	}
	if err := Prune(dir, Keep); err != nil {
		t.Fatal(err)
	}
	list, err := List(dir)
	if err != nil || len(list) != Keep || list[0].ID != "20270101-120700" {
		t.Fatalf("list = %+v, %v", list, err)
	}
	for _, id := range []string{"..", "", `..\..\mods`, "20270101-000000"} {
		if Delete(dir, id) == nil || Restore(context.Background(), dir, id, nil) == nil {
			t.Errorf("id %q accepted", id)
		}
	}
}

func TestCancelledCreateLeavesNothing(t *testing.T) {
	dir := t.TempDir()
	write(t, dir, "mods/A/manifest.json", "one")
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if _, err := Create(ctx, dir, "update", nil, nil); err == nil {
		t.Fatal("no error")
	}
	if entries, _ := os.ReadDir(root(dir)); len(entries) != 0 {
		t.Fatalf("left %v", entries)
	}
}
