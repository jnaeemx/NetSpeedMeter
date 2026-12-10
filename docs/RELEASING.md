# Publishing a new version

Everything happens on github.com; you don't need to install anything.

## Version names

| You changed… | Choose | Example |
| --- | --- | --- |
| New features or noticeable improvements | **minor** | v1.2 → **v1.3** |
| Only small fixes | **patch** | v1.3 → **v1.3.1** |
| Something big (a redesign, things working differently) | **major** | v1.9 → **v2.0** |

People see short names like **v1.3**. The full number behind it is 1.3.0 (that's what is in the `VERSION` file and the release tag `v1.3.0`).

## Every time you release

1. **Make your changes** to the code (or merge a pull request).
   The **Build** workflow compiles and tests every change. If it shows a red ✗ under **Actions**, open it to see the error. Its **Artifacts** section has a test build you can try.

   For changes to the widget or its windows, also run **Actions › Windows check › Run workflow**. It starts the app on a real Windows PC and checks the widget, the Data usage window, clicks on the taskbar, the Start menu and full-screen windows. Its notes show the results, and its **Artifacts** have screenshots. It only runs when you start it, so it never sends emails on its own.

2. **Write down what changed** under `## [Unreleased]` at the top of `CHANGELOG.md`:
   ```markdown
   ## [Unreleased]

   ### Added
   - Shows the network name in the tooltip.

   ### Fixed
   - Widget no longer hides behind the taskbar after sleep.
   ```
   Commit it. This text becomes the release notes and the "What's new" on the website.

3. **Release:** **Actions › Release › Run workflow**, choose **minor**, **patch** or **major**, and click **Run workflow**.

   The workflow then, by itself:
   - picks the next number, writes it into `VERSION` and turns *Unreleased* into that version in `CHANGELOG.md` (commit "Release v1.3")
   - builds and tests the app, the installer and the portable files (and signs them once code signing is set up)
   - publishes the GitHub release **Net Speed Meter v1.3** with `NetSpeedMeter-Setup.exe`, `NetSpeedMeter-Portable.zip`, `NetSpeedMeter.exe` and `SHA256SUMS.txt`
   - refreshes the website

4. **Done.** Within a day, every copy of v1.3 or newer installs the new version by itself (unless the user switched automatic installs off; they get a "Click here to update" notification instead). Anyone can update at once with **Updates › Check for updates now**.

> Prefer setting the number yourself? Put it in `VERSION`, add a matching `## [1.3.0] - date` section to `CHANGELOG.md`, and run the workflow with **current**. People who use git can also push a tag: `git tag v1.3.0 && git push origin v1.3.0` (it must match `VERSION`).

## How the in-app update works

1. Once a day (and on **Updates › Check for updates now**) the app asks GitHub for the latest release (`releases/latest`) and compares its version with its own.
2. If it's newer, the app updates by itself: automatically in the background, or with a progress window when the user clicked *Check for updates now*. It downloads `SHA256SUMS.txt` and the right file from that release: `NetSpeedMeter-Setup.exe` for an installed copy, `NetSpeedMeter.exe` for a portable one.
3. It checks the file's SHA-256 against `SHA256SUMS.txt`, and that the file's built-in product name is "Net Speed Meter" with exactly the new version number. If anything doesn't match, nothing is installed and the user can try again.
4. Installed copy: it runs the installer silently. The installer closes the app, keeps the user's choices, installs and starts the new version.
   Portable copy: it renames itself to `NetSpeedMeter.exe.old`, puts the new file in its place, starts it and exits. The new version removes the old file.
5. The new version shows "Updated to Net Speed Meter v1.3".

Users switch automatic installs off under **Updates › Install updates automatically**. Copies older than v1.3 can't install updates by themselves: v1.2 asks first, v1.1 only opens the release page.

So **don't rename or remove the release files**, and always publish through the Release workflow, which creates them and their checksums.

## If something goes wrong

| Message in the Release run | What to do |
| --- | --- |
| "Version … has already been released" | Choose minor, patch or major instead of current, or raise the number in `VERSION`. |
| "Run the Release workflow on the main branch" | In *Run workflow*, keep "Use workflow from: main". |
| "CHANGELOG.md has no '## [x.y.z]' section" | Only a warning: the notes will be short. Next time, write them under *Unreleased* first. |
| A compile error | Fix the code; the **Build** workflow shows the same error on every commit. |
| A release has a mistake | Publish a fix as a **patch** release (e.g. v1.3.1). Avoid deleting a release that people may already be updating to. |
