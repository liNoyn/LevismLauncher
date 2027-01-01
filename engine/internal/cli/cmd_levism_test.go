package cli

import (
	"context"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/liteldev/LeviLauncher/internal/mcservice"
	"github.com/liteldev/LeviLauncher/internal/types"
	"github.com/liteldev/LeviLauncher/internal/utils"
	"github.com/liteldev/LeviLauncher/internal/versions"
)

func TestServerSave(t *testing.T) {
	h := newContentHarness(t)
	h.addGDK("Survival", "1.21.50.7", "111")
	saved := serverSaveFn
	t.Cleanup(func() { serverSaveFn = saved })
	var got []types.Server
	var fail error
	serverSaveFn = func(inst, player string, list []types.Server) error {
		if inst != "Survival" || player != "111" {
			t.Errorf("saved to %s %s", inst, player)
		}
		got = list
		return fail
	}
	code, _, errs := h.run("server", "save", `[{"index":"3","name":"Hive","host":"h.net","port":19132,"added":"2023-11-14T22:13:20Z"},{"name":"New","host":"n.net","port":1}]`)
	if code != 0 || len(got) != 2 || got[0] != (types.Server{Index: "3", Name: "Hive", IP: "h.net", Port: "19132", Timestamp: 1700000000}) ||
		got[1] != (types.Server{Name: "New", IP: "n.net", Port: "1"}) {
		t.Fatalf("save: %d %s %+v", code, errs, got)
	}
	for _, bad := range []string{"{", `[{"name":"x","host":"","port":1}]`, `[{"name":"x","host":"y","port":70000}]`} {
		if code, _, _ := h.run("server", "save", bad); code != ExitUsage {
			t.Errorf("%s: %d", bad, code)
		}
	}
	fail = mcservice.ErrServerField
	if code, _, _ := h.run("server", "save", "[]"); code != ExitUsage {
		t.Errorf("bad field: %d", code)
	}
	fail = errors.New("denied")
	if code, _, _ := h.run("server", "save", "[]"); code != ExitFailure {
		t.Errorf("write failure: %d", code)
	}
}

func TestWorldDuplicate(t *testing.T) {
	h := newContentHarness(t)
	r := h.addGDK("Survival", "1.21.50.7", "111")
	dir := makeWorld(t, worldsDirOf(r, "111"), "abc=", "Mine")
	instWriteFile(t, filepath.Join(dir, "db", "000001.ldb"), "data")
	for _, want := range []string{"abc=_1", "abc=_2"} {
		code, out, errs := h.run("world", "duplicate", "abc=", "Copy", "--json")
		if code != 0 {
			t.Fatalf("duplicate: %d %s", code, errs)
		}
		res := decodeJSON[worldListItem](t, out)
		if res.ID != want || mcservice.GetWorldLevelName(res.Path) != "Copy" || !utils.FileExists(filepath.Join(res.Path, "db", "000001.ldb")) {
			t.Fatalf("copy: %+v", res)
		}
		if name, ok, _ := worldLevelNameField(res.Path); !ok || name != "Copy" {
			t.Fatalf("LevelName: %q", name)
		}
	}
	if mcservice.GetWorldLevelName(dir) != "Mine" {
		t.Error("the original was renamed")
	}
}

func TestLaunchJoin(t *testing.T) {
	f := newLaunchFakes(t)
	f.add("Survival", "1.21.50.07", "release", "gdk", false)
	real, uri := launchGame, ""
	launchGame = func(ctx context.Context, name string, check bool) string {
		uri = versions.JoinURI(ctx, "release")
		return real(ctx, name, check)
	}
	for _, tc := range []struct{ flag, value, want string }{
		{"--world", "abc", "minecraft://connect/?localLevelId=abc"},
		{"--server", "h.net", "minecraft://connect/?serverUrl=h.net&serverPort=19132"},
		{"--server", "h.net:5", "minecraft://connect/?serverUrl=h.net&serverPort=5"},
	} {
		f.pids = map[string][]uint32{}
		if code, _, errs := f.h.run("launch", "Survival", tc.flag, tc.value); code != 0 || uri != tc.want {
			t.Errorf("%s %s: %d %q %s", tc.flag, tc.value, code, uri, errs)
		}
	}
	f.pids = map[string][]uint32{}
	if code, _, _ := f.h.run("launch", "Survival", "--world", "a", "--server", "b"); code != ExitUsage {
		t.Errorf("both: %d", code)
	}
	if code, _, _ := f.h.run("launch", "Survival", "--server", "b:x"); code != ExitUsage {
		t.Errorf("bad port: %d", code)
	}
}

