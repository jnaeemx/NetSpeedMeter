# Getting Net Speed Meter found (SEO)

## Website settings you can change

`website/site.json` holds the settings you may want to change without touching the pages:

- **`donate_url`**: your donation page address (GitHub Sponsors, Buy Me a Coffee, Ko-fi, PayPal.me, a bKash payment link, ...). Paste it between the quotes, for example `"donate_url": "https://ko-fi.com/yourname"`, and commit. Every Donate button on the website (header, support section, footer) then opens it. While it's empty, the buttons say "Donate (link coming soon)" and lead to the support section.
- **`goatcounter_code`**: turns on the **visitor counter**. GoatCounter is a free (for non-commercial sites), open-source and privacy-friendly visit counter that uses no cookies. To switch it on:
  1. Sign up at <https://www.goatcounter.com> and choose a code, for example `netspeedmeter` (your stats page becomes `https://netspeedmeter.goatcounter.com`).
  2. In GoatCounter, open **Settings**, tick **Allow adding visitor counts on your website**, and save.
  3. Put the code in `site.json`: `"goatcounter_code": "netspeedmeter"`, and commit.

  The total number of visitors then shows on the home page (next to the download count), in the "at a glance" table and in every page's footer, and the privacy page says that visits are counted. While the code is empty, nothing is counted and no counter is shown.
- **`indexnow_key`**: the public key that lets the website tell Bing and other search engines about changes (see below). Leave it as it is.

**Download counter:** the number of downloads comes from GitHub's own count for every file on every release (not the checksum files), so it includes automatic updates. The Website workflow reads it each time it builds the site: after each release, after each change, and by itself every 6 hours. (GitHub pauses scheduled runs in repositories with no activity for 60 days; any commit or a manual *Actions › Website › Run workflow* starts them again.)

The website updates by itself a few minutes after you commit.

## Sitemap: submit it once

The website builds its sitemap by itself every time it updates, so you never edit it by hand:

| File | Address | For |
| --- | --- | --- |
| XML sitemap | <https://jnaeemx.github.io/NetSpeedMeter/sitemap.xml> | Search engines. Lists every page with the date it last changed (from git) and its pictures. Plain XML, meant for search engines; people use the site map page. |
| Site map page | <https://jnaeemx.github.io/NetSpeedMeter/sitemap/> | People. Every page, download and project link in one list; linked from every page's footer. |
| robots.txt | <https://jnaeemx.github.io/NetSpeedMeter/robots.txt> | Points crawlers to the sitemap. |

Submit it once in each search engine; they re-read it on their own after that:

