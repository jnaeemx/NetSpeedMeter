# Why Windows warns about Net Speed Meter, and how that goes away

## What the warnings are

When you download an `.exe` from the internet, Windows marks the file as downloaded. When you open it, you may see one of these:

- **Open File – Security Warning … Publisher: Unknown Publisher.** Windows looks for a digital signature in the file to show who made it. An unsigned file has no publisher name, so Windows says *Unknown Publisher*. Click **Run**.
- **Windows protected your PC** (Microsoft Defender SmartScreen). Windows asks Microsoft's cloud whether the file is known and trusted. A new file from a publisher it doesn't know yet gets this. Click **More info**, then **Run anyway**.
- Browsers (Edge, Chrome) may say the file "isn't commonly downloaded".
- **Smart App Control** (on some new Windows 11 installs) is stricter: it blocks apps that Microsoft doesn't know *and* that are not signed, with no "Run anyway" option.

These are *identity and reputation* checks, not virus findings.

**No change to the program's code can remove them.** They depend on two things:

1. **A digital signature** (Authenticode code signing) from a certificate that Windows trusts. This is the *only* thing that puts a name after "Publisher:". Windows shows exactly the name written in the certificate, and the certificate authority checks your ID before writing it.
2. **Reputation**, which a signed publisher builds up as people download and run its files. Signing removes "Unknown Publisher" at once; the SmartScreen "Windows protected your PC" screen fades over the following weeks as downloads add up.

## Ways to sign this project

| Option | What Windows shows as Publisher | Cost | Signs automatically in this repo |
| --- | --- | --- | --- |
| **SSL.com IV Code Signing** with eSigner cloud signing | **Sk Md Jannatul Naeem** | Certificate about US$129 a year, plus an eSigner cloud-signing subscription (30-day free trial) | **Yes**: add 4 secrets (below) |
| Certum Standard Code Signing in the Cloud | **Sk Md Jannatul Naeem** | From about €209 | Not yet (signing tool would need adding) |
| Certum Open Source Code Signing in the Cloud | Open Source Developer, Sk Md Jannatul Naeem | From about €49 | Not yet (signing tool would need adding) |
| **SignPath Foundation** | SignPath Foundation | Free for qualifying open-source projects | **Yes**: secret + 3 variables (below) |
| Azure Artifact Signing | Your name | About US$10 a month | No. Individuals only in the USA and Canada |
| Microsoft Store (MSIX package) | Your name (Store listing) | Free individual developer account | No. App would need repackaging |
| Self-signed certificate | Unknown Publisher | Free | Does **not** help: Windows doesn't trust it |

Prices change; check the seller's page before buying. All of them check your identity with a government-issued ID before they issue a certificate in your name.

> **Keep certificates and passwords to yourself.** Never commit a certificate, private key or password to the repository, never paste them into an issue, chat or AI tool, and only enter them in GitHub's encrypted **Secrets** page.

## Option A: your own name as publisher (SSL.com, automatic)

1. Buy **IV Code Signing** (Individual Validation) at SSL.com and choose **eSigner cloud signing** as key storage (not the USB YubiKey: a USB key can't be used by GitHub's build servers).
2. Complete the identity check (photo ID, sometimes a short video call). The name on your ID is the name Windows will show.
3. In your SSL.com account, enrol the certificate in **eSigner** and set up its two-factor code for automation, following SSL.com's guide *"Automate eSigner code signing"*. It gives you a secret code (the *TOTP secret*) that lets the build server create the one-time codes itself.
4. Note the certificate's **Credential ID** from its eSigner details in your SSL.com account (you can leave this secret out if you have only one certificate).
5. In GitHub open **NetSpeedMeter › Settings › Secrets and variables › Actions › New repository secret** and add:

| Secret | Value |
| --- | --- |
| `ES_USERNAME` | your SSL.com account username |
| `ES_PASSWORD` | your SSL.com account password |
| `ES_CREDENTIAL_ID` | the Credential ID |
| `ES_TOTP_SECRET` | the secret code from step 3 |

That's all. From the next release on, the **Release** workflow signs the app *before* it goes into the installer and the portable zip, then signs the installer, checks both signatures, and the release notes say the files are signed by you. The app's automatic updates keep working unchanged; updated copies are signed too.

If the secrets are wrong, the release stops at the signing step and nothing is published; fix the secret and run **Release** again with *current*.

## Option B: free SignPath Foundation certificate (publisher "SignPath Foundation")

Apply at <https://signpath.org> › Apply. The project already meets its main conditions:

- OSI-approved license (MIT) ✔
- Built only by GitHub Actions on GitHub-hosted runners from the public repository ✔
- Code signing policy page with team roles and privacy statement ✔ (`docs/CODE_SIGNING_POLICY.md`, linked from the README)
- Privacy policy, shown during installation, with an option to turn the network feature off ✔ (`PRIVACY.md`, installer page, menu)
- Uninstaller ✔
- **Two-factor authentication** on GitHub (and on SignPath) — turn it on.

When accepted, in SignPath:
1. Create the project (slug e.g. `NetSpeedMeter`) and connect it to this GitHub repository.
2. Add an artifact configuration: paste `signpath/artifact-configuration.xml` and make it the **default**.
3. Use the `release-signing` signing policy that SignPath sets up, with yourself as approver.
4. Create an API token for a user with *submitter* rights (Users › your CI user › API token).
5. Install the SignPath GitHub App on the repository, if they ask you to.

Then in GitHub › **Settings › Secrets and variables › Actions**:

| Kind | Name | Value |
| --- | --- | --- |
| Secret | `SIGNPATH_API_TOKEN` | the API token |
| Variable | `SIGNPATH_ORGANIZATION_ID` | your SignPath organisation ID (in the SignPath URL) |
| Variable | `SIGNPATH_PROJECT_SLUG` | e.g. `NetSpeedMeter` |
| Variable | `SIGNPATH_SIGNING_POLICY_SLUG` | e.g. `release-signing` |

Approve each signing request in SignPath (you get an email); the workflow waits up to an hour per request. Then update the "Code signing policy" lines in `README.md` (see the comment there).

If both Option A and Option B secrets exist, the workflow uses your own certificate (Option A).

## If an antivirus flags the file

Small new programs are sometimes wrongly flagged ("false positive"), often with generic names like `Wacatac` or `!ml`.
- Microsoft Defender: submit the file as a false positive at <https://www.microsoft.com/wdsi/filesubmission> (choose "Software developer").
- Other vendors have similar forms; you can check the file on VirusTotal to see which ones.
Signing the releases makes false positives much rarer.

## What users can check meanwhile

- Download only from the project's website or its GitHub **Releases** page.
- Compare the file's SHA-256 checksum with `SHA256SUMS.txt` (see `SECURITY.md`).
- The source code and the exact build steps are public; every release links to the GitHub Actions run that built it.
