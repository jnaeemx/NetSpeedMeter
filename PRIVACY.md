# Privacy

Net Speed Meter does not collect, store or send personal data.

## What the app does on your PC

- It reads the byte counters of your network adapters through the Windows API (`GetIfTable2`) once a second to calculate the speed. This stays in memory on your PC.
- It saves its own settings (position, size, theme and so on) in the Windows registry under `HKEY_CURRENT_USER\Software\NetSpeedMeter`.
- If "Start with Windows" is on, it adds one entry under `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`.
- If you turn on **Data usage** (off unless you do), it keeps a daily total of bytes downloaded and uploaded in `%LOCALAPPDATA%\NetSpeedMeter\usage.csv` on your PC. The file holds dates and byte counts only (no websites, apps or addresses) and is never sent anywhere. **Data usage › Clear history** deletes it.

## The only network use: updates

The app contacts the internet only for updates:

- **Checking** for a new version: once a day, and when you click **Updates › Check for updates now**. This is one HTTPS request to GitHub's public API (`api.github.com/repos/<this project>/releases/latest`).
- **Updating**: when a new version exists, the app downloads it from this project's GitHub release (`github.com/<this project>/releases/download/...`), checks its SHA-256 checksum against the release's `SHA256SUMS.txt` and its embedded name and version number, and then installs it.

Automatic checks and installs are **on by default**. The installer shows this as "Keep Net Speed Meter up to date automatically", and the portable version says so in its first notification. Switch them off any time in the app's menu: **Updates › Check automatically** and **Updates › Install updates automatically**.

These requests contain the app's name and version number; nothing about you, your PC or your network use. GitHub handles them under the [GitHub Privacy Statement](https://docs.github.com/site-policy/privacy-policies/github-general-privacy-statement), like any visit to a GitHub page.

## Uninstalling

The uninstaller removes the app, its shortcut, its settings, its data usage history and its startup entry.
