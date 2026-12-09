# Why Windows warns about Net Speed Meter, and how that goes away

## What the warning is

When you download an `.exe` from the internet, Windows marks the file as downloaded. When you open it, **Microsoft Defender SmartScreen** asks Microsoft's cloud service whether the file is known and trusted. A new file from an unknown publisher gets:

> **Windows protected your PC** — Microsoft Defender SmartScreen prevented an unrecognized app from starting.

This is a *reputation* check, not a virus finding. It appears for almost every new app from a small developer. Browsers (Edge, Chrome) may also say the file "isn't commonly downloaded".

**Smart App Control** (on some new Windows 11 installs) is stricter: it blocks apps that Microsoft doesn't know *and* that are not signed, with no "Run anyway" option.

**No change to the program's code can remove these warnings.** They depend on two things:

1. **A digital signature** (Authenticode code signing) from a certificate Windows trusts, and
2. **Reputation**, which a signed publisher builds up as people download and run its files.

## How to sign this project (options compared)

| Option | Cost | Who can get it | Effect |
| --- | --- | --- | --- |
| **SignPath Foundation** (recommended) | Free for open-source projects | Any qualifying open-source project; the certificate names "SignPath Foundation" as publisher | Signed releases. Smart App Control lets signed apps run. SmartScreen warnings fade as reputation builds. |
| **Microsoft Store (MSIX package)** | Free (individual developer account) | Anyone | No SmartScreen warning: Microsoft signs Store packages. Needs the app repackaged as MSIX. |
| Microsoft Store (EXE installer) | Free account, but you must sign the installer yourself | Anyone with a certificate | No SmartScreen prompt when installed from the Store. |
| Azure Artifact Signing (formerly Trusted Signing) | About US$10 per month | Organisations in the USA, Canada, EU, UK; **individuals only in the USA and Canada** | Signed; reputation builds over time. |
| Standard (OV) certificate | About US$150–300 per year, hardware token required | Worldwide | Signed; reputation builds over time. |
| EV certificate | US$400+ per year | Worldwide | **Since 2024 no better than OV for SmartScreen.** Not worth it for this. |
| Self-signed certificate | Free | — | Does **not** help; Windows doesn't trust it. |

### Plan for this project

1. **Now:** publish unsigned releases (as required by SignPath, which only accepts projects that already have a release). Tell users about *More info › Run anyway* (the release notes do this automatically) and provide checksums (done automatically).
2. **Apply to SignPath Foundation:** <https://signpath.org> › Apply. The project already meets its main conditions:
   - OSI-approved license (MIT) ✔
   - Built only by GitHub Actions on GitHub-hosted runners from the public repository ✔
   - Code signing policy page with team roles and privacy statement ✔ (`docs/CODE_SIGNING_POLICY.md`, linked from the README) — fill in your name
   - Privacy policy, shown during installation, with an option to turn the network feature off ✔ (`PRIVACY.md`, installer page, menu)
   - Uninstaller ✔
   - You must turn on **two-factor authentication** on GitHub (and on SignPath).
3. **When accepted:** set up the GitHub secret and variables below. The release workflow then signs the app *and* the installer by itself.
4. **Optional, later:** publish to the Microsoft Store and to `winget` for even easier installs.

## Turning on signing in this repository (after SignPath accepts you)

In SignPath:
1. Create the project (slug e.g. `NetSpeedMeter`) and connect it to this GitHub repository.
2. Add an artifact configuration: paste `signpath/artifact-configuration.xml` and make it the **default**.
3. Use the `release-signing` signing policy that SignPath sets up, with yourself as approver.
4. Create an API token for a user with *submitter* rights (Users › your CI user › API token).
5. Install the SignPath GitHub App on the repository, if they ask you to.

In GitHub, open the repository › **Settings › Secrets and variables › Actions**:

| Kind | Name | Value |
| --- | --- | --- |
| Secret | `SIGNPATH_API_TOKEN` | the API token |
| Variable | `SIGNPATH_ORGANIZATION_ID` | your SignPath organisation ID (in the SignPath URL) |
| Variable | `SIGNPATH_PROJECT_SLUG` | e.g. `NetSpeedMeter` |
| Variable | `SIGNPATH_SIGNING_POLICY_SLUG` | e.g. `release-signing` |

That's all. From the next release on, the workflow sends the app, then the installer, to SignPath. Approve each request in SignPath (you get an email). The workflow waits up to an hour per request.
Then update the "Code signing policy" lines in `README.md` (see the comment there).

## If an antivirus flags the file

Small new programs are sometimes wrongly flagged ("false positive"), often with generic names like `Wacatac` or `!ml`.
- Microsoft Defender: submit the file as a false positive at <https://www.microsoft.com/wdsi/filesubmission> (choose "Software developer").
- Other vendors have similar forms; you can check the file on VirusTotal to see which ones.
Signing the releases makes false positives much rarer.

## What users can check meanwhile

- Download only from the project's GitHub **Releases** page.
- Compare the file's SHA-256 checksum with `SHA256SUMS.txt` (see `SECURITY.md`).
- The source code and the exact build steps are public; every release links to the GitHub Actions run that built it.
