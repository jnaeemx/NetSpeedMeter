#!/usr/bin/env bash
# Prepares the website in _site/ for GitHub Pages: fills in the site address,
# repository, version and date in every page.
#
# Usage: bash scripts/build-website.sh https://jnaeemx.github.io/NetSpeedMeter
# (On GitHub Actions the address comes from actions/configure-pages.)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SITE_URL="${1:?usage: build-website.sh SITE_URL}"
SITE_URL="${SITE_URL%/}"
REPO="${GITHUB_REPOSITORY:-jnaeemx/NetSpeedMeter}"
VERSION="$(tr -d ' \r\n' < "$ROOT/VERSION")"
TODAY="$(date -u +%Y-%m-%d)"
OUT="$ROOT/_site"

for v in "$SITE_URL" "$REPO" "$VERSION"; do
    if [[ "$v" == *"#"* || "$v" == *"&"* || "$v" == *\\* ]]; then
        echo "error: unexpected character in '$v'" >&2
        exit 1
    fi
done

rm -rf "$OUT"
cp -R "$ROOT/website" "$OUT"
find "$OUT" -type f \( -name '*.html' -o -name '*.xml' -o -name '*.txt' -o -name '*.js' -o -name '*.webmanifest' \) -print0 |
    xargs -0 sed -i -e "s#__SITE_URL__#$SITE_URL#g" -e "s#__REPO__#$REPO#g" \
                    -e "s#__VERSION__#$VERSION#g" -e "s#__DATE__#$TODAY#g"

if grep -rl "__[A-Z_]*__" "$OUT" --include='*.html' --include='*.xml' --include='*.txt' --include='*.js'; then
    echo "error: placeholders left in the files above" >&2
    exit 1
fi
echo "website ready in $OUT for $SITE_URL"
