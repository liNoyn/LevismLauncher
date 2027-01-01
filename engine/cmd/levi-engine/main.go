//go:build windows

// Command levi-engine is LeviLauncher's backend without its window: the
// command line of internal/cli, run by the Qt front end (Levism Launcher) as
// a child process.
//
// It differs from `LeviLauncher.exe <command>` in two ways: progress is
// written to stderr as JSON lines, and a "cancel" line on stdin cancels the
// running command the way Ctrl-C does.
package main

import (
	"os"

	"github.com/liteldev/LeviLauncher/internal/apppath"
	"github.com/liteldev/LeviLauncher/internal/cli"
)

func main() {
	// The legacy data directory is named after the executable; keep the name
	// LeviLauncher used so its data is still found and migrated.
	apppath.LegacyExeName = apppath.LegacyDefaultExeName
	os.Exit(cli.RunEngine(os.Args[1:]))
}
