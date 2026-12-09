#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sk Md Jannatul Naeem
# Prints the release notes for one version: its CHANGELOG.md section plus download help.
# Usage: scripts/release-notes.sh 1.2.0      (set SIGNED=true when the files are code-signed)
set -euo pipefail

VERSION="$1"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

CHANGES="$(sed '/<!--/,/-->/d' "$ROOT/CHANGELOG.md" | awk -v head="## [$VERSION]" '
    index($0, head) == 1 { found = 1; next }
    found && /^## \[/    { exit }
    found                { print }
' | sed -e '/./,$!d')"

[ -n "$CHANGES" ] || CHANGES="- Improvements and fixes."

cat <<EOF
## What's new

$CHANGES

## Download

| File | What it is |
| --- | --- |
| **NetSpeedMeter-Setup.exe** | Installer (recommended). Installs for your Windows account only, no administrator rights needed. Uninstall from Settings > Apps. |
| **NetSpeedMeter-Portable.zip** | No installation: unzip, move \`NetSpeedMeter.exe\` to a permanent folder and run it. |
| **NetSpeedMeter.exe** | The app on its own. The portable version's built-in updater uses this file. |
| **SHA256SUMS.txt** | Checksums, to confirm your download is exactly the file built here. |

**Already using Net Speed Meter?** v1.3 and newer install this update by themselves within a day; to get it now, right-click › **Updates › Check for updates now**. Using v1.2: **Check for updates now** › **Update now**. Older versions: download and run the installer once; your settings are kept.

EOF

# SIGNED: sslcom = own certificate, signpath (or true) = SignPath Foundation, anything else = unsigned
case "${SIGNED:-none}" in
sslcom)
    cat <<'EOF'
These files are code-signed by **Sk Md Jannatul Naeem**: Windows shows *Publisher: Sk Md Jannatul Naeem*.
EOF
    ;;
signpath|true)
    cat <<'EOF'
These files are code-signed. Free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org).
EOF
    ;;
*)
    REPO_URL="https://github.com/${GITHUB_REPOSITORY:-jnaeemx/NetSpeedMeter}"
    cat <<EOF
> **Windows may show "Windows protected your PC".** These files are not code-signed yet, so Windows doesn't recognise them.
> Click **More info**, then **Run anyway**. If it says **Unknown Publisher**, click **Run**. Every file here is built automatically from this repository's public source code by GitHub Actions. See [why Windows warns]($REPO_URL/blob/main/docs/WINDOWS-WARNINGS.md).
EOF
    ;;
esac
