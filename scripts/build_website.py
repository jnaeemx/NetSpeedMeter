#!/usr/bin/env python3
"""Build the website from website/ into _site/ for GitHub Pages.

- inserts the shared header and footer (website/_partials/)
- fills in placeholders: __SITE_URL__, __ROOT__ (relative path to the site root),
  __REPO__, __VERSION__, __VERSION_FULL__, __DATE__, __RELEASE_DATE__ (ISO),
  __RELEASE_DATE_TEXT__ (e.g. December 9, 2026), __SETUP_URL__, __PORTABLE_URL__,
  __SETUP_SIZE__ (e.g. 398 KB), __DONATE_URL__, __DONATE_LABEL__, __DONATE_STATE__
- reads website/site.json (donation link, IndexNow key)
- turns the newest CHANGELOG.md section into HTML for "What's new"
- writes sitemap.xml with every page

The installer size comes from the NSM_SETUP_BYTES environment variable (the
Website workflow reads it from the latest GitHub release), else from dist/.

Usage: python3 scripts/build_website.py https://jnaeemx.github.io/NetSpeedMeter
The address comes from actions/configure-pages on GitHub, so a custom domain
added later is picked up automatically.
"""
import html
import json
import os
import re
import shutil
import sys
from datetime import datetime, timezone

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "website")
OUT = os.path.join(ROOT, "_site")
TEXT_EXT = (".html", ".xml", ".txt", ".js", ".webmanifest", ".css")
MONTHS = ["January", "February", "March", "April", "May", "June", "July",
          "August", "September", "October", "November", "December"]


def release_date(version, fallback):
    """Date of this version's CHANGELOG heading, e.g. '## [1.3.1] - 2026-12-09'."""
    text = open(os.path.join(ROOT, "CHANGELOG.md"), encoding="utf-8").read()
    m = re.search(r"^## \[" + re.escape(version) + r"\] - (\d{4}-\d{2}-\d{2})", text, re.M)
    return m.group(1) if m else fallback


def setup_size():
    """Installer size as text, e.g. '398 KB'."""
    n = os.environ.get("NSM_SETUP_BYTES", "").strip()
    if not n.isdigit():
        p = os.path.join(ROOT, "dist", "NetSpeedMeter-Setup.exe")
        n = str(os.path.getsize(p)) if os.path.exists(p) else ""
    return "%d KB" % round(int(n) / 1024) if n.isdigit() and int(n) > 0 else "about 400 KB"


def plain(fragment):
    """HTML fragment -> plain text for structured data."""
    text = re.sub(r"<[^>]+>", "", fragment)
    return re.sub(r"\s+", " ", html.unescape(text)).strip()


def faq_items(page):
    """schema.org Question list built from the page's visible <details> FAQ,
    so the structured data always matches what visitors see."""
    items = []
    for q, a in re.findall(r"<details[^>]*>\s*<summary>(.*?)</summary>(.*?)</details>", page, re.S):
        items.append({"@type": "Question", "name": plain(q),
                      "acceptedAnswer": {"@type": "Answer", "text": plain(a)}})
    if not items:
        sys.exit("error: a page asks for __FAQ_ITEMS__ but has no <details> questions")
    return json.dumps(items, ensure_ascii=False, indent=2).replace("\n", "\n        ")


def site_settings():
    path = os.path.join(SRC, "site.json")
    cfg = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    donate = str(cfg.get("donate_url", "")).strip()
    if donate and not re.match(r"^https://[^\s\"'<>]+$", donate):
        sys.exit("error: donate_url in website/site.json must start with https:// (found %r)" % donate)
    key = str(cfg.get("indexnow_key", "")).strip()
    if key and not re.fullmatch(r"[0-9a-f]{32}", key):
        sys.exit("error: indexnow_key in website/site.json must be 32 hex characters")
    return {"donate": donate, "indexnow": key}


