package modpack_test

import (
	"archive/zip"
	"bytes"
	"context"
	"io"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"testing"

	"github.com/LiteLDev/lip/sdk/go/engine"
	"github.com/LiteLDev/lip/sdk/go/host"
	"github.com/LiteLDev/lip/sdk/go/packagefile"
	"github.com/liteldev/LeviLauncher/internal/liphost"
	"github.com/liteldev/LeviLauncher/internal/modpack"
	"github.com/liteldev/LeviLauncher/internal/pkgmgr"
)

func TestExportSharesWhatTheInstanceHasNow(t *testing.T) {
	ctx := context.Background()
	root := t.TempDir()
	openEng := func(dir string) *engine.Engine {
		env := liphost.NewEnvironment(t.TempDir(), noNetwork{t})
		eng, err := engine.Open(dir, engine.EngineOptions{
			Side:          "client",
			Platform:      "win-x64",
			ProtectedDirs: []string{"mods"},
		}, host.Host{
			GameProvider:   staticGameProvider{build: "1.21.130.3"},
			AssetHandler:   pkgmgr.NewClientAssetHandler(nil),
			SourceProvider: pkgmgr.NewClientSourceProvider("", env),
			Environment:    env,
		})
		if err != nil {
			t.Fatal(err)
		}
		t.Cleanup(func() { _ = eng.Close() })
		return eng
	}

	eng := openEng(root)
	contentDir := t.TempDir()
	var imported []string
	for _, spec := range []struct {
		name  string
		files map[string]string
	}{
		{"Chat.mcmod", map[string]string{
			"manifest.json": `{"name":"Chat","entry":"chat.dll","version":"1.0.0","type":"native"}`, "chat.dll": "c", "lang/en.json": "{}"}},
		{"RP.mcpack", map[string]string{
			"manifest.json": `{"header":{"name":"RP","uuid":"aaaaaaaa-0000-0000-0000-000000000001","version":[1,0,0]},"modules":[{"type":"resources"}]}`}},
		{"Addon.mcaddon", map[string]string{
			"BP/manifest.json": `{"header":{"name":"BP","uuid":"aaaaaaaa-0000-0000-0000-000000000002","version":[1,0,0]},"modules":[{"type":"data"}]}`}},
		{"Sky.mcworld", map[string]string{
			"level.dat": "x", "levelname.txt": "Sky"}},
	} {
		zpath := writeZipFile(t, filepath.Join(contentDir, spec.name), spec.files)
		lp, err := eng.ReadLocal(ctx, zpath)
		if err != nil {
			t.Fatalf("ReadLocal(%s): %v", spec.name, err)
		}
		stored, err := eng.Store(ctx, lp)
		if err != nil {
			t.Fatalf("Store(%s): %v", spec.name, err)
		}
		imported = append(imported, stored)
	}
	if err := eng.Install(ctx, imported, engine.OperationOptions{}); err != nil {
		t.Fatal(err)
	}
	// Since then: the mod was replaced by hand and played with, then turned
	// off; the resource pack and the world were deleted.
	writeFile(t, root, "mods/Chat/manifest.json.close", `{"name":"Chat","entry":"chat.dll","version":"2.0.0","type":"native"}`)
	if err := os.Remove(filepath.Join(root, "mods", "Chat", "manifest.json")); err != nil {
		t.Fatal(err)
	}
	writeFile(t, root, "mods/Chat/chat.dll", "new")
	writeFile(t, root, "mods/Chat/assets/new.png", "p")
	writeFile(t, root, "mods/Chat/config/config.json", `{"mine":1}`)
	writeFile(t, root, "mods/Chat/data/map.bin", "private")
	writeFile(t, root, "mods/Chat/logs/latest.log", "private")
	for _, gone := range []string{"resource_packs", "worlds/Sky"} {
		if err := os.RemoveAll(filepath.Join(root, filepath.FromSlash(gone))); err != nil {
			t.Fatal(err)
		}
	}
	lock, err := packagefile.ReadState(root)
	if err != nil {
		t.Fatal(err)
	}
	src := modpack.Source{InstanceDir: root, Lock: lock, Platform: "win-x64", Game: "1.21.130",
		BehaviorPacks: filepath.Join(root, "behavior_packs"), ResourcePacks: filepath.Join(root, "resource_packs"),
		WorldsDir: filepath.Join(root, "worlds")}
	plan, err := modpack.BuildPlan(src)
	if err != nil {
		t.Fatal(err)
	}
	var got []string
	for _, it := range plan.Items {
		got = append(got, string(it.Kind)+":"+it.Name+":"+it.Detail)
		if it.Kind == modpack.KindMod && !it.Off {
			t.Error("the mod is turned off")
		}
		if it.Kind == modpack.KindConfig && it.Owner != "package:levimc.internal/mcmod/Chat" {
			t.Errorf("owner of the configuration: %q", it.Owner)
		}
	}
	slices.Sort(got)
	if len(got) != 3 || !strings.HasPrefix(got[0], "addon:Addon") || !strings.HasPrefix(got[1], "config:Chat") || got[2] != "mod:Chat:2.0.0" {
		t.Fatalf("items %v", got)
	}
	var out bytes.Buffer
	if err := plan.Write(ctx, src, nil, modpack.Meta{ID: "modpack.local/p", Version: "1.0.0"}, &out, nil); err != nil {
		t.Fatal(err)
	}
	zr, err := zip.NewReader(bytes.NewReader(out.Bytes()), int64(out.Len()))
	if err != nil {
		t.Fatal(err)
	}
	for _, f := range zr.File {
		if !strings.HasSuffix(f.Name, ".mcmod") {
			continue
		}
		in, _ := f.Open()
		data, _ := io.ReadAll(in)
		mod, err := zip.NewReader(bytes.NewReader(data), int64(len(data)))
		if err != nil {
			t.Fatal(err)
		}
		var names []string
		for _, g := range mod.File {
			names = append(names, g.Name)
		}
		slices.Sort(names)
		if want := []string{"assets/new.png", "chat.dll", "lang/en.json", "manifest.json"}; !slices.Equal(names, want) {
			t.Errorf("files of the mod: %v", names)
		}
	}
}
