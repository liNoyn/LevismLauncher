package mcservice

import (
	"context"
	"os"
	"path/filepath"
	"testing"

	"github.com/liteldev/LeviLauncher/internal/types"
	"github.com/liteldev/LeviLauncher/internal/versions"
)

// The game's settings, server list and active packs are part of a backup
// (LiteLDev/LeviLauncher#358).
func TestBackupKeepsGameSettings(t *testing.T) {
	_, appDataDir, versionsDir := setupInstanceBackupEnv(t)
	versionDir := createTestInstance(t, versionsDir, "Source", versions.VersionMeta{GameVersion: "1.21.80", Type: "release", EnableIsolation: true})
	gameData := createTestGameDataDir(t, versionDir, appDataDir, false, true)
	files := map[string]string{
		"Users/PlayerOne/games/com.mojang/minecraftpe/options.txt":                "gfx_fov:95",
		"Users/PlayerOne/games/com.mojang/minecraftpe/global_resource_packs.json": "[]",
		"Users/PlayerOne/games/com.mojang/minecraftpe/external_servers.txt":       "1:A:a.net:19132:1",
		"Users/Shared/games/com.mojang/minecraftpe/options.txt":                   "shared:1",
	}
	write := func(rel, data string) {
		p := filepath.Join(gameData, filepath.FromSlash(rel))
		if err := os.MkdirAll(filepath.Dir(p), 0o755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(p, []byte(data), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	for rel, data := range files {
		write(rel, data)
	}
	backup := BackupInstance("Source", types.InstanceBackupRequest{Scopes: []string{instanceBackupScopeGameData},
		ScopeModes: map[string]string{instanceBackupScopeGameData: instanceBackupModeSafe}})
	if backup.ErrorCode != "" {
		t.Fatalf("backup: %+v", backup)
	}
	for _, reset := range []func(){
		func() { _ = os.RemoveAll(filepath.Join(gameData, "Users")) },
		func() { write("Users/PlayerOne/games/com.mojang/minecraftpe/options.txt", "default") },
	} {
		reset()
		res := RestoreInstanceBackup(context.Background(), "Source", types.InstanceBackupRestoreRequest{ArchivePath: backup.ArchivePath,
			Scopes: []string{instanceBackupScopeGameData}})
		if res.ErrorCode != "" {
			t.Fatalf("restore: %+v", res)
		}
		for rel, want := range files {
			if b, _ := os.ReadFile(filepath.Join(gameData, filepath.FromSlash(rel))); string(b) != want {
				t.Errorf("%s = %q", rel, b)
			}
		}
	}
}
