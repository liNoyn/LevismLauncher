//go:build !windows

package recyclebin

// Capacity is known on Windows only.
func Capacity(string) (capacity int64, ok bool) { return -1, true }
