# Privacy

Net Speed Meter does not collect, store or send personal data.

## What the app does on your PC

- It reads the byte counters of your network adapters through the Windows API (`GetIfTable2`) once a second to calculate the speed. This stays in memory on your PC.
- It saves its own settings (position, size, theme and so on) in the Windows registry under `HKEY_CURRENT_USER\Software\NetSpeedMeter`.
- If "Start with Windows" is on, it adds one entry under `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`.
- To show **Data usage**, it reads the totals Windows itself records for each network (the ones in Windows Settings › Data usage): bytes downloaded and uploaded per day, and network names. It keeps them in memory only, and never saves or sends them.

## The only network use: updates

The app contacts the internet only for updates:

- **Checking** for a new version: once a day, and when you click **Updates › Check for updates now**. This is one HTTPS request to GitHub's public API (`api.github.com/repos/<this project>/releases/latest`).
- **Updating**: when a new version exists, the app downloads it from this project's GitHub release (`github.com/<this project>/releases/download/...`), checks its SHA-256 checksum against the release's `SHA256SUMS.txt` and its embedded name and version number, and then installs it.

Automatic checks and installs are **on by default**. The installer shows this as "Keep Net Speed Meter up to date automatically", and the portable version says so in its first notification. Switch them off any time in the app's menu: **Updates › Check automatically** and **Updates › Install updates automatically**.

These requests contain the app's name and version number; nothing about you, your PC or your network use. GitHub handles them under the [GitHub Privacy Statement](https://docs.github.com/site-policy/privacy-policies/github-general-privacy-statement), like any visit to a GitHub page.

## Uninstalling

The uninstaller removes the app, its shortcut, its settings and its startup entry.
