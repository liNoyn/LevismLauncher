package cli

import (
	"bytes"
	"encoding/json"
	"os"
	"strings"
	"sync"
	"testing"
)

func TestEngineProgressIsJSONLines(t *testing.T) {
	engineMode = true
	defer func() { engineMode = false }()
	var out bytes.Buffer
	c := &Ctx{G: Globals{JSON: true}, errw: &out, streams: &Streams{}, errMu: &sync.Mutex{}}
	p := c.Progress()
	p.Phase("Downloading %s", "1.21")
	p.Bytes(50, 50)
	p.Count(3, 3, "files")
	p.Percent(100)
	p.Done()
	want := []engineProgress{
		{"Downloading 1.21", 0, 0, ""}, {"Downloading 1.21", 50, 50, "bytes"},
		{"Downloading 1.21", 3, 3, "files"}, {"Downloading 1.21", 100, 100, "percent"},
	}
	lines := strings.Split(strings.TrimSpace(out.String()), "\n")
	if len(lines) != len(want) {
		t.Fatalf("got %d lines: %q", len(lines), lines)
	}
	for i, l := range lines {
		var got struct{ Progress engineProgress }
		if err := json.Unmarshal([]byte(l), &got); err != nil || got.Progress != want[i] {
			t.Errorf("line %d = %q (%v), want %+v", i, l, err, want[i])
		}
	}
}

func TestEngineCancelLine(t *testing.T) {
	ch := make(chan os.Signal, 2)
	watchCancel(strings.NewReader("noise\ncancel\n"), ch)
	if len(ch) != 1 {
		t.Fatalf("got %d signals, want 1", len(ch))
	}
	watchCancel(strings.NewReader(""), ch)
	if len(ch) != 1 {
		t.Fatal("the end of stdin must not cancel")
	}
}