func TestInstanceCloneWithout(t *testing.T) {
	f := newInstFakes(t)
	a := f.add("A", "1.21.50.07", "release", "gdk", true)
	com := filepath.Join(a.Dir, "Minecraft Bedrock", "Users", "1", "games", "com.mojang")
	files := map[string]string{ // part -> file
		"worlds":         filepath.Join(com, "minecraftWorlds", "w", "level.dat"),
		"options":        filepath.Join(com, "minecraftpe", "options.txt"),
		"servers":        filepath.Join(com, "minecraftpe", "external_servers.txt"),
		"resource-packs": filepath.Join(com, "resource_packs", "p", "manifest.json"),
		"behavior-packs": filepath.Join(com, "behavior_packs", "p", "manifest.json"),
		"screenshots":    filepath.Join(com, "Screenshots", "1", "a.jpeg"),
		"":               filepath.Join(com, "custom_skins", "s.png"),
	}
	for _, p := range files {
		instWriteFile(t, p, "x")
	}
	if code, _, _ := f.h.run("instance", "clone", "A", "Z", "--without", "nothing"); code != ExitUsage {
		t.Fatalf("unknown part: %d", code)
	}
	for part := range files {
		name := "C" + part
		args := []string{"instance", "clone", "A", name, "--json"}
		if part != "" {
			args = append(args, "--without", part)
		}
		code, out, errs := f.h.run(args...)
		if code != 0 {
			t.Fatalf("%s: %d %s", part, code, errs)
		}
		res := decodeJSON[instCloneResult](t, out)
		for p, file := range files {
			rel, _ := filepath.Rel(a.Dir, file)
			if got, want := utils.FileExists(filepath.Join(res.Path, rel)), p != part || part == ""; got != want {
				t.Errorf("without %q: %s copied = %v", part, rel, got)
			}
		}
	}
}

func TestInstanceCloneWithoutMods(t *testing.T) {
	w := newModWorld(t)
	inst := w.survival()
	w.states["Clean"] = w.states["Survival"]
	code, _, errs := w.h.run("instance", "clone", "Survival", "Clean", "--without", "mods")
	if code != 0 {
		t.Fatalf("clone: %d %s", code, errs)
	}
	calls := strings.Join(w.calls, "\n")
	if !strings.Contains(calls, "remove Tweaks") || !strings.Contains(calls, "uninstall Clean github.com/LiteLDev/LegacyMoney") {
		t.Errorf("calls: %s", calls)
	}
	left, _ := os.ReadDir(filepath.Join(filepath.Dir(inst.Dir), "Clean", "mods"))
	if len(left) != 1 || left[0].Name() != "LeviLamina" {
		t.Errorf("left in the copy: %v", left)
	}
	if all, _ := os.ReadDir(filepath.Join(inst.Dir, "mods")); len(all) < 3 {
		t.Errorf("left in the original: %v", all)
	}
	if strings.Contains(calls, "uninstall Survival") {
		t.Error("removed mods of the original")
	}
}

func TestModListLook(t *testing.T) {
	dir := t.TempDir()
	mod := filepath.Join(dir, "mods", "M")
	instWriteFile(t, filepath.Join(mod, "manifest.json"),
		`{"description":"d","modmenu":{"icon":"art/i.png","links":{"source":"https://example.com/m","homepage":"javascript:x"}}}`)
	instWriteFile(t, filepath.Join(mod, "icon.png"), "x")
	instWriteFile(t, filepath.Join(mod, "art", "i.png"), "x")
	look := modReadLook(Instance{Dir: dir}, []string{"M", "../M"})
	if look.Icon != filepath.Join(mod, "art", "i.png") || look.Description != "d" || look.Homepage != "https://example.com/m" || look.Modified == nil || look.Size == 0 {
		t.Errorf("look: %+v", look)
	}
	_ = os.Remove(filepath.Join(mod, "art", "i.png"))
	if look := modReadLook(Instance{Dir: dir}, []string{"M"}); look.Icon != filepath.Join(mod, "icon.png") {
		t.Errorf("fallback icon: %q", look.Icon)
	}
}

