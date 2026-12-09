# Code signing policy

Windows releases are signed either with a code-signing certificate issued to the project owner, **Sk Md Jannatul Naeem** (Windows then shows him as the publisher), or with free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org). *Until one of these is set up, releases are unsigned.* Each release's notes say how its files are signed.

## What is signed

Only files built from this repository's public source code by its GitHub Actions **Release** workflow on GitHub-hosted runners:

- `NetSpeedMeter.exe` (the app, also inside the installer and the portable zip)
- `NetSpeedMeter-Setup.exe` (the installer)

Nothing built elsewhere, and no third-party binaries, are signed with the project's certificate.
The program's own code is all in this repository. The only third-party parts in the signed files are the compiler's runtime start-up code (mingw-w64, GCC) in the app and NSIS in the installer, all open source; they are listed with their licenses in [THIRD-PARTY-NOTICES.txt](../THIRD-PARTY-NOTICES.txt).

## Team roles

<!-- Add more people here as the team grows. You can add a link to your GitHub profile after your name. -->

| Role | Members | Responsibility |
| --- | --- | --- |
| Committers (authors) | Sk Md Jannatul Naeem (project owner) | May change the source code directly |
| Reviewers | Sk Md Jannatul Naeem (project owner) | Review every pull request from outside contributors before it is merged |
| Approvers | Sk Md Jannatul Naeem (project owner) | Start each release; approve each signing request in SignPath |

All members use multi-factor authentication for GitHub, SignPath and the certificate provider. Signing credentials are kept only in GitHub's encrypted Actions secrets and are never stored in the repository.

## Release process

1. A maintainer runs the **Release** workflow (see [RELEASING.md](RELEASING.md)).
2. The workflow builds the app from the current commit of `main` and signs it (with SignPath, an approver first checks that the request comes from the expected workflow run and version).
3. The workflow builds the installer and the portable zip around the signed app, signs the installer, and checks both signatures.
4. It publishes the release with SHA-256 checksums and a build provenance attestation.

## Privacy

The program sends no personal data. Its only network use is checking for and installing updates from this project's own GitHub releases, described in the [privacy policy](../PRIVACY.md). It is shown during installation ("Keep Net Speed Meter up to date automatically", which can be unticked), announced in the portable version's first notification, and can be switched off at any time in the app's menu (Updates).