1. **Google Search Console** (<https://search.google.com/search-console>) › your property › **Sitemaps** › under *Add a new sitemap* type `sitemap.xml` › **Submit**. The status should turn to *Success* within a day or two. (Google no longer accepts "ping" links for sitemaps, so this is the way.)
2. **Bing Webmaster Tools** (<https://www.bing.com/webmasters>) › your site › **Sitemaps** › **Submit sitemap** › paste the full address above › **Submit**. Bing (and through it Copilot and ChatGPT search, DuckDuckGo and Yahoo) is also told about every change automatically by IndexNow after each website update.

New pages and blog posts are added to the sitemap automatically.

## Blog: adding a post

Posts live in `website/blog/<address>/index.html` (for example `website/blog/mbps-vs-mb-per-second/`). To add one:

1. Copy an existing post's folder and rename it to the new address (short, lowercase, words joined by `-`).
2. Change the title, description, `og:` and `twitter:` lines, the `canonical` address, `article:published_time` (the publishing date) and the text. Each part of the post goes in its own box, `<section class="post-box">` starting with an `<h2 id="...">`, and gets a matching line in the "On this page" list; numbered steps use `<ol class="steps">`, tips use `<aside class="tip">`. Keep `__PAGE_UPDATED__` and `__PAGE_UPDATED_NOTE__` as they are: the build fills in when the post last changed.
3. Add a line for its cover picture to `POSTS` in `assets/make_blog_images.py`, run `python3 assets/make_blog_images.py`, and point the post's `og:image` and `twitter:image` to `blog/covers/<name>.jpg`.
4. Commit. The blog page, the "From the blog" section on the home page, the "Keep reading" box at the end of other posts, `sitemap.xml`, the site map page and `llms.txt` list the new post by themselves.

Good topics answer a question people type into search engines or AI chats, with steps they can follow in Windows' own settings. Check every setting path on a current Windows 11 PC before publishing.

## Already done in this repository

- **Website** (`website/`, built by `scripts/build_website.py` and published by the *Website* workflow to GitHub Pages) with a home page, download page (starts the download by itself on Windows PCs), a blog with five guides, a privacy page and a site map page. It has:
  - a keyword-focused title, description and headings ("internet speed meter for Windows 11", "show internet speed on taskbar", "net speed monitor")
  - a canonical address, `robots.txt` and `sitemap.xml`, filled in automatically with the real site address
  - structured data (schema.org `SoftwareApplication`, `Person`, `WebSite`, `FAQPage`), so search engines understand it is free Windows software by Sk Md Jannatul Naeem
  - Open Graph / Twitter tags and a 1200×630 preview image (`og-image.png`), for good-looking links on Facebook, WhatsApp, X, LinkedIn and Discord
  - favicon and app icons, a fast page with no external fonts or trackers, mobile-friendly layout, dark mode
  - a visible FAQ that answers common searches (15 questions, worded the way people ask search engines and AI assistants), breadcrumbs, and article markup for the guide
  - structured data that is always in step with the page: the FAQ markup is generated from the visible questions at build time; also `HowTo` (install steps), `SoftwareSourceCode`, `WebPage` with dates, and the release date and installer size
  - an "at a glance" facts table (price, Windows versions, size, version, privacy, license, developer): short, quotable facts that search engines and AI assistants (ChatGPT, Claude, Perplexity, Copilot, Gemini) can lift into answers
  - **`llms.txt`**: a plain-text summary of the app for AI assistants, with links to every page, blog post and download
  - a **blog** with practical Windows guides (Mbps vs MB/s with a calculator, slow internet checklist, finding apps that use data, saving mobile data on a hotspot) and the taskbar guide; each post has article markup, its own share picture and links to related posts
  - **`robots.txt`** that welcomes all crawlers, including AI search crawlers, and points to the sitemap
  - **IndexNow**: after each website update the Website workflow tells Bing, Yandex and other IndexNow search engines which pages changed. Bing's index also feeds Copilot and ChatGPT search, so updates reach them sooner
  - fast and accessible: no web fonts, trackers or frameworks; Lighthouse scores 100 for performance, accessibility, best practices and SEO on phone and desktop
  - permanent download links (`releases/latest/download/NetSpeedMeter-Setup.exe`) that always give the newest version
- **GitHub repository**: description, topics and website link (set in the repository's *About* box), and a keyword-rich README with badges and a preview image.

## One-time steps for you (10 minutes)

1. **Turn on GitHub Pages**: repository › **Settings › Pages › Build and deployment › Source: GitHub Actions** (not "Deploy from a branch", which would show the README instead of the website). Then **Actions › Website › Run workflow**. The site appears at <https://jnaeemx.github.io/NetSpeedMeter/>.
2. **Google Search Console** (<https://search.google.com/search-console>):
   - Add property › *URL prefix* › enter the site address.
   - Choose *HTML tag* verification, copy the `<meta name="google-site-verification" ...>` tag, and paste it in `website/index.html` on the line under the "Google Search Console" comment. Commit; the site updates by itself. Click *Verify*.
   - *Sitemaps* › submit `sitemap.xml`.
   - *URL inspection* › enter the home page › *Request indexing*.
3. **Bing Webmaster Tools** (<https://www.bing.com/webmasters>): sign in and *Import from Google Search Console*. Bing also powers search in Windows, DuckDuckGo, Copilot and ChatGPT search, so this matters for AI answers too.
4. **Social preview on GitHub**: repository › **Settings › General › Social preview › Edit › Upload an image** › choose `website/og-image.png`.

## What brings the most visitors over time

- **Real links from other sites.** Post the project (with the website link) where Windows users ask about this:
  - Reddit r/Windows11, r/windows, r/software, r/opensource
  - Product Hunt, AlternativeTo (list it as an alternative to similar speed meters), Softpedia, MajorGeeks, Uptodown
  - Your own site (jnaeem.com) and social profiles; Bangladeshi tech groups and forums
- **Stars on GitHub** help the repository show up in GitHub search and topics. Ask happy users to star it.
- **Regular releases** with clear CHANGELOG notes keep the project "fresh" for search engines and for GitHub.
- **winget and Microsoft Store** (after code signing): being listed there brings direct installs and trusted links.
- **A short YouTube or blog how-to**, e.g. "How to show internet speed on the Windows 11 taskbar", linking to the website.

Search engines usually take a few days to a few weeks to index a new site. Search Console shows progress.

## Note about the github.io address

Search engines and AI crawlers read `robots.txt` (and look for `llms.txt`) only at the very top of a domain. On `jnaeemx.github.io/NetSpeedMeter/` the files sit one folder down, so crawlers find the pages through the sitemap you submit in Search Console and Bing Webmaster Tools instead. Everything starts working fully on its own once the site moves to its own domain (next section).

## When you buy a domain later

Everything on the site is built from the site address, so switching is quick:

1. At your domain registrar, add DNS records for GitHub Pages:
   - for a subdomain such as `netspeed.example.com`: a **CNAME** record pointing to `jnaeemx.github.io`
   - for the bare domain `example.com`: **A** records to `185.199.108.153`, `185.199.109.153`, `185.199.110.153`, `185.199.111.153` (check GitHub's current list in its Pages documentation)
2. Repository › **Settings › Pages › Custom domain**: enter the domain, **Save**, and tick **Enforce HTTPS** once it's offered.
3. **Actions › Website › Run workflow.** The canonical links, sitemap, robots.txt, share-image links and structured data all switch to the new address by themselves.
4. Update the address in two places by hand: the repository's **About › Website** field, and the "🌐 Website" link near the top of `README.md`.
5. In Google Search Console, add the new domain as a property and submit its `sitemap.xml`. GitHub redirects the old `github.io` address to the new domain, so existing links keep working.

To let others link to an easy download address on your domain, share `https://your-domain/download/`.