func TestPackToggleGlobal(t *testing.T) {
	h := newContentHarness(t)
	r := h.addGDK("Survival", "1.26.60.5", "111")
	for _, n := range []string{"A", "B", "C"} {
		mustWrite(t, filepath.Join(r.ResourcePacks, n, "manifest.json"), packManifest("u-"+strings.ToLower(n), n, "resources"))
	}
	mustWrite(t, filepath.Join(r.BehaviorPacks, "D", "manifest.json"), packManifest("u-d", "D", "data"))
	file := filepath.Join(r.UsersRoot, "111", "games", "com.mojang", "minecraftpe", "global_resource_packs.json")
	mustWrite(t, file, "\n[\n{\"pack_id\":\"U-A\",\"subpack\":\"hd\",\"version\":[1,0,0],\"extra\":7},{\"pack_id\":\"other\",\"version\":[1,0,0]},{\"pack_id\":\"u-b\",\"version\":[1,0,0]}\n]\n")
	ids := func() string {
		list, err := packReadActive(file)
		if err != nil {
			t.Fatal(err)
		}
		var out []string
		for _, p := range list {
			out = append(out, p.id())
		}
		return strings.Join(out, " ")
	}
	enabled := func(args ...string) string {
		code, out, errs := h.run(append([]string{"pack", "list", "--json"}, args...)...)
		if code != 0 {
			t.Fatalf("list %v: %d %s", args, code, errs)
		}
		var on []string
		for _, p := range decodeJSON[[]packEntry](t, out) {
			if p.Enabled != nil && *p.Enabled {
				on = append(on, p.Name)
			}
		}
		return strings.Join(on, " ")
	}
	if got := enabled("--active"); got != "A B" {
		t.Fatalf("enabled: %q", got)
	}
	run := func(want int, args ...string) {
		t.Helper()
		if code, _, errs := h.run(args...); code != want {
			t.Fatalf("%v: %d %s", args, code, errs)
		}
	}
	run(0, "pack", "disable", "A")
	if got := ids(); got != "other u-b" {
		t.Fatalf("after disable: %q", got)
	}
	run(0, "pack", "enable", "C")
	if got := ids(); got != "u-c other u-b" {
		t.Fatalf("a new pack goes on top: %q", got)
	}
	run(0, "pack", "disable", "C")
	run(0, "pack", "enable", "A", "B")
	list, _ := packReadActive(file)
	if got := ids(); got != "u-a other u-b" || string(list[0]["subpack"]) != `"hd"` || string(list[0]["extra"]) != "7" {
		t.Fatalf("the place and settings must return: %q %v", got, list[0])
	}
	run(ExitUsage, "pack", "enable", "D")

	world := makeWorld(t, worldsDirOf(r, "111"), "abc=", "Mine")
	run(0, "pack", "enable", "D", "C", "--world", "Mine")
	if got := enabled("--world", "abc="); got != "C D" {
		t.Fatalf("in the world: %q", got)
	}
	if b, _ := os.ReadFile(filepath.Join(world, "world_behavior_packs.json")); !strings.Contains(string(b), `"u-d"`) {
		t.Fatalf("behavior file: %s", b)
	}
	if got := ids(); got != "u-a other u-b" {
		t.Fatalf("the world changed the global packs: %q", got)
	}
	// A file that cannot be read is never replaced.
	mustWrite(t, file, "{broken")
	run(ExitFailure, "pack", "list", "--active")
	if code, _, _ := h.run("pack", "enable", "C"); code == 0 {
		t.Error("changed a broken file")
	}
	if b, _ := os.ReadFile(file); string(b) != "{broken" {
		t.Errorf("overwrote: %s", b)
	}
}

