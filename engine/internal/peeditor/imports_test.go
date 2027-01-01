package peeditor

import (
	"os"
	"testing"
)

func TestImportsDLL(t *testing.T) {
	exe, err := os.Executable()
	if err != nil {
		t.Fatal(err)
	}
	if ok, err := ImportsDLL(exe, "KERNEL32.dll"); err != nil || !ok {
		t.Errorf("kernel32: %v, %v", ok, err)
	}
	if ok, err := ImportsDLL(exe, "PreLoader.dll"); err != nil || ok {
		t.Errorf("PreLoader: %v, %v", ok, err)
	}
}
