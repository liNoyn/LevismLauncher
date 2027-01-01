#!/bin/sh
# Builds a target and prints only the distinct errors.
cd "$(dirname "$0")/.." && cmd //c "scripts\\build.bat $* -- -k 0" > build/build.log 2>&1
grep -a -E ' (error|fatal error) |AutoUic|AutoMoc|could not be' build/build.log | sed -E 's/.*launcher.launcher.//' | sort -u | cut -c1-300 | head -70; tail -1 build/build.log
