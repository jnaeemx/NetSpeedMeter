# Publishing a new version

You can do all of this in the browser on github.com, without installing anything.

## Every time you update

1. **Make your changes** to the code (or merge a pull request).
   After each change, the **Build** workflow compiles and tests everything. If it shows a red ✗ under **Actions**, open it to see the error.
   Its **Artifacts** section has a test build you can try first.

2. **Pick the new version number** and write it in the `VERSION` file (just the number, e.g. `1.2.0`):
   - small fix → raise the last number: `1.1.0` → `1.1.1`
   - new feature → raise the middle number: `1.1.1` → `1.2.0`
   - big change → raise the first number: `1.2.0` → `2.0.0`

3. **Describe the changes** at the top of `CHANGELOG.md`:
   ```markdown
   ## [1.2.0] - 2026-12-20
   ### Added
   - Shows the network name in the tooltip.
   ### Fixed
   - Widget no longer hides behind the taskbar after sleep.
   ```
   This text becomes the release notes.

4. **Commit** both files to the `main` branch.

5. **Release:** go to **Actions › Release › Run workflow › Run workflow**.
   In about 2 minutes (longer if signing needs your approval), the new version appears under **Releases** with:
   - `NetSpeedMeter-Setup-1.2.0.exe` (installer)
   - `NetSpeedMeter-1.2.0-portable.zip`
   - `SHA256SUMS.txt`

6. **Done.** Users who have update checks on get a notification within a day; anyone can also click *Right-click › Updates › Check for updates now*.

> Alternative for people who use git: `git tag v1.2.0 && git push origin v1.2.0` starts the same release workflow. The tag must match the `VERSION` file.

## If something goes wrong

| Message in the Release run | What to do |
| --- | --- |
| "Version 1.2.0 has already been released" | Put a higher number in `VERSION`. |
| "The VERSION file must contain a number like 1.2.0" | Use exactly three numbers with dots, nothing else. |
| A compile error | Fix the code; the **Build** workflow shows the same error on every commit. |
| A release has a mistake | Publish a fixed version with a higher number. You can also delete a release (and its tag) under **Releases** and run it again. |

## Releasing several times a day

That's fine: every run makes a new release with its own number. Users are only notified once per new version, never more than once a day.