func TestModLock(t *testing.T) {
	w := newModWorld(t)
	w.survival()
	list := func() modListItem {
		_, out, _ := w.h.run("mod", "list", "--json")
		for _, m := range decodeJSON[[]modListItem](t, out) {
			if m.Ref == "LiteLDev/LegacyMoney" {
				return m
			}
		}
		t.Fatalf("not listed: %s", out)
		return modListItem{}
	}
	if m := list(); m.Locked || !m.Outdated {
		t.Fatalf("before: %+v", m)
	}
	if code, _, errs := w.h.run("mod", "lock", "LegacyMoney"); code != 0 {
		t.Fatalf("lock: %d %s", code, errs)
	}
	if m := list(); !m.Locked || m.Outdated {
		t.Fatalf("locked: %+v", m)
	}
	n := len(w.calls)
	for _, args := range [][]string{{"--all"}, {"LegacyMoney"}} {
		if code, _, errs := w.h.run(append([]string{"mod", "update", "-y"}, args...)...); code != 0 || len(w.calls) != n || !strings.Contains(errs, "locked") {
			t.Fatalf("update %v: %d %s %v", args, code, errs, w.calls[n:])
		}
	}
	if code, _, _ := w.h.run("mod", "lock", "Tweaks"); code == 0 {
		t.Error("locked a mod that is not in the catalogue")
	}
	if code, _, _ := w.h.run("mod", "unlock", "LegacyMoney"); code != 0 || list().Locked {
		t.Error("still locked")
	}
}

func TestModWithStaleClosedManifestIsOn(t *testing.T) {
	w := newModWorld(t)
	inst := w.survival()
	closed := filepath.Join(inst.Dir, "mods", "Tweaks", "manifest.json.close")
	instWriteFile(t, closed, `{"name":"Tweaks","version":"0.0.1","type":"native","entry":"x.dll"}`)
	_, out, _ := w.h.run("mod", "list", "--json")
	for _, m := range decodeJSON[[]modListItem](t, out) {
		if m.Ref == "Tweaks" && (!m.Enabled || m.Version == "0.0.1") {
			t.Errorf("the game loads it: %+v", m)
		}
	}
}

func TestLaunchFollowsGameWithoutWindow(t *testing.T) {
	f := newLaunchFakes(t)
	f.add("Survival", "1.21.50.07", "release", "gdk", false)
	f.outcome = "ERR_LAUNCH_TIMEOUT"
	code, out, errs := f.h.run("launch", "Survival", "--wait-exit", "--json")
	res := decodeJSON[launchResult](t, out)
	if code != 0 || res.State != "exited" || !strings.Contains(errs, "window was not seen") {
		t.Fatalf("%d %+v %s", code, res, errs)
	}
	// Without a game process it still is a failure.
	f.pids = map[string][]uint32{}
	f.startPID = 0
	launchGamePIDs = func(string) []uint32 { return nil }
	if code, _, _ := f.h.run("launch", "Survival", "--wait-exit"); code == 0 {
		t.Error("no process, no failure")
	}
}

func TestServerSaveAsksWhileRunning(t *testing.T) {
	h := newContentHarness(t)
	h.addGDK("Survival", "1.21.50.7", "111")
	savedFn, savedProcs := serverSaveFn, minecraftProcesses
	t.Cleanup(func() { serverSaveFn, minecraftProcesses = savedFn, savedProcs })
	saves := 0
	serverSaveFn = func(string, string, []types.Server) error { saves++; return nil }
	minecraftProcesses = func() []types.ProcessInfo {
		return []types.ProcessInfo{{Pid: 7, IsLauncher: true, VersionName: "Survival"}}
	}
	code, _, errs := h.run("server", "save", "[]", "--json", "--no-input")
	if code == 0 || saves != 0 || !strings.Contains(errs, "ERR_CONFIRMATION_REQUIRED") || !strings.Contains(errs, "server list") {
		t.Fatalf("%d %d %s", code, saves, errs)
	}
	if code, _, errs := h.run("server", "save", "[]", "--yes"); code != 0 || saves != 1 {
		t.Fatalf("--yes: %d %s", code, errs)
	}
}

func TestInstanceLongPathIsNotTrashable(t *testing.T) {
	dir := `C:\` + strings.Repeat("d", 97) // 100 long
	if instHasLongPath(dir, []string{strings.Repeat("f", 158)}) {
		t.Error("259 characters are fine")
	}
	if !instHasLongPath(dir, []string{"a", strings.Repeat("f", 159)}) {
		t.Error("260 characters are too long")
	}
}
