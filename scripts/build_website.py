#!/usr/bin/env python3
"""Build the website from website/ into _site/ for GitHub Pages.

- inserts the shared header and footer (website/_partials/)
- fills in placeholders: __SITE_URL__, __ROOT__ (relative path to the site root),
  __REPO__, __VERSION__, __VERSION_FULL__, __DATE__, __RELEASE_DATE__ (ISO),
  __RELEASE_DATE_TEXT__ (e.g. December 9, 2026), __SETUP_URL__, __PORTABLE_URL__,
  __SETUP_SIZE__ (e.g. 398 KB), __DONATE_URL__, __DONATE_LABEL__, __DONATE_STATE__,
  __PAGE_UPDATED__ / __PAGE_UPDATED_TEXT__ (when this page last changed, from git)
- lists that need every page, filled in last: __PAGE_LIST__ (site map page),
  __BLOG_LIST__ (blog page), __BLOG_LATEST__ (home page), __BLOG_LLMS__ (llms.txt),
  __RELATED_POSTS__ (three other posts, at the end of a post).
  A page is a blog post when it has <meta property="article:published_time">.
- reads website/site.json (donation link, IndexNow key)
- turns the newest CHANGELOG.md section into HTML for "What's new"
- writes sitemap.xml with every page (with the date each page last changed,
  from git, and its pictures), and fills the list of pages on the visible
  site map page (people use that page; sitemap.xml is plain XML for search engines)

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
import subprocess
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


def git_date(*paths):
    """Newest commit date (YYYY-MM-DD) that touched any of the paths, or None."""
    dates = []
    for path in paths:
        try:
            out = subprocess.run(["git", "log", "-1", "--format=%cs", "--", path], cwd=ROOT,
                                 capture_output=True, text=True, timeout=30).stdout.strip()
        except (OSError, subprocess.SubprocessError):
            out = ""
        if re.fullmatch(r"\d{4}-\d{2}-\d{2}", out):
            dates.append(out)
    return max(dates) if dates else None


def date_text(iso):
    y, mo, d = (int(x) for x in iso.split("-"))
    return "%s %d, %d" % (MONTHS[mo - 1], d, y)


def page_list_html(pages, root):
    """<ul> of every page, for the visible site map page."""
    items = []
    for pg in sorted(pages, key=lambda p: (len(p["url"]), p["url"])):
        items.append('<li><a href="%s">%s</a><p>%s</p></li>'
                     % (html.escape(root + pg["path"]), html.escape(pg["name"]), html.escape(pg["description"])))
    return '<ul class="sitemap-pages">\n' + "\n".join(items) + "\n</ul>"


def blog_cards_html(posts, root, limit=None, heading="h2"):
    """Cards for blog posts, newest first."""
    cards = []
    for post in posts[:limit]:
        img = ""
        if post["cover"]:
            img = ('<img src="%s" width="600" height="315" alt="" loading="lazy" decoding="async">'
                   % html.escape(root + post["cover"]))
        cards.append(
            '<article class="post-card">\n  <a href="%s">%s\n    <%s>%s</%s>\n  </a>\n'
            '  <p>%s</p>\n  <p class="post-meta"><time datetime="%s">%s</time></p>\n</article>'
            % (html.escape(root + post["path"]), img, heading, html.escape(post["title"]), heading,
               html.escape(post["description"]), post["published"], date_text(post["published"])))
    return '<div class="post-grid">\n' + "\n".join(cards) + "\n</div>"


def blog_llms(posts, site):
    return "\n".join("- [%s](%s/%s): %s" % (p["title"], site, p["path"], p["description"]) for p in posts)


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


def app_size():
    """Size of NetSpeedMeter.exe as text, e.g. '233 KB'."""
    n = os.environ.get("NSM_APP_BYTES", "").strip()
    if not n.isdigit():
        for p in (os.path.join(ROOT, "dist", "NetSpeedMeter.exe"), os.path.join(ROOT, "build", "NetSpeedMeter.exe")):
            if os.path.exists(p):
                n = str(os.path.getsize(p))
                break
    return "%d KB" % round(int(n) / 1024) if n.isdigit() and int(n) > 0 else "under 250 KB"


def site_settings():
    path = os.path.join(SRC, "site.json")
    cfg = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    donate = str(cfg.get("donate_url", "")).strip()
    if donate and not re.match(r"^https://[^\s\"'<>]+$", donate):
        sys.exit("error: donate_url in website/site.json must start with https:// (found %r)" % donate)
    gc = str(cfg.get("goatcounter_code", "")).strip().lower()
    if gc and not re.fullmatch(r"[a-z0-9][a-z0-9-]{1,49}", gc):
        sys.exit("error: goatcounter_code in website/site.json should look like netspeedmeter (found %r)" % gc)
    key = str(cfg.get("indexnow_key", "")).strip()
    if key and not re.fullmatch(r"[0-9a-f]{32}", key):
        sys.exit("error: indexnow_key in website/site.json must be 32 hex characters")
    return {"donate": donate, "indexnow": key, "goatcounter": gc}


def download_count():
    """Total downloads of the app files on all releases, from the Website workflow."""
    n = os.environ.get("NSM_DOWNLOADS", "").strip()
    return int(n) if n.isdigit() else 0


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
    released_text = date_text(released)
    download = "https://github.com/%s/releases/latest/download/" % repo
    cfg = site_settings()
    downloads = download_count()
    gc = cfg["goatcounter"]
    analytics_tag = ('<script data-goatcounter="https://%s.goatcounter.com/count" async src="https://gc.zgo.at/count.js"></script>' % gc
                     if gc else "")

    partials = {}
    pdir = os.path.join(SRC, "_partials")
    for name in os.listdir(pdir):
        partials[os.path.splitext(name)[0]] = open(os.path.join(pdir, name), encoding="utf-8").read().strip()
    partials["changelog"] = changelog_html(version)

    shutil.rmtree(OUT, ignore_errors=True)
    shutil.copytree(SRC, OUT, ignore=shutil.ignore_patterns("_partials", "site.json"))

    pages, posts, deferred = [], [], []
    shared = [os.path.join("website", "_partials"), os.path.join("website", "site.json")]
    for dirpath, _, files in os.walk(OUT):
        for f in files:
            path = os.path.join(dirpath, f)
            if not f.endswith(TEXT_EXT):
                continue
            rel_dir = os.path.relpath(dirpath, OUT)
            depth = 0 if rel_dir == "." else rel_dir.count(os.sep) + 1
            s = open(path, encoding="utf-8").read()
            src = os.path.join("website", os.path.relpath(path, OUT))
            published = re.search(r'<meta property="article:published_time" content="(\d{4}-\d{2}-\d{2})">', s)
            dates = [d for d in (git_date(src), published.group(1) if published else None) if d]
            updated = max(dates) if dates else today
            own_image = 'property="og:image"' in s       # a page with its own share picture
            s = re.sub(r"<!--#include (\w+)-->", lambda m: partials[m.group(1)], s)
            s = re.sub(r"<!--og-default-->\n?(.*?)<!--/og-default-->\n?",
                       "" if own_image else r"\1", s, flags=re.S)
            root = "./" if depth == 0 else "../" * depth
            if f == "404.html":      # GitHub Pages shows it at any address, so its links must be absolute
                root = site + "/"
            values = {
                # blog posts: " Updated <date>." when changed after publishing, else nothing
                "__PAGE_UPDATED_NOTE__": (' Updated <time datetime="%s">%s</time>.' % (updated, date_text(updated))
                                          if published and updated > published.group(1) else ""),
                "__PAGE_UPDATED_TEXT__": date_text(updated),
                "__PAGE_UPDATED__": updated,
                # the Donate buttons point to the support section until a link is set
                "__DONATE_URL__": cfg["donate"] or root + "#support",
                "__DONATE_LABEL__": "Donate" if cfg["donate"] else "Donate (link coming soon)",
                "__DONATE_STATE__": "ready" if cfg["donate"] else "soon",
                # download and visitor counters (each is hidden while it has nothing to show)
                "__DOWNLOADS__": "{:,}".format(downloads),
                "__DOWNLOADS_STATE__": "ready" if downloads > 0 else "none",
                "__GOATCOUNTER__": gc,
                "__ANALYTICS_TAG__": analytics_tag,
                "__ANALYTICS_NOTE__": (
                    "This website counts visits with GoatCounter, an open-source, privacy-friendly service: it uses "
                    "no cookies, doesn't follow you to other sites and keeps no personal data. Only the total number "
                    "of visitors is shown on the site." if gc else
                    "This website doesn't count or track visitors."),
                "__ROOT__": root,
                "__SITE_URL__": site,
                "__REPO__": repo,
                "__VERSION_FULL__": version,
                "__VERSION__": display,
                "__DATE__": today,
                "__RELEASE_DATE_TEXT__": released_text,
                "__RELEASE_DATE__": released,
                "__SETUP_SIZE__": setup_size(),
                "__APP_SIZE__": app_size(),
                "__SETUP_URL__": download + "NetSpeedMeter-Setup.exe",
                "__PORTABLE_URL__": download + "NetSpeedMeter-Portable.zip",
            }
            for k, v in values.items():
                s = s.replace(k, v)
            if "__FAQ_ITEMS__" in s:
                s = s.replace("__FAQ_ITEMS__", faq_items(s))
            if f == "index.html" and "noindex" not in s:
                url_path = "" if rel_dir == "." else rel_dir.replace(os.sep, "/") + "/"
                title = re.search(r"<title>(.*?)</title>", s, re.S)
                desc = re.search(r'<meta name="description" content="([^"]*)"', s)
                imgs = []
                main = re.search(r"<main[^>]*>(.*?)</main>", s, re.S)   # pictures in the content, not the header
                for src_img in re.findall(r'<img[^>]+src="([^"]+)"', main.group(1) if main else ""):
                    rel_img = os.path.normpath(os.path.join(url_path, src_img)).replace(os.sep, "/")
                    if not rel_img.startswith("..") and site + "/" + rel_img not in imgs:
                        imgs.append(site + "/" + rel_img)
                pages.append({
                    "url": site + "/" + url_path,
                    "path": url_path,
                    "name": re.sub(r"\s+–\s+Net Speed Meter$", "", plain(title.group(1))) if title else url_path,
                    "description": html.unescape(desc.group(1)) if desc else "",
                    # a page changes when its file, the shared header/footer or the release changes
                    "lastmod": max(d for d in (git_date(src, *shared), released, updated) if d),
                    "images": imgs,
                })
                if published:
                    og_title = re.search(r'<meta property="og:title" content="([^"]*)"', s)
                    og_image = re.search(r'<meta property="og:image" content="' + re.escape(site) + r'/(blog/[^"]+)"', s)
                    posts.append({
                        "path": url_path,
                        "title": html.unescape(og_title.group(1)) if og_title else pages[-1]["name"],
                        "description": pages[-1]["description"],
                        "published": published.group(1),
                        "cover": og_image.group(1) if og_image else "",
                    })
            if re.search(r"__(PAGE_LIST|BLOG_LIST|BLOG_LATEST|BLOG_LLMS|RELATED_POSTS)__", s):   # filled in last
                here = "" if rel_dir == "." else rel_dir.replace(os.sep, "/") + "/"
                deferred.append((path, s, root, here))
                continue
            left = re.findall(r"__[A-Z_]{3,}__|<!--#include", s)
            if left:
                sys.exit("error: %s still has %s" % (os.path.relpath(path, OUT), sorted(set(left))))
            open(path, "w", encoding="utf-8").write(s)

    posts.sort(key=lambda p: (p["published"], p["path"]), reverse=True)
    for path, s, root, here in deferred:
        s = s.replace("__PAGE_LIST__", page_list_html(pages, root))
        s = s.replace("__BLOG_LIST__", blog_cards_html(posts, root))
        s = s.replace("__BLOG_LATEST__", blog_cards_html(posts, root, 3, "h3"))
        s = s.replace("__BLOG_LLMS__", blog_llms(posts, site))
        s = s.replace("__RELATED_POSTS__", blog_cards_html([p for p in posts if p["path"] != here], root, 3, "h3"))
        left = re.findall(r"__[A-Z_]{3,}__|<!--#include", s)
        if left:
            sys.exit("error: %s still has %s" % (os.path.relpath(path, OUT), sorted(set(left))))
        open(path, "w", encoding="utf-8").write(s)

    if cfg["indexnow"]:   # IndexNow ownership file: <key>.txt containing the key
        with open(os.path.join(OUT, cfg["indexnow"] + ".txt"), "w", encoding="utf-8") as fh:
            fh.write(cfg["indexnow"])

    # sitemap.xml for Google Search Console, Bing Webmaster Tools and IndexNow
    priority = {"": "1.0", "download/": "0.9", "show-internet-speed-on-taskbar-windows-11/": "0.8",
                "privacy/": "0.3", "sitemap/": "0.3"}
    items = []
    for pg in sorted(pages, key=lambda p: (len(p["url"]), p["url"])):
        path = pg["url"][len(site) + 1:]
        entry = ["  <url>", "    <loc>%s</loc>" % html.escape(pg["url"]),
                 "    <lastmod>%s</lastmod>" % pg["lastmod"],
                 "    <priority>%s</priority>" % priority.get(path, "0.6")]
        for img in pg["images"]:
            entry.append("    <image:image><image:loc>%s</image:loc></image:image>" % html.escape(img))
        entry.append("  </url>")
        items.append("\n".join(entry))
    with open(os.path.join(OUT, "sitemap.xml"), "w", encoding="utf-8") as fh:
        fh.write('<?xml version="1.0" encoding="UTF-8"?>\n'
                 '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9"\n'
                 '        xmlns:image="http://www.google.com/schemas/sitemap-image/1.1">\n'
                 + "\n".join(items) + "\n</urlset>\n")
    print("website ready in _site/ for %s (%d pages in sitemap.xml)" % (site, len(pages)))


if __name__ == "__main__":
    main()
