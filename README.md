<p align="center">
  <img src="assets/logo.svg" width="112" alt="Net Speed Meter logo">
</p>

<h1 align="center">Net Speed Meter</h1>

<p align="center">
  <b>Free, open-source internet speed meter for Windows 11 and 10.</b><br>
  Shows your live <b>download ↓</b> and <b>upload ↑</b> speed in a tiny widget on the taskbar or anywhere on screen.<br>
  Developed by <b>Sk Md Jannatul Naeem</b>.
</p>

<p align="center">
  <a href="https://github.com/jnaeemx/NetSpeedMeter/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/jnaeemx/NetSpeedMeter?label=download&color=22c55e"></a>
  <a href="https://github.com/jnaeemx/NetSpeedMeter/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/jnaeemx/NetSpeedMeter/total?color=2563eb"></a>
  <a href="https://github.com/jnaeemx/NetSpeedMeter/actions/workflows/build.yml"><img alt="Build" src="https://github.com/jnaeemx/NetSpeedMeter/actions/workflows/build.yml/badge.svg"></a>
  <a href="LICENSE"><img alt="MIT License" src="https://img.shields.io/badge/license-MIT-blue"></a>
  <img alt="Windows 11 and 10" src="https://img.shields.io/badge/Windows-11%20%7C%2010-0078D4">
</p>

<p align="center">
  <a href="https://github.com/jnaeemx/NetSpeedMeter/releases/latest/download/NetSpeedMeter-Setup.exe"><b>⬇ Download for Windows (installer)</b></a> ·
  <a href="https://github.com/jnaeemx/NetSpeedMeter/releases/latest/download/NetSpeedMeter-Portable.zip">Portable zip</a> ·
  <a href="https://jnaeemx.github.io/NetSpeedMeter/"><b>🌐 Website</b></a> ·
  <a href="https://jnaeemx.github.io/NetSpeedMeter/blog/">Blog</a>
</p>

<p align="center">
  <img src="website/og-image.png" width="720" alt="Net Speed Meter widget showing download and upload speed on Windows 11">
</p>

<!-- Tip: add a screenshot here, e.g. docs/screenshot.png, and show it with ![Screenshot](docs/screenshot.png) -->

## Show internet speed on the Windows 11 taskbar

Windows 11 has no built-in network speed indicator on the taskbar. Net Speed Meter adds one: install it, right-click the speed widget and choose **Move onto taskbar**. It sits next to the clock and shows your download and upload speed, updated every second. It stays next to the tray icons as apps add theirs, and steps just above the taskbar when app buttons need its place, so it never covers them. It is a lightweight **net speed monitor**, **bandwidth meter** and **network traffic monitor** in one, without ads or tracking.

## Features

- Live download and upload speed, updated every second
- Small floating widget: drag it anywhere, or right-click › **Move onto taskbar**
- On the taskbar it keeps out of the way: next to the tray icons as apps add theirs, just above the taskbar when app buttons need the room, hidden with an auto-hiding taskbar
- Stays on top, and hides itself while a game or video is full screen
- Tray icon: hover to see speeds and how much you used this session
- **Data usage** from Windows' own records: today and the last 7 days beside the speeds (optional), and a window with a 30-day chart and the networks used
- **Data limit** for a data plan or pack (daily, monthly or for a number of days, on all networks or just one such as a phone hotspot): the widget shows what's left and warns you at 80% and when it runs out
- Units in KB/s · MB/s or Kbps · Mbps, three text sizes, one or two rows
- Dark, light or "match Windows" theme, adjustable opacity
- Choose one network adapter or count them all
- Starts with Windows (you can turn this off)
- **Updates itself automatically**, with every download checked (SHA-256 and version) before it is installed
- Sharp on high-DPI screens, uses almost no CPU or memory, under 300 KB
- No ads, no tracking, no account

## Download

