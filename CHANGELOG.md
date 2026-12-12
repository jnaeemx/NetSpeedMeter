# Changelog

All notable changes to Net Speed Meter are listed here, newest first.
Versions are shown as **v1.2, v1.3, …** (full numbers 1.2.0, 1.3.0; a small fix after v1.2 is v1.2.1).

**How to release:** write your changes under *Unreleased* below (Added / Changed / Fixed),
commit, then run **Actions › Release › Run workflow**. It picks the next version number
and moves these notes into it for you. Details: [docs/RELEASING.md](docs/RELEASING.md).

## [Unreleased]

## [1.6.1] - 2026-12-12

### Fixed
- **Check for updates now works on shared connections.** GitHub answers only 60 update checks an hour from one internet address, and on mobile data and with some internet providers, other people on the same address can use them all up. The check then said "Could not check for updates". Now the app asks github.com directly when that happens, so checks and automatic updates keep working.
- If GitHub can't be reached at all, the message now says why (for example, no connection, or a firewall or VPN blocking it) and offers to open the website's download page.

## [1.6.0] - 2026-12-12

### Changed
- **On the taskbar, the widget now keeps out of the way.** It used to stay where it was put, so tray icons of apps that started later ended up under it. Now it:
  - stays right next to the tray icons, moving over as apps add or remove theirs;
  - moves just above the taskbar when app buttons need its place (many apps open), and goes back when they close;
  - hides and shows with a taskbar that auto-hides;
  - finds its place again after Windows Explorer restarts or the screen changes.
- Drag the widget onto the taskbar to keep it there: while you drag, it lines up with the taskbar and stops at the tray. Right-click › **Move off the taskbar** puts it back above the taskbar. A widget already on the taskbar is kept there automatically.

### Fixed
- After a click on the taskbar, the widget comes back in front of it within a few hundredths of a second (it could take a tenth of a second, a visible blink).

## [1.5.0] - 2026-12-12

### Added
- **Data limit** for a data plan or a mobile data pack: right-click › Data usage › Data limit…, enter how much data you have, and choose whether it is for every day, every month (restarting on the day your plan does) or a pack that lasts a number of days. It can count all networks or just one, such as your phone's hotspot.
  - The widget shows how much is **left**, and the line between the speeds and the data usage fills up as you use it: blue, amber from 80%, red when it is used up.
  - You get a notification at 80% and when the limit is used up (once each per day, month or pack; you can switch them off).
  - The Data usage window shows what's left, the percentage used and when the limit restarts.
  - Like the rest of the data usage, it is read from Windows' own records, so data used while the app wasn't running counts too.

## [1.4.5] - 2026-12-10

### Fixed
- **Data usage is no longer counted twice** for data that goes through a VPN or the virtual network adapter of WSL, Hyper-V or Docker as well as through Wi-Fi or Ethernet. Those adapters are left out while a real one is connected, and the Data usage window says how many were left out.
- Updates keep "Start with Windows" switched off if you turned it off in Windows Settings › Apps › Startup.
- If Windows takes too long to answer a data usage request, the request is now cancelled instead of left running.

## [1.4.4] - 2026-12-10

### Fixed
- The Start menu, search and the other Windows panels are now also recognised by their window type, so the widget stays visible while they are open even when Windows doesn't let the app see which program they belong to.

## [1.4.3] - 2026-12-10

### Fixed
- The widget no longer disappears while the Start menu, search, notifications or quick settings are open. Windows draws these as full-screen windows, and "Hide during full-screen apps" mistook them for a full-screen game or video. Real full-screen apps still hide it.

## [1.4.2] - 2026-12-10

### Fixed
- The widget on the taskbar no longer blinks when you click the taskbar or an icon next to the clock. It now moves back in front of the taskbar right away, and menus that open from the taskbar stay in front of it.

## [1.4.1] - 2026-12-10

### Changed
- **Data usage now comes from Windows' own records**, the same ones Windows Settings shows under Data usage. So the totals include everything this PC used, also while Net Speed Meter wasn't running, and they're there from the moment you turn the feature on.
- The Data usage window (double-click the widget) also lists the networks the data went through in the last 30 days, such as your Wi-Fi and your phone's hotspot.
- The menu is simpler: **Data usage › Show today and last 7 days on the widget**, **Last 30 days** and **Windows data usage settings**. Net Speed Meter no longer keeps its own usage file; the one version 1.4 made is deleted.

## [1.4.0] - 2026-12-10

### Added
- **Data usage (optional, off by default).** Turn it on with right-click › Data usage › Count data usage. The widget then shows how much data this PC used today and in the last 7 days, next to the speeds. The tray icon's tooltip shows the same totals.
- **Data usage window**, opened from Data usage › Statistics or by double-clicking the widget. It shows today, the last 7 days, the last 30 days and this month (download and upload), and a chart of each day's total for the last 30 days. Point at a bar, or use the arrow keys, to see that day's numbers.
- The totals are counted while the app is running and saved only on this PC, in `%LOCALAPPDATA%\NetSpeedMeter\usage.csv` (a plain CSV file you can open in Excel). Data usage › Clear history deletes them, and uninstalling removes them too.

