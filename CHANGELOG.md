# Changelog

All notable changes to Net Speed Meter are listed here.
The newest version is at the top. Version numbers follow [semantic versioning](https://semver.org): MAJOR.MINOR.PATCH.

<!--
How to add a release:
1. Copy the template below to just under this comment.
2. Put the same number in the VERSION file.
3. Run the "Release" workflow (see docs/RELEASING.md).

## [1.2.0] - YYYY-MM-DD
### Added
- ...
### Changed
- ...
### Fixed
- ...
-->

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