| | | |
| --- | --- | --- |
| **Installer** (recommended) | [⬇ NetSpeedMeter-Setup.exe](https://github.com/jnaeemx/NetSpeedMeter/releases/latest/download/NetSpeedMeter-Setup.exe) | Installs for your account only, no admin rights needed |
| **Portable** | [⬇ NetSpeedMeter-Portable.zip](https://github.com/jnaeemx/NetSpeedMeter/releases/latest/download/NetSpeedMeter-Portable.zip) | No installation: unzip, move `NetSpeedMeter.exe` to a permanent folder and run it |

These links always download the newest version. Requirements: Windows 11 or Windows 10, 64-bit.
Older versions and release notes: [all releases](https://github.com/jnaeemx/NetSpeedMeter/releases). Download page with help: [https://jnaeemx.github.io/NetSpeedMeter/download/](https://jnaeemx.github.io/NetSpeedMeter/download/)

To uninstall: **Settings › Apps › Installed apps › Net Speed Meter › Uninstall**.

### "Windows protected your PC" or "Unknown Publisher"?

New apps that are not yet code-signed get these warnings from Windows. They do not mean anything was found in the file. On *Windows protected your PC*, click **More info**, then **Run anyway**; on *Open File – Security Warning (Unknown Publisher)*, click **Run**.
Every release is built automatically from the public source code in this repository by GitHub Actions, and each release lists SHA-256 checksums. More: [docs/WINDOWS-WARNINGS.md](docs/WINDOWS-WARNINGS.md).

## How to use

| Action | How |
| --- | --- |
| Move the widget | Drag it with the mouse |
| All options | Right-click the widget or the tray icon |
| Show or hide the widget | Left-click the tray icon |
| Speeds and session totals | Hover over the tray icon |
| Data usage on the widget | Right-click › Data usage › Show today and last 7 days on the widget |
| Last 30 days of data usage | Double-click the widget |
| Data limit for a plan or pack | Right-click › Data usage › Data limit… |
| Put it next to the clock | Right-click › Move onto taskbar (or drag it onto the taskbar) |
| Take it off the taskbar | Right-click › Move off the taskbar |
| Quit | Right-click › Exit |

## Privacy

Net Speed Meter reads your PC's own network counters and sends no personal data. Data usage totals are read from Windows' own records and never leave your PC. It only contacts GitHub to check for and install updates, which you can switch off. Details: [PRIVACY.md](PRIVACY.md).

## Updating

Nothing to do: once a day Net Speed Meter checks this repository's releases and installs a new version by itself. It checks the download's SHA-256 checksum and version number first, then restarts with your settings kept. To update right away: right-click the widget › **Updates › Check for updates now**. To turn automatic installs off: **Updates › Install updates automatically**.

Using a version older than v1.3? Install the newest version once with the installer link above; after that it updates itself.

Versions are named **v1.2, v1.3, …** (small fixes: v1.2.1). See the [changelog](CHANGELOG.md).

## Build it yourself

You need MinGW-w64 and NSIS. On Ubuntu/Debian or WSL:

```sh
sudo apt install gcc-mingw-w64-x86-64 binutils-mingw-w64-x86-64 nsis zip
bash scripts/build.sh       # app + installer + portable zip, into dist/
bash scripts/build.sh exe   # only build/NetSpeedMeter.exe
```

On Windows you can use [MSYS2](https://www.msys2.org): in its UCRT64 shell run
`pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-nsis zip` and then `bash scripts/build.sh`.

Unit tests: `cc -std=c11 -DNSM_PARSE_ONLY -Isrc tests/test_update.c src/update.c -o test_update && ./test_update`

### Project layout

| Path | What's there |
| --- | --- |
| `src/main.c` | The app: widget, tray icon, menu, speed measurement, settings |
| `src/update.c` | Optional check for a newer release on GitHub |
| `src/app.rc`, `src/app.manifest` | Icon, version info, Windows 11 DPI and visual-style settings |
| `assets/` | Icon (`app.ico`) and the script that draws it (`make_icon.py`) |
| `installer/installer.nsi` | Windows installer (NSIS) |
| `scripts/build.sh` | Builds everything |
| `website/` | The project website (built by `scripts/build_website.py`, published to GitHub Pages by `pages.yml`) |
| `.github/workflows/` | Automatic builds (`build.yml`), releases (`release.yml`) and website (`pages.yml`) |
| `VERSION`, `CHANGELOG.md` | Current version number and the list of changes |

## Contributing

Bug reports, ideas and pull requests are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).
Maintainers: first-time setup is in [docs/GETTING-STARTED.md](docs/GETTING-STARTED.md), publishing a new version in [docs/RELEASING.md](docs/RELEASING.md), and search-engine visibility in [docs/SEO.md](docs/SEO.md).

## Code signing policy

Windows releases are built only by GitHub Actions from this public repository.
Releases are not code-signed yet, so Windows shows *Unknown Publisher*. The release workflow signs them automatically once a certificate issued to Sk Md Jannatul Naeem (or a free [SignPath Foundation](https://signpath.org) certificate) is set up; see [why Windows warns](docs/WINDOWS-WARNINGS.md).
Team roles, approvals and the privacy statement are in the full [code signing policy](docs/CODE_SIGNING_POLICY.md).

<!-- When releases are signed, replace the first line above with one of:
Releases are code-signed by Sk Md Jannatul Naeem.
Free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org).
-->

## License

Copyright © 2026 Sk Md Jannatul Naeem. Released under the [MIT License](LICENSE): free to use, change and share.

The downloads also contain small parts of other open-source projects (the mingw-w64 runtime and GCC helper routines in the app, NSIS in the installer). Their licenses and notices are in [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt), which is also included with the installer and the portable zip. The icon, logo and all pictures were made for this project by the scripts in [assets/](assets).

Windows is a trademark of the Microsoft group of companies. Net Speed Meter is an independent project and is not affiliated with or endorsed by Microsoft.
