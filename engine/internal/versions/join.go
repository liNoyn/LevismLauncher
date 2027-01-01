package versions

import (
	"context"
	"net/url"
	"strconv"
	"strings"
)

// Join is what the game opens right after it starts: a world or a server.
type Join struct {
	WorldID string // folder name of a world of the player who is signed in
	Host    string
	Port    int
}

type joinKey struct{}

// WithJoin makes a launch with ctx open j.
func WithJoin(ctx context.Context, j Join) context.Context {
	return context.WithValue(ctx, joinKey{}, j)
}

// JoinURI is the link that makes the game open the target of ctx, or "".
func JoinURI(ctx context.Context, channel string) string {
	j, _ := ctx.Value(joinKey{}).(Join)
	query := ""
	switch {
	case j.WorldID != "":
		query = "localLevelId=" + escapeQuery(j.WorldID)
	case j.Host != "":
		query = "serverUrl=" + escapeQuery(j.Host) + "&serverPort=" + strconv.Itoa(j.Port)
	default:
		return ""
	}
	protocol := "minecraft:"
	if strings.EqualFold(strings.TrimSpace(channel), "preview") {
		protocol = "minecraft-preview:"
	}
	return protocol + "//connect/?" + query
}

// escapeQuery escapes a value, with %20 for a space: the game is not a web
// server, which would know "+".
func escapeQuery(s string) string {
	return strings.ReplaceAll(url.QueryEscape(s), "+", "%20")
}
