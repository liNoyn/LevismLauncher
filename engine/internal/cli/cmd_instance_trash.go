package cli

import (
	"unicode/utf16"

	"github.com/liteldev/LeviLauncher/internal/recyclebin"
	"github.com/liteldev/LeviLauncher/internal/utils"
)

// instRemoveCheckItem is one element of 'instance remove --check --json'. A
// front end moves what is trashable to the recycle bin itself, to be able to
// bring it back.
type instRemoveCheckItem struct {
	Name string `json:"name"`
	Path string `json:"path"`
	Size int64  `json:"size"`
	// Trashable is false when the folder can only be deleted for good:
	// Reason is link, uwp, no-bin, too-large or long-path.
	Trashable bool   `json:"trashable"`
	Reason    string `json:"reason,omitempty"`
	// Shortcut is the launcher's desktop shortcut of the instance, if any.
	Shortcut string `json:"shortcut,omitempty"`
}

// instHasLongPath reports whether a file is beyond MAX_PATH. Windows does not
// recycle a folder with one, but deletes all of it for good.
func instHasLongPath(dir string, files []string) bool {
	const maxPath = 260 // with the terminating zero
	for _, rel := range files {
		if len(utf16.Encode([]rune(dir)))+1+len(utf16.Encode([]rune(rel))) >= maxPath {
			return true
		}
	}
	return false
}

func instRemoveCheck(c *Ctx, targets, all []Instance) error {
	items := make([]instRemoveCheckItem, 0, len(targets))
	ids := make([]string, 0, len(targets))
	for _, inst := range targets {
		if err := instRemovable(inst, all); err != nil {
			return err
		}
		it := instRemoveCheckItem{Name: inst.Name, Path: inst.Dir}
		if lnk := instShortcutPath(inst.Name); lnk != "" && utils.FileExists(lnk) {
			it.Shortcut = lnk
		}
		switch {
		case instIsLinked(inst.Dir):
			it.Reason = "link"
		case inst.IsUWP():
			it.Reason = "uwp"
		default:
			files, size, err := cloneScan(c.Context(), inst.Dir, nil)
			if err != nil {
				if c.Context().Err() != nil {
					return c.Context().Err()
				}
				c.Verbosef("cannot measure %s: %v", inst.Dir, err)
			}
			it.Size = size
			switch capacity, ok := recyclebin.Capacity(inst.Dir); {
			case !ok:
				it.Reason = "no-bin"
			case capacity >= 0 && size > capacity:
				it.Reason = "too-large"
			case instHasLongPath(inst.Dir, files):
				it.Reason = "long-path"
			}
		}
		it.Trashable = it.Reason == ""
		items, ids = append(items, it), append(ids, inst.Name)
	}
	return c.Render(items, ids, nil)
}
