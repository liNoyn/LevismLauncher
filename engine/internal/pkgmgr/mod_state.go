package pkgmgr

import (
	"context"
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"strings"

	"github.com/LiteLDev/lip/sdk/go/packagefile"
)

// WithInstanceLock runs fn while no package operation runs on dir.
func WithInstanceLock(ctx context.Context, workDir string, fn func(dir string) error) error {
	dir, err := resolveWorkDir(workDir)
	if err != nil {
		return err
	}
	unlock, err := lockDir(ctx, dir)
	if err != nil {
		return err
	}
	defer unlock()
	return fn(dir)
}

// isGameContent tells the packages of worlds and packs from those of mods and
// what they need.
func isGameContent(id string) bool {
	id = strings.ToLower(id)
	for _, prefix := range []string{"levimc.internal/mcpack/", "levimc.internal/mcaddon/", "levimc.internal/mcworld/", "curseforge.com/"} {
		if strings.HasPrefix(id, prefix) {
			return true
		}
	}
	return false
}

// MergeModState is the state file of the instance in dir with the mods of an
// earlier state file, and the worlds and packs of the current one. earlier is
// empty when the instance had no packages.
func MergeModState(dir string, earlier []byte) ([]byte, error) {
	type document map[string]json.RawMessage
	parse := func(data []byte) (doc document, mods, content []json.RawMessage, err error) {
		if len(data) == 0 {
			return nil, nil, nil, nil
		}
		if err := json.Unmarshal(data, &doc); err != nil {
			return nil, nil, nil, err
		}
		var packages []json.RawMessage
		if raw := doc["packages"]; raw != nil {
			if err := json.Unmarshal(raw, &packages); err != nil {
				return nil, nil, nil, err
			}
		}
		for _, p := range packages {
			var head struct {
				Manifest struct {
					ID string `json:"id"`
				} `json:"manifest"`
			}
			if err := json.Unmarshal(p, &head); err != nil {
				return nil, nil, nil, err
			}
			if isGameContent(head.Manifest.ID) {
				content = append(content, p)
			} else {
				mods = append(mods, p)
			}
		}
		return doc, mods, content, nil
	}
	path := filepath.Join(dir, filepath.FromSlash(packagefile.StateFileName))
	current, err := os.ReadFile(path)
	if err != nil && !os.IsNotExist(err) {
		return nil, err
	}
	doc, _, content, err := parse(current)
	if err != nil {
		return nil, err
	}
	old, mods, _, err := parse(earlier)
	if err != nil {
		return nil, err
	}
	if doc == nil {
		doc = old
	}
	if doc == nil {
		return nil, nil
	}
	packages, err := json.Marshal(append(append([]json.RawMessage{}, mods...), content...))
	if err != nil {
		return nil, err
	}
	doc["packages"] = packages
	out, err := json.MarshalIndent(doc, "", "  ")
	if err != nil {
		return nil, err
	}
	if !validWorkspace(out, path) {
		return nil, fmt.Errorf("the package state of the copy cannot be used")
	}
	return append(out, '\n'), nil
}

// WriteModState writes what MergeModState returned.
func WriteModState(dir string, data []byte) error {
	if len(data) == 0 {
		return nil
	}
	path := filepath.Join(dir, filepath.FromSlash(packagefile.StateFileName))
	if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
		return err
	}
	if err := writeStateFile(path, data); err != nil {
		return err
	}
	return RepairLocalRefs(dir)
}
