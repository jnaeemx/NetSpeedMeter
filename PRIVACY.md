# Privacy

Net Speed Meter does not collect, store or send personal data.

## What the app does on your PC

- It reads the byte counters of your network adapters through the Windows API (`GetIfTable2`) once a second to calculate the speed. This stays in memory on your PC.
- It saves its own settings (position, size, theme and so on) in the Windows registry under `HKEY_CURRENT_USER\Software\NetSpeedMeter`.
- If "Start with Windows" is on, it adds one entry under `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`.

## The only network request: checking for updates

The app contacts the internet only to check for a newer version, and only:

- when you click **Updates › Check for updates now**, or
- once a day, if **Check for updates automatically** is on. The installer asks you about this, the portable version starts with it off, and you can change it at any time in the menu (**Updates › Check automatically**).

The check is one HTTPS request to GitHub's public API (`api.github.com/repos/<this project>/releases/latest`). The request contains the app's name and version number; nothing about you, your PC or your network use. GitHub handles the request under the [GitHub Privacy Statement](https://docs.github.com/site-policy/privacy-policies/github-general-privacy-statement), like any visit to a GitHub page.

If a newer version exists, the app shows a notification. Nothing is downloaded or installed unless you choose to do so yourself.

## Uninstalling

The uninstaller removes the app, its shortcut, its settings and its startup entry.
