// Package curseforge resolves the CurseForge API credentials used by the
// launcher's CurseForge client.
package curseforge

import "os"

// APIKey returns the CurseForge API key of the CURSEFORGE_API_KEY environment
// variable. None is built in: the one of LeviLauncher is not for other
// launchers, and Levism Launcher has none of its own yet.
func APIKey() string {
	return os.Getenv("CURSEFORGE_API_KEY")
}
