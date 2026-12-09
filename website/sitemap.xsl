<?xml version="1.0" encoding="UTF-8"?>
<!-- Shows sitemap.xml as a readable page when someone opens it in a browser.
     Search engines ignore this file and read the XML itself. -->
<xsl:stylesheet version="1.0"
    xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
    xmlns:s="http://www.sitemaps.org/schemas/sitemap/0.9"
    xmlns:image="http://www.google.com/schemas/sitemap-image/1.1"
    exclude-result-prefixes="s image">
  <xsl:output method="html" encoding="UTF-8" indent="yes"/>
  <xsl:template match="/">
    <html lang="en">
      <head>
        <meta charset="utf-8"/>
        <meta name="viewport" content="width=device-width, initial-scale=1"/>
        <meta name="robots" content="noindex"/>
        <title>XML sitemap – Net Speed Meter</title>
        <link rel="icon" href="favicon.svg" type="image/svg+xml"/>
        <style>
          body { margin: 0; font: 16px/1.55 "Segoe UI Variable Text", "Segoe UI", system-ui, sans-serif; color: #0f1a33; background: #f3f6fc; }
          header { background: linear-gradient(160deg, #1747c9, #0a1a52); color: #fff; padding: 32px 24px; }
          header div, main { max-width: 1000px; margin: 0 auto; }
          h1 { font: 700 30px/1.15 "Segoe UI Variable Display", "Segoe UI", system-ui, sans-serif; margin: 0 0 8px; }
          header p { margin: 0; color: #dfe7ff; }
          header a { color: #fff; }
          main { padding: 28px 24px 60px; }
          table { width: 100%; border-collapse: collapse; background: #fff; border-radius: 12px; overflow: hidden; box-shadow: 0 0 0 1px #dbe2ee; }
          th, td { text-align: left; padding: 12px 16px; border-bottom: 1px solid #dbe2ee; vertical-align: top; }
          th { background: #e8eef9; font-weight: 600; }
          tr:last-child td { border-bottom: 0; }
          td a { color: #1d4ed8; word-break: break-all; }
          .n { white-space: nowrap; color: #4b5873; }
        </style>
      </head>
      <body>
        <header>
          <div>
            <h1>XML sitemap</h1>
            <p>This is the list of pages that search engines read. It has <xsl:value-of select="count(s:urlset/s:url)"/> pages.
               Submit its address in Google Search Console and Bing Webmaster Tools.
               People looking for something should use the <a href="sitemap/">site map page</a>.</p>
          </div>
        </header>
        <main>
          <table>
            <thead><tr><th>Page</th><th>Last changed</th><th>Pictures</th></tr></thead>
            <tbody>
              <xsl:for-each select="s:urlset/s:url">
                <tr>
                  <td><a href="{s:loc}"><xsl:value-of select="s:loc"/></a></td>
                  <td class="n"><xsl:value-of select="s:lastmod"/></td>
                  <td class="n"><xsl:value-of select="count(image:image)"/></td>
                </tr>
              </xsl:for-each>
            </tbody>
          </table>
        </main>
      </body>
    </html>
  </xsl:template>
</xsl:stylesheet>
