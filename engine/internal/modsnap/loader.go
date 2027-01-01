package modsnap

import (
	"context"
	"debug/pe"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"

	"github.com/liteldev/LeviLauncher/internal/peeditor"
	"github.com/liteldev/LeviLauncher/internal/processinfo"
)

const gameExe = "Minecraft.Windows.exe"

// loadsLoader reports whether the game was changed to load LeviLamina's
// PreLoader.dll, as the hook of its package does.
func loadsLoader(exe string) bool {
	ok, err := peeditor.ImportsDLL(exe, "PreLoader.dll")
	return err == nil && ok
}

// isOriginalOf reports whether bak is the build of the game exe is, without
// LeviLamina.
func isOriginalOf(bak, exe string) bool {
	stamp := func(path string) (uint32, bool) {
		f, err := pe.Open(path)
		if err != nil {
			return 0, false
		}
		defer f.Close()
		return f.TimeDateStamp, true
	}
	a, ok1 := stamp(bak)
	b, ok2 := stamp(exe)
	return ok1 && ok2 && a == b && !loadsLoader(bak)
}

// addLoader changes the game to load LeviLamina again.
var addLoader = func(dir string) error {
	exe := filepath.Join(dir, gameExe)
	// The file may be shared with other instances, and the tool may write to
	// it in place.
	own := exe + ".own"
	_ = os.Remove(own)
	if err := copyFile(context.Background(), exe, own); err != nil {
		return err
	}
	if err := os.Rename(own, exe); err != nil {
		_ = os.Remove(own)
		return err
	}
	cmd := exec.Command(filepath.Join(dir, "PeEditor.exe"), "-mb", "--exe", gameExe, "--inplace")
	cmd.Dir = dir
	processinfo.ConfigureChild(cmd)
	out, err := cmd.CombinedOutput()
	if err != nil {
		return fmt.Errorf("PeEditor.exe: %w: %s", err, strings.TrimSpace(string(out)))
	}
	if !loadsLoader(exe) {
		return fmt.Errorf("PeEditor.exe did not add LeviLamina to the game")
	}
	return nil
}
