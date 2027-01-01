package versions

import (
	"context"
	"testing"
)

func TestJoinURI(t *testing.T) {
	ctx := context.Background()
	for _, tc := range []struct {
		join    Join
		channel string
		want    string
	}{
		{Join{}, "release", ""},
		{Join{WorldID: "ceYre-PJ7D8="}, "release", "minecraft://connect/?localLevelId=ceYre-PJ7D8%3D"},
		{Join{WorldID: "my world+1"}, "preview", "minecraft-preview://connect/?localLevelId=my%20world%2B1"},
		{Join{Host: "play.example.net", Port: 19133}, "beta", "minecraft://connect/?serverUrl=play.example.net&serverPort=19133"},
		{Join{Host: "a&calc", Port: 1}, "release", "minecraft://connect/?serverUrl=a%26calc&serverPort=1"},
	} {
		if got := JoinURI(WithJoin(ctx, tc.join), tc.channel); got != tc.want {
			t.Errorf("JoinURI(%+v) = %q, want %q", tc.join, got, tc.want)
		}
	}
	if got := JoinURI(ctx, "release"); got != "" {
		t.Errorf("no target: %q", got)
	}
}
