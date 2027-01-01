package mods

import (
	"os"
	"path/filepath"

	"github.com/liteldev/LeviLauncher/internal/utils"
)

// OffFolders returns the mod folders of an instance that are turned off.
func OffFolders(instanceDir string) []string {
	root := filepath.Join(instanceDir, "mods")
	var out []string
	for _, name := range utils.GetDirNames(root) {
		manifest := filepath.Join(root, name, "manifest.json")
		if !utils.FileExists(manifest) && utils.FileExists(manifest+".close") {
			out = append(out, name)
		}
	}
	return out
}

// KeepOff turns the mods in folders off again: a package that is updated
// brings its manifest.json, which would turn a mod on that was off.
func KeepOff(instanceDir string, folders []string) error {
	for _, name := range folders {
		manifest := filepath.Join(instanceDir, "mods", name, "manifest.json")
		if !utils.FileExists(manifest) {
			continue
		}
		if err := os.Rename(manifest, manifest+".close"); err != nil {
			return err
		}
	}
	return nil
}
