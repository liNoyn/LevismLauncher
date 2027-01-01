package cli

import (
	"bufio"
	"encoding/json"
	"fmt"
	"io"
	"os"
	"strings"
	"time"
)

// engineMode makes Progress write JSON lines (progressJSON), also with
// --json. Set once by RunEngine before the command starts.
var engineMode bool

// RunEngine is Run for a graphical front end that starts this process and
// reads its pipes:
//
//   - progress is one JSON object per line on stderr, {"progress":{...}};
//   - a line "cancel" on stdin does what Ctrl-C does. The end of stdin does
//     not cancel, so an installation survives its front end.
func RunEngine(args []string) int {
	engineMode = true
	notifyInterrupt = func(ch chan<- os.Signal) func() {
		go watchCancel(os.Stdin, ch)
		return func() {}
	}
	return Run(args)
}

func watchCancel(r io.Reader, ch chan<- os.Signal) {
	if r == nil {
		return
	}
	sc := bufio.NewScanner(r)
	for sc.Scan() {
		if strings.TrimSpace(sc.Text()) == "cancel" {
			select {
			case ch <- os.Interrupt:
			default:
			}
		}
	}
}

// engineProgress is the payload of a progress line. Total is 0 when unknown;
// Unit is "bytes", "percent" or the name of what is counted.
type engineProgress struct {
	Label string `json:"label"`
	Done  int64  `json:"done"`
	Total int64  `json:"total"`
	Unit  string `json:"unit"`
}

// emitJSON writes a progress line, at most ten a second unless force is set.
// It reports whether the progress is in JSON mode.
func (p *Progress) emitJSON(done, total int64, unit string, force bool) bool {
	if p.mode != progressJSON {
		return false
	}
	p.c.errMu.Lock()
	defer p.c.errMu.Unlock()
	if !force && time.Since(p.lastDraw) < 100*time.Millisecond {
		return true
	}
	p.emitJSONLocked(done, total, unit)
	return true
}

// emitJSONLocked writes a progress line; the caller holds errMu.
func (p *Progress) emitJSONLocked(done, total int64, unit string) {
	b, _ := json.Marshal(map[string]engineProgress{
		"progress": {Label: p.label, Done: done, Total: total, Unit: unit},
	})
	fmt.Fprintf(p.c.errw, "%s\n", b)
	p.lastDraw = time.Now()
}

// engineEvent tells the front end about a moment inside a running command,
// as {"event":{"name":...,"pid":...}}. It does nothing outside RunEngine.
func (c *Ctx) engineEvent(name string, pid *int) {
	if !engineMode {
		return
	}
	b, _ := json.Marshal(map[string]any{"event": map[string]any{"name": name, "pid": pid}})
	c.errf("%s\n", b)
}
