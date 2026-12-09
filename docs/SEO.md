# Getting Net Speed Meter found (SEO)

## Already done in this repository

- **Website** (`website/`, published by the *Website* workflow to GitHub Pages) with:
  - a keyword-focused title, description and headings ("internet speed meter for Windows 11", "show internet speed on taskbar", "net speed monitor")
  - a canonical address, `robots.txt` and `sitemap.xml`, filled in automatically with the real site address
  - structured data (schema.org `SoftwareApplication`, `Person`, `WebSite`, `FAQPage`), so search engines understand it is free Windows software by Sk Md Jannatul Naeem
  - Open Graph / Twitter tags and a 1200×630 preview image (`og-image.png`), for good-looking links on Facebook, WhatsApp, X, LinkedIn and Discord
  - favicon and app icons, a fast page with no external fonts or trackers, mobile-friendly layout, dark mode
  - a visible FAQ that answers common searches
- **GitHub repository**: description, topics and website link (set in the repository's *About* box), and a keyword-rich README with badges and a preview image.

## One-time steps for you (10 minutes)

1. **Turn on GitHub Pages**: repository › **Settings › Pages › Source: GitHub Actions**. Then **Actions › Website › Run workflow**. The site appears at <https://jnaeemx.github.io/NetSpeedMeter/>.
2. **Google Search Console** (<https://search.google.com/search-console>):
   - Add property › *URL prefix* › enter the site address.
   - Choose *HTML tag* verification, copy the `<meta name="google-site-verification" ...>` tag, and paste it in `website/index.html` on the line under the "Google Search Console" comment. Commit; the site updates by itself. Click *Verify*.
   - *Sitemaps* › submit `sitemap.xml`.
   - *URL inspection* › enter the home page › *Request indexing*.
3. **Bing Webmaster Tools** (<https://www.bing.com/webmasters>): sign in and *Import from Google Search Console*. Bing also powers search in Windows and DuckDuckGo.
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
