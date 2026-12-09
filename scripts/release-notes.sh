#!/usr/bin/env bash
# Prints the release notes for one version: its CHANGELOG.md section plus download help.
# Usage: scripts/release-notes.sh 1.2.0      (set SIGNED=true when the files are code-signed)
set -euo pipefail

VERSION="$1"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

CHANGES="$(awk -v head="## [$VERSION]" '
    index($0, head) == 1 { found = 1; next }
    found && /^## \[/    { exit }
    found                { print }
' "$ROOT/CHANGELOG.md" | sed -e '/./,$!d')"

[ -n "$CHANGES" ] || CHANGES="- Improvements and fixes."

cat <<EOF
## What's new

$CHANGES

## Download

| File | What it is |
| --- | --- |
| **NetSpeedMeter-Setup-$VERSION.exe** | Installer (recommended). Installs for your Windows account only, no administrator rights needed. Uninstall from Settings > Apps. |
| **NetSpeedMeter-$VERSION-portable.zip** | No installation: unzip, move \`NetSpeedMeter.exe\` to a permanent folder and run it. |
| **SHA256SUMS.txt** | Checksums, to confirm your download is exactly the file built here. |

Already using Net Speed Meter? Just run the new installer. It closes the old version, keeps your settings, and starts the new one.

EOF

if [ "${SIGNED:-false}" = "true" ]; then
    cat <<'EOF'
These files are code-signed. Free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org).
EOF
else
    REPO_URL="https://github.com/${GITHUB_REPOSITORY:-jnaeemx/NetSpeedMeter}"
    cat <<EOF
> **Windows may show "Windows protected your PC".** These files are not code-signed yet, so Windows doesn't recognise them.
> Click **More info**, then **Run anyway**. Every file here is built automatically from this repository's public source code by GitHub Actions. See [why Windows warns]($REPO_URL/blob/main/docs/WINDOWS-WARNINGS.md).
EOF
fi
