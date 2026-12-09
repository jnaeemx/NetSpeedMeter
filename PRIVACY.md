# Privacy

Net Speed Meter does not collect, store or send personal data.

## What the app does on your PC

- It reads the byte counters of your network adapters through the Windows API (`GetIfTable2`) once a second to calculate the speed. This stays in memory on your PC.
- It saves its own settings (position, size, theme and so on) in the Windows registry under `HKEY_CURRENT_USER\Software\NetSpeedMeter`.
- If "Start with Windows" is on, it adds one entry under `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`.

## The only network use: updates

The app contacts the internet only for updates:

- **Checking** for a new version: when you click **Updates › Check for updates now**, or once a day if **Check for updates automatically** is on. The installer asks you about this, the portable version starts with it off, and you can change it at any time in the menu. This is one HTTPS request to GitHub's public API (`api.github.com/repos/<this project>/releases/latest`).
- **Updating**: only when you choose **Update now**, or if you turned on **Updates › Install updates automatically** (off unless you switch it on). The app downloads the new version of this project from its GitHub release (`github.com/<this project>/releases/download/...`), checks its SHA-256 checksum against the release's `SHA256SUMS.txt` and its embedded name and version number, and then installs it.

These requests contain the app's name and version number; nothing about you, your PC or your network use. GitHub handles them under the [GitHub Privacy Statement](https://docs.github.com/site-policy/privacy-policies/github-general-privacy-statement), like any visit to a GitHub page.

## Uninstalling

The uninstaller removes the app, its shortcut, its settings and its startup entry.
