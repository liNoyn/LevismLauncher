package cli

import (
	"encoding/json"
	"errors"
	"fmt"
	"strconv"
	"strings"
	"time"

	"github.com/liteldev/LeviLauncher/internal/mcservice"
	"github.com/liteldev/LeviLauncher/internal/types"
)

var serverSaveFn = mcservice.SaveServers

func init() {
	Register(&Command{
		Path:    "server save",
		Summary: "replace the server list",
		Args:    "<json>",
		Description: `Writes the whole server list of the game, in the given order. <json> is an
array as printed by 'server list --json --no-ping'; an entry without "index"
is added as a new server. The list as it was before is kept next to it in
external_servers.txt_leviold. Asks for confirmation while Minecraft is running on this data.`,
		Examples: []string{`server save -i Survival "[{\"name\":\"Hive\",\"host\":\"geo.hivebedrock.network\",\"port\":19132}]"`, `server save -p Steve "[]"`},
		MinArgs:  1, MaxArgs: 1,
		Run: runServerSave,
	})
}

func runServerSave(c *Ctx) error {
	var items []serverItem
	if err := json.Unmarshal([]byte(c.Arg(0)), &items); err != nil {
		return UsageError("the server list is not valid JSON: %v", err)
	}
	list := make([]types.Server, len(items))
	for i, it := range items {
		if strings.TrimSpace(it.Host) == "" || it.Port < 1 || it.Port > 65535 {
			return UsageError("server %q needs an address and a port from 1 to 65535", it.Name)
		}
		list[i] = types.Server{Index: it.Index, Name: it.Name, IP: it.Host, Port: strconv.Itoa(it.Port)}
		if it.Added.After(time.Unix(0, 0)) {
			list[i].Timestamp = it.Added.Unix()
		}
	}
	inst, err := c.ResolveInstance("")
	if err != nil {
		return err
	}
	player, err := c.ResolvePlayer(inst)
	if err != nil {
		return err
	}
	if pids := contentRunningPIDs(inst); len(pids) > 0 {
		if err := c.Confirm(fmt.Sprintf("Minecraft is running (PID %s) with the same data. The running game may write its own server list over this one. Save the server list anyway?", joinInts(pids))); err != nil {
			return err
		}
	}
	if err := serverSaveFn(inst.Name, player.ID, list); err != nil {
		if errors.Is(err, mcservice.ErrServerField) {
			return UsageError("%v", err)
		}
		return Errorf(ExitFailure, "ERR_WRITE_FILE", "cannot save the server list of instance %s: %v", inst.Name, err)
	}
	c.Notice("Saved %d servers.", len(list))
	return c.Render(items, nil, nil)
}
