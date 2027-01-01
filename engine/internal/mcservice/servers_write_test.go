package mcservice

import (
	"errors"
	"testing"
	"time"

	"github.com/liteldev/LeviLauncher/internal/types"
)

func TestFormatServers(t *testing.T) {
	now := time.Unix(1700000000, 0)
	old := []byte("1:A:a.net:19132:10\r\n9:B:b.net:19133:20\nodd line\n")
	a := types.Server{Index: "1", Name: "A", IP: "a.net", Port: "19132", Timestamp: 10}
	b := types.Server{Index: "9", Name: "B", IP: "b.net", Port: "19133", Timestamp: 20}
	n := types.Server{Name: " New ", IP: "n.net", Port: "1"}
	for name, tc := range map[string]struct {
		in   []types.Server
		want string
	}{
		"unchanged": {[]types.Server{a, b}, "1:A:a.net:19132:10\n9:B:b.net:19133:20\nodd line\n"},
		"removed":   {[]types.Server{b}, "9:B:b.net:19133:20\nodd line\n"},
		"appended":  {[]types.Server{a, b, n}, "1:A:a.net:19132:10\n9:B:b.net:19133:20\n10:New:n.net:1:1700000000\nodd line\n"},
		"moved":     {[]types.Server{b, a}, "1:B:b.net:19133:20\n2:A:a.net:19132:10\nodd line\n"},
		"inserted":  {[]types.Server{a, n, b}, "1:A:a.net:19132:10\n2:New:n.net:1:1700000000\n3:B:b.net:19133:20\nodd line\n"},
		"empty":     {nil, "odd line\n"},
	} {
		got, err := formatServers(old, tc.in, now)
		if err != nil || string(got) != tc.want {
			t.Errorf("%s: %q, %v; want %q", name, got, err, tc.want)
		}
	}
	for _, bad := range []types.Server{{Name: "a:b", IP: "x", Port: "1"}, {Name: "a", IP: "::1", Port: "1"}, {Name: "a\nb", IP: "x", Port: "1"}, {Name: "", IP: "x", Port: "1"}} {
		if _, err := formatServers(nil, []types.Server{bad}, now); !errors.Is(err, ErrServerField) {
			t.Errorf("%+v: %v", bad, err)
		}
	}
}
