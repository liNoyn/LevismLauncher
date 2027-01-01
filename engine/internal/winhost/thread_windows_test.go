package winhost

import (
	"runtime"
	"sync"
	"syscall"
	"testing"
)

// What a dialog does to COM on the window's thread must not reach work that
// runs after the window is gone.
func TestThreadIsNotReused(t *testing.T) {
	ole32 := syscall.NewLazyDLL("ole32.dll")
	for range 5 {
		h, err := New(Options{})
		if err != nil {
			t.Fatal(err)
		}
		h.Dispatch(func() { ole32.NewProc("CoInitializeEx").Call(0, 2) }) // COINIT_APARTMENTTHREADED, left so
		h.Close()
	}
	const n = 24
	var wg, all sync.WaitGroup
	wg.Add(n)
	all.Add(n)
	for range n {
		go func() {
			defer wg.Done()
			runtime.LockOSThread()
			defer runtime.UnlockOSThread()
			hr, _, _ := ole32.NewProc("CoInitializeEx").Call(0, 0)
			if int32(hr) < 0 {
				t.Errorf("CoInitializeEx = %08x", uint32(hr))
			} else {
				defer ole32.NewProc("CoUninitialize").Call()
			}
			all.Done()
			all.Wait()
		}()
	}
	wg.Wait()
}
