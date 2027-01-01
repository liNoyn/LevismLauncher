package mcservice

import (
	"errors"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"

	"github.com/liteldev/LeviLauncher/internal/fsx"
	"github.com/liteldev/LeviLauncher/internal/types"
)

// ErrServerField is a server name or address that the game's list, whose
// fields are separated by colons, cannot hold.
var ErrServerField = errors.New("a server name or address must be one line without a colon")

// serversFile is the server list of an instance and player, or "".
func serversFile(versionName, player string) string {
	roots := GetContentRoots(versionName)
	comMojang := roots.ComMojangRoot
	if comMojang == "" && roots.UsersRoot != "" && player != "" && filepath.Base(player) == player && player != "." && player != ".." {
		comMojang = filepath.Join(roots.UsersRoot, player, "games", "com.mojang")
	}
	if comMojang == "" {
		return ""
	}
	return filepath.Join(comMojang, "minecraftpe", "external_servers.txt")
}

// SaveServers replaces the server list. A server without an Index is new.
// Lines that are not servers are kept, and the list as it was before stays
// in external_servers.txt_leviold.
func SaveServers(versionName, player string, servers []types.Server) error {
	path := serversFile(versionName, player)
	if path == "" {
		return errors.New("cannot locate the server list")
	}
	old, err := os.ReadFile(path)
	if err != nil && !os.IsNotExist(err) {
		return err
	}
	data, err := formatServers(old, servers, time.Now())
	if err != nil {
		return err
	}
	if len(old) > 0 {
		if err := fsx.WriteFileAtomic(path+"_leviold", old, 0o644); err != nil {
			return err
		}
	}
	return fsx.WriteFileAtomic(path, data, 0o644)
}

// formatServers writes the servers in the format of external_servers.txt.
// The numbers of the servers stay, unless their order changed.
func formatServers(old []byte, servers []types.Server, now time.Time) ([]byte, error) {
	position := map[string]int{}
	highest := 0
	var rest []string
	for i, line := range strings.Split(string(old), "\n") {
		line = strings.TrimRight(line, "\r")
		if line == "" {
			continue
		}
		parts := strings.Split(line, ":")
		if len(parts) < 5 {
			rest = append(rest, line)
			continue
		}
		position[parts[0]] = i
		if n, err := strconv.Atoi(parts[0]); err == nil {
			highest = max(highest, n)
		}
	}
	renumber, last := false, -1
	used := map[string]bool{}
	for _, s := range servers {
		if s.Index == "" {
			continue
		}
		at, known := position[s.Index]
		renumber = renumber || !known || at < last || used[s.Index]
		used[s.Index], last = true, at
	}
	// The game lists by number or by line: a new server that is not at the
	// end needs new numbers too.
	for i, s := range servers {
		renumber = renumber || s.Index == "" && i+1 < len(servers) && servers[i+1].Index != ""
	}
	var b strings.Builder
	for i, s := range servers {
		index := s.Index
		if index == "" {
			highest++
			index = strconv.Itoa(highest)
		}
		if renumber {
			index = strconv.Itoa(i + 1)
		}
		if s.Timestamp <= 0 {
			s.Timestamp = now.Unix()
		}
		fields := []string{index, strings.TrimSpace(s.Name), strings.TrimSpace(s.IP), strings.TrimSpace(s.Port), strconv.FormatInt(s.Timestamp, 10)}
		for _, f := range fields {
			if f == "" || strings.ContainsAny(f, ":\r\n") {
				return nil, ErrServerField
			}
		}
		b.WriteString(strings.Join(fields, ":") + "\n")
	}
	for _, line := range rest {
		b.WriteString(line + "\n")
	}
	return []byte(b.String()), nil
}