def changelog_html(version):
    """Newest CHANGELOG section as simple HTML (headings, lists, bold, code)."""
    text = open(os.path.join(ROOT, "CHANGELOG.md"), encoding="utf-8").read()
    text = re.sub(r"<!--.*?-->", "", text, flags=re.S)
    m = re.search(r"^## \[" + re.escape(version) + r"\][^\n]*\n(.*?)(?=^## \[|\Z)", text, re.S | re.M)
    if not m:
        return "<p>See the release notes on GitHub.</p>"

    def inline(s):
        s = html.escape(s)
        s = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", s)
        s = re.sub(r"(?<![*\w])\*(?!\s)(.+?)(?<!\s)\*(?![*\w])", r"<i>\1</i>", s)
        return re.sub(r"`(.+?)`", r"<code>\1</code>", s)

    out, in_list = [], False
    for line in m.group(1).splitlines():
        line = line.rstrip()
        if line.startswith("### "):
            if in_list:
                out.append("</ul>")
                in_list = False
            out.append("<h3>" + inline(line[4:]) + "</h3>")
        elif line.startswith("- "):
            if not in_list:
                out.append("<ul>")
                in_list = True
            out.append("<li>" + inline(line[2:]) + "</li>")
        elif line.startswith("  ") and in_list and out:
            out[-1] = out[-1][:-5] + " " + inline(line.strip()) + "</li>"
    if in_list:
        out.append("</ul>")
    return "\n".join(out)


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: build_website.py SITE_URL")
    site = sys.argv[1].rstrip("/")
    if not re.match(r"^https?://[A-Za-z0-9.-]+(:\d+)?(/[A-Za-z0-9._~/-]*)?$", site):
        sys.exit("error: unexpected site address: " + site)
    repo = os.environ.get("GITHUB_REPOSITORY") or "jnaeemx/NetSpeedMeter"
    if not re.match(r"^[A-Za-z0-9._-]+/[A-Za-z0-9._-]+$", repo):
        sys.exit("error: unexpected repository: " + repo)
    version = open(os.path.join(ROOT, "VERSION"), encoding="utf-8").read().strip()
    major, minor, patch = (version.split(".") + ["0", "0"])[:3]
    display = "%s.%s" % (major, minor) if patch == "0" else version   # v1.2, v1.2.1
    today = datetime.now(timezone.utc).strftime("%Y-%m-%d")
    released = release_date(version, today)
    y, mo, d = (int(x) for x in released.split("-"))
    released_text = "%s %d, %d" % (MONTHS[mo - 1], d, y)
    download = "https://github.com/%s/releases/latest/download/" % repo
    cfg = site_settings()

    partials = {}
    pdir = os.path.join(SRC, "_partials")
    for name in os.listdir(pdir):
        partials[os.path.splitext(name)[0]] = open(os.path.join(pdir, name), encoding="utf-8").read().strip()
    partials["changelog"] = changelog_html(version)

    shutil.rmtree(OUT, ignore_errors=True)
    shutil.copytree(SRC, OUT, ignore=shutil.ignore_patterns("_partials", "site.json"))

    pages = []
    for dirpath, _, files in os.walk(OUT):
        for f in files:
            path = os.path.join(dirpath, f)
            if not f.endswith(TEXT_EXT):
                continue
            rel_dir = os.path.relpath(dirpath, OUT)
            depth = 0 if rel_dir == "." else rel_dir.count(os.sep) + 1
            s = open(path, encoding="utf-8").read()
            s = re.sub(r"<!--#include (\w+)-->", lambda m: partials[m.group(1)], s)
            root = "./" if depth == 0 else "../" * depth
            values = {
                # the Donate buttons point to the support section until a link is set
                "__DONATE_URL__": cfg["donate"] or root + "#support",
                "__DONATE_LABEL__": "Donate" if cfg["donate"] else "Donate (link coming soon)",
                "__DONATE_STATE__": "ready" if cfg["donate"] else "soon",
                "__ROOT__": root,
                "__SITE_URL__": site,
                "__REPO__": repo,
                "__VERSION_FULL__": version,
                "__VERSION__": display,
                "__DATE__": today,
                "__RELEASE_DATE_TEXT__": released_text,
                "__RELEASE_DATE__": released,
                "__SETUP_SIZE__": setup_size(),
                "__SETUP_URL__": download + "NetSpeedMeter-Setup.exe",
                "__PORTABLE_URL__": download + "NetSpeedMeter-Portable.zip",
            }
            for k, v in values.items():
                s = s.replace(k, v)
            if "__FAQ_ITEMS__" in s:
                s = s.replace("__FAQ_ITEMS__", faq_items(s))
            left = re.findall(r"__[A-Z_]{3,}__|<!--#include", s)
            if left:
                sys.exit("error: %s still has %s" % (os.path.relpath(path, OUT), sorted(set(left))))
            open(path, "w", encoding="utf-8").write(s)
            if f == "index.html" and "noindex" not in s:
                url = site + "/" + ("" if rel_dir == "." else rel_dir.replace(os.sep, "/") + "/")
                pages.append(url)

    if cfg["indexnow"]:   # IndexNow ownership file: <key>.txt containing the key
        with open(os.path.join(OUT, cfg["indexnow"] + ".txt"), "w", encoding="utf-8") as fh:
            fh.write(cfg["indexnow"])

    priority = {site + "/": "1.0", site + "/download/": "0.9"}
    items = "".join(
        "  <url><loc>%s</loc><lastmod>%s</lastmod><priority>%s</priority></url>\n"
        % (u, today, priority.get(u, "0.6" if "privacy" not in u else "0.3"))
        for u in sorted(pages, key=lambda u: (len(u), u))
    )
    with open(os.path.join(OUT, "sitemap.xml"), "w", encoding="utf-8") as fh:
        fh.write('<?xml version="1.0" encoding="UTF-8"?>\n'
                 '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n' + items + "</urlset>\n")
    print("website ready in _site/ for %s (%d pages)" % (site, len(pages)))


if __name__ == "__main__":
    main()
