package pkgmgr

import (
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/LiteLDev/lip/sdk/go/packagefile"
)

func TestRepairLocalRefs(t *testing.T) {
	dir := filepath.Join(t.TempDir(), "My 世界 + test")
	have, gone := strings.Repeat("a", 64), strings.Repeat("b", 64)
	local := filepath.Join(dir, ".lip", "local")
	if err := os.MkdirAll(local, 0o755); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(local, have), []byte("x"), 0o644); err != nil {
		t.Fatal(err)
	}
	pkg := func(id, ref string) string {
		return `{"manifest":{"format":4,"id":"levimc.internal/mcmod/` + id + `","version":"1.0.0","variants":{"":[{"side":"client","platform":"win-x64"}]}},"variant":"","explicit":true,"ref":"` + ref + `","files":[]}`
	}
	state := `{"format":4,"side":"client","platform":"win-x64","packages":[` +
		pkg("A", "file:///C:/old%20place/.lip/local/"+have) + "," + pkg("B", "file:///C:/old%20place/.lip/local/"+gone) + `]}`
	path := filepath.Join(dir, filepath.FromSlash(packagefile.StateFileName))
	if err := os.WriteFile(path, []byte(state), 0o644); err != nil {
		t.Fatal(err)
	}
	if err := RepairLocalRefs(dir); err != nil {
		t.Fatal(err)
	}
	b, _ := os.ReadFile(path)
	if !strings.Contains(string(b), "%2B%20test/.lip/local/"+have) || !strings.Contains(string(b), "old%20place/.lip/local/"+gone) {
		t.Fatalf("state: %s", b)
	}
	sf, err := packagefile.ReadState(dir)
	if err != nil || len(sf.Packages) != 2 {
		t.Fatalf("the package manager cannot read it: %v", err)
	}
	if err := RepairLocalRefs(t.TempDir()); err != nil {
		t.Errorf("no state file: %v", err)
	}
}
