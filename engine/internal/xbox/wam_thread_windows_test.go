package xbox

import (
	"errors"
	"runtime"
	"sync"
	"testing"

	"github.com/go-ole/go-ole"
)

// Threads that a dialog left in a single-threaded apartment are passed over.
func TestWAMThreadAvoidsOtherApartments(t *testing.T) {
	const n = 12
	var held, left sync.WaitGroup
	held.Add(n)
	left.Add(n)
	release := make(chan struct{})
	for range n {
		go func() {
			defer left.Done()
			runtime.LockOSThread()
			defer runtime.UnlockOSThread() // back to the pool as it is
			if err := initializeWAM(0); err != nil {
				t.Errorf("STA: %v", err)
			}
			held.Done()
			<-release
		}()
	}
	held.Wait()
	close(release)
	left.Wait()
	// The pool now has threads on which the plain call fails.
	spoiled := false
	for range n {
		done := make(chan struct{})
		go func() {
			defer close(done)
			runtime.LockOSThread()
			defer runtime.UnlockOSThread()
			if err := initializeWAM(roInitMultithreaded); err != nil {
				var oleErr *ole.OleError
				spoiled = spoiled || errors.As(err, &oleErr)
				return
			}
			uninitializeWAM()
		}()
		<-done
	}
	if !spoiled {
		t.Log("no spoiled thread was reused; the test shows little")
	}
	for range 2 * n {
		ran := false
		if err := onWAMThread(func() error { ran = true; return nil }); err != nil || !ran {
			t.Fatalf("ran=%v err=%v", ran, err)
		}
	}
	want := errors.New("x")
	if err := onWAMThread(func() error { return want }); err != want {
		t.Fatalf("error = %v", err)
	}
}
