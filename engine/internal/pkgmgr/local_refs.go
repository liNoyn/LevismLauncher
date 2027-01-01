package pkgmgr

import (
	"net/url"
	"os"
	"path/filepath"
	"regexp"
	"strings"

	"github.com/LiteLDev/lip/sdk/go/packagefile"
)

// The state file names the archive of a content package by its full path,
// <instance>/.lip/local/<sha256>. When the folder of the instance is renamed
// or copied, these paths still lead to the old folder: the archives in the
// new one count as unused, and are gone with the old one.

// localRef matches such a path in the state file.
var localRef = regexp.MustCompile(`"file://[^"]*/\.lip/local/([0-9a-f]{64})"`)

// RepairLocalRefs makes the state file of the instance in dir name its own
// archives. Paths to archives that dir does not have are left alone. No
// package operation may run on dir meanwhile.
func RepairLocalRefs(dir string) error {
	path := filepath.Join(dir, filepath.FromSlash(packagefile.StateFileName))
	data, err := os.ReadFile(path)
	if err != nil {
		if os.IsNotExist(err) {
			return nil
		}
		return err
	}
	base := localRefBase(dir)
	if base == "" {
		return nil
	}
	fixed := localRef.ReplaceAllStringFunc(string(data), func(quoted string) string {
		hash := localRef.FindStringSubmatch(quoted)[1]
		if info, err := os.Stat(filepath.Join(dir, ".lip", "local", hash)); err != nil || !info.Mode().IsRegular() {
			return quoted
		}
		return `"` + base + hash + `"`
	})
	if fixed == string(data) || !validWorkspace([]byte(fixed), path) {
		return nil
	}
	return writeStateFile(path, []byte(fixed))
}

// localRefBase is the file: URI of dir/.lip/local/, or "" when dir is not on
// a drive (or, elsewhere, not absolute).
func localRefBase(dir string) string {
	abs, err := filepath.Abs(dir)
	if err != nil {
		return ""
	}
	slash := filepath.ToSlash(abs)
	if strings.HasPrefix(slash, "//") {
		return ""
	}
	segments := strings.Split(strings.TrimPrefix(slash, "/"), "/")
	for i, s := range segments {
		if i == 0 && len(s) == 2 && s[1] == ':' {
			continue // the drive
		}
		// Like the package manager writes them; "+" is not a space in a path.
		segments[i] = strings.ReplaceAll(url.QueryEscape(s), "+", "%20")
	}
	return "file:///" + strings.Join(segments, "/") + "/.lip/local/"
}
