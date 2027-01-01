// Package recyclebin tells what the recycle bin of a drive can take. Windows
// deletes for good, without a word to a program, what does not fit in it.
package recyclebin

import (
	"path/filepath"
	"strings"

	"golang.org/x/sys/windows"
	"golang.org/x/sys/windows/registry"
)

const (
	bucketKey = `Software\Microsoft\Windows\CurrentVersion\Explorer\BitBucket\Volume\`
	policyKey = `Software\Microsoft\Windows\CurrentVersion\Policies\Explorer`
)

func dword(root registry.Key, path, name string) (uint64, bool) {
	k, err := registry.OpenKey(root, path, registry.QUERY_VALUE)
	if err != nil {
		return 0, false
	}
	defer k.Close()
	v, _, err := k.GetIntegerValue(name)
	return v, err == nil
}

// Capacity returns how many bytes the recycle bin for path takes, -1 when
// Windows does not say. ok is false when files there are deleted for good.
func Capacity(path string) (capacity int64, ok bool) {
	for _, root := range []registry.Key{registry.CURRENT_USER, registry.LOCAL_MACHINE} {
		if v, _ := dword(root, policyKey, "NoRecycleFiles"); v != 0 {
			return 0, false
		}
	}
	abs, err := filepath.Abs(path)
	if err != nil {
		return 0, false
	}
	p, err := windows.UTF16PtrFromString(abs)
	if err != nil {
		return 0, false
	}
	mount := make([]uint16, windows.MAX_LONG_PATH)
	if err := windows.GetVolumePathName(p, &mount[0], uint32(len(mount))); err != nil {
		return 0, false
	}
	if windows.GetDriveType(&mount[0]) != windows.DRIVE_FIXED {
		return 0, false
	}
	volume := make([]uint16, 64)
	if err := windows.GetVolumeNameForVolumeMountPoint(&mount[0], &volume[0], uint32(len(volume))); err != nil {
		return -1, true
	}
	// \\?\Volume{guid}\
	guid := strings.TrimSuffix(strings.TrimPrefix(windows.UTF16ToString(volume), `\\?\Volume`), `\`)
	if v, _ := dword(registry.CURRENT_USER, bucketKey+guid, "NukeOnDelete"); v != 0 {
		return 0, false
	}
	if mb, found := dword(registry.CURRENT_USER, bucketKey+guid, "MaxCapacity"); found {
		return int64(mb) << 20, true
	}
	return -1, true
}
