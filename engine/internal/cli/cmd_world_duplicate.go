package cli

import (
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"

	"github.com/liteldev/LeviLauncher/internal/content"
	"github.com/liteldev/LeviLauncher/internal/mcservice"
	"github.com/liteldev/LeviLauncher/internal/types"
)

func init() {
	Register(&Command{
		Path:        "world duplicate",
		Summary:     "copy a world inside the same instance",
		Args:        "<world> <new-name>",
		Description: "Copies the world to a new folder and gives the copy the new display name. Refused while Minecraft is running on this data.",
		Examples:    []string{`world duplicate "My Survival" "My Survival copy"`, "world duplicate abc123= Test -i Survival -p Steve"},
		MinArgs:     2, MaxArgs: 2,
		Run: runWorldDuplicate,
	})
}

func runWorldDuplicate(c *Ctx) (err error) {
	name := strings.TrimSpace(c.Arg(1))
	if name == "" || strings.ContainsAny(name, "\r\n") {
		return UsageError("the new name must be one line that is not empty")
	}
	s, err := worldScopeOf(c)
	if err != nil {
		return err
	}
	w, err := worldFind(worldScan(s.dir), c.Arg(0), s.inst.Name)
	if err != nil {
		return err
	}
	if err := contentEnsureStopped(s.inst, "worlds"); err != nil {
		return err
	}
	dest := ""
	for i := 1; dest == ""; i++ {
		try := filepath.Join(s.dir, fmt.Sprintf("%s_%d", w.ID, i))
		// Mkdir: a folder that is already there is never written to.
		if err := os.Mkdir(try, 0o755); err == nil {
			dest = try
		} else if !os.IsExist(err) {
			return Errorf(ExitFailure, "ERR_CREATE_TARGET_DIR", "cannot create %s: %v", try, err)
		}
	}
	defer func() {
		if err != nil {
			_ = os.RemoveAll(dest)
		}
	}()
	p := c.Progress()
	p.Phase("Copying %s", w.Name)
	files, total, err := cloneScan(c.Context(), w.Path, nil)
	if err != nil {
		return cloneError(c.Context(), err)
	}
	var done int64
	for _, rel := range files {
		n, err := cloneFile(c.Context(), filepath.Join(w.Path, rel), filepath.Join(dest, rel))
		if err != nil {
			return cloneError(c.Context(), err)
		}
		done += n
		p.Bytes(done, total)
	}
	p.Done()
	if e := Backend(mcservice.SetWorldLevelName(dest, name)); e != nil {
		return e
	}
	if _, ok, ver := worldLevelNameField(dest); ok {
		f := types.LevelDatField{Name: "LevelName", Tag: "string", ValueString: name}
		if err := content.WriteLevelDatFields(dest, []types.LevelDatField{f}, ver); err != nil {
			return Errorf(ExitFailure, "ERR_WRITE_FILE", "cannot update level.dat: %v", err)
		}
	}
	id := filepath.Base(dest)
	return c.Render(worldListItem{ID: id, Name: name, Path: dest, Modified: worldNow()}, []string{id}, func(out io.Writer) error {
		_, err := fmt.Fprintf(out, "copied world %s to %q (%s)\n", worldLabel(w), name, id)
		return err
	})
}

// worldDetails are the settings of level.dat that a list of worlds shows.
type worldDetails struct {
	GameType   string `json:"gameType,omitempty"` // the game's number
	Hardcore   bool   `json:"hardcore,omitempty"`
	Seed       string `json:"seed,omitempty"` // a string: JSON numbers lose digits
	LastPlayed int64  `json:"lastPlayed,omitempty"`
}

func worldReadDetails(dir string) (d worldDetails) {
	fields, _, err := content.ReadLevelDatFieldsAt(dir, nil)
	if err != nil {
		return d
	}
	for _, f := range fields {
		switch f.Name {
		case "GameType":
			d.GameType = f.ValueString
		case "IsHardcore":
			d.Hardcore = f.ValueString == "1"
		case "RandomSeed":
			d.Seed = f.ValueString
		case "LastPlayed":
			_, _ = fmt.Sscan(f.ValueString, &d.LastPlayed)
		}
	}
	return d
}
