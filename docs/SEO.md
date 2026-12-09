# Getting Net Speed Meter found (SEO)

## Already done in this repository

- **Website** (`website/`, built by `scripts/build_website.py` and published by the *Website* workflow to GitHub Pages) with four pages: home/showcase, download (starts the download by itself), the guide *How to show internet speed on the taskbar in Windows 11*, and privacy. It has:
  - a keyword-focused title, description and headings ("internet speed meter for Windows 11", "show internet speed on taskbar", "net speed monitor")
  - a canonical address, `robots.txt` and `sitemap.xml`, filled in automatically with the real site address
  - structured data (schema.org `SoftwareApplication`, `Person`, `WebSite`, `FAQPage`), so search engines understand it is free Windows software by Sk Md Jannatul Naeem
  - Open Graph / Twitter tags and a 1200×630 preview image (`og-image.png`), for good-looking links on Facebook, WhatsApp, X, LinkedIn and Discord
  - favicon and app icons, a fast page with no external fonts or trackers, mobile-friendly layout, dark mode
  - a visible FAQ that answers common searches, breadcrumbs, and article markup for the guide
  - permanent download links (`releases/latest/download/NetSpeedMeter-Setup.exe`) that always give the newest version
- **GitHub repository**: description, topics and website link (set in the repository's *About* box), and a keyword-rich README with badges and a preview image.

## One-time steps for you (10 minutes)

1. **Turn on GitHub Pages**: repository › **Settings › Pages › Build and deployment › Source: GitHub Actions** (not "Deploy from a branch", which would show the README instead of the website). Then **Actions › Website › Run workflow**. The site appears at <https://jnaeemx.github.io/NetSpeedMeter/>.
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