## [1.3.2] - 2026-12-09

### Added
- The app, the installer and the portable zip now include **THIRD-PARTY-NOTICES.txt**, with the licenses of the open-source parts built into them (the mingw-w64 and GCC runtime code in the app, and NSIS in the installer).
- The About window mentions these open-source parts and where to find their notices.

### Changed
- Every source file now carries a short license line (MIT) with the author's name.
- The website's icons are now drawn from scratch for this project, and every page notes that Windows is a Microsoft trademark and that Net Speed Meter is an independent project.
- The blog posts have new diagrams: bits and bytes, a download-time chart, a "where to start" flowchart for slow internet, a "which tool to open" guide and what a metered connection does.

### Fixed
- Some pages on the website were slightly wider than small phone screens.

## [1.3.1] - 2026-12-09

### Added
- The installer now shows the Net Speed Meter logo on its welcome and finish pages and in the corner of every step, and names the developer, Sk Md Jannatul Naeem, at the bottom.
- The website has a sharp logo favicon (SVG) on every page, and shows the logo on the home page, the download page, the footer and the "page not found" page.
- Release builds can now be code-signed with a certificate in the developer's own name, so Windows shows **Publisher: Sk Md Jannatul Naeem** instead of *Unknown Publisher*. This turns on by itself once the certificate is set up (see docs/WINDOWS-WARNINGS.md).

### Changed
- "You have the latest version" now shows the app's logo.
- Help on the website and in the release notes now also explains Windows' *Unknown Publisher* prompt.

## [1.3.0] - 2026-12-09

### Changed
- **Updates are now fully automatic.** Net Speed Meter checks GitHub once a day and installs new versions by itself (after checking them for integrity), then restarts and says "Updated to v1.x". Switch this off any time under **Updates › Install updates automatically**.
- **Updates › Check for updates now** installs a newer version right away, with a progress window and a Cancel button. It no longer asks first or opens the GitHub page.
- If an update fails, the app explains why and offers **Try again** (the download page is still there as a last resort).
- The installer's option is now "Keep Net Speed Meter up to date automatically" (ticked by default). Updating keeps your earlier choice.
- If you had update checks on, automatic installation is switched on once, and a notification tells you.

## [1.2.0] - 2026-12-09

### Added
- **Automatic updates.** When a new version is out, choose **Update now**: the app downloads it from GitHub, checks it (SHA-256 checksum and version number), installs it and restarts by itself. Your settings are kept. Works for the installed and the portable version.
- New option **Updates › Install updates automatically**, to install new versions without asking.
- After an update, a notification says "Updated to Net Speed Meter v1.x". Click it to see what's new.
- **Updates › What's new in this version** opens the release notes of the version you have.
- Each release also contains `NetSpeedMeter.exe` on its own, which the portable version's updater uses.
- Version names: releases are now called v1.2, v1.3, …, and the Release workflow picks the next number for you (minor, patch or major).

### Changed
- Installing an update keeps your choices for "Start with Windows" and update checks, also when the app updates itself.
- The update dialog, notifications and menu show short version names (v1.2 instead of v1.2.0).

### Fixed
- Opacity: a saved value outside the menu's 40–100 % range is reset, so the menu always shows the current choice.
- Menus follow a switch between Windows dark and light mode without restarting the app.

## [1.1.1] - 2026-12-09
### Added
- Permanent download links that always give the newest version: `releases/latest/download/NetSpeedMeter-Setup.exe` and `NetSpeedMeter-Portable.zip`.
- Website: showcase home page, a download page that starts the download by itself, and a guide to showing internet speed on the Windows 11 taskbar.
- Ready-to-import GitHub rulesets that protect the main branch.

### Changed
- Release files keep the same names in every version (`NetSpeedMeter-Setup.exe`, `NetSpeedMeter-Portable.zip`).
- GitHub Actions updated to their newest versions.

### Fixed
- "Check for updates now" always gives an answer, even when an automatic check is already running.
- Clearer message when the update check can't reach GitHub.
- The website workflow now explains how to fix the GitHub Pages source setting.

## [1.1.0] - 2026-12-09
### Added
- Windows installer: installs for your account only (no admin rights), Start menu shortcut, uninstall from Settings › Apps.
- Optional update check: the app tells you when a newer version is on GitHub (Right-click › Updates).
- Version number in the app, the About box and the file properties.
- Developer name (Sk Md Jannatul Naeem) in the About box, file properties, installer and Settings › Apps.
- Open-source project files: MIT license, privacy statement, automatic builds and releases.
- Project website with search-engine optimisation (published on GitHub Pages).

### Changed
- The installer asks whether to start with Windows and whether to check for updates.
- Installing a new version closes the running one first and keeps your settings.

## [1.0.0] - 2026-12-09
### Added
- First version: floating download/upload speed widget, tray icon with session totals,
  start with Windows, units, sizes, layouts, themes, opacity, adapter choice,
  "Move onto taskbar", and hiding during full-screen apps.
