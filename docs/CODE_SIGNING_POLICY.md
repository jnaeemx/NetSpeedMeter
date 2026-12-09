# Code signing policy

Free code signing for Windows releases is provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org) *(applies once the project is accepted into the SignPath Foundation program; until then releases are unsigned)*.

## What is signed

Only files built from this repository's public source code by its GitHub Actions **Release** workflow on GitHub-hosted runners:

- `NetSpeedMeter.exe` (the app, also inside the installer and the portable zip)
- `NetSpeedMeter-Setup.exe` (the installer)

Nothing built elsewhere, and no third-party binaries, are signed with the project's certificate.
The project has no third-party code: it uses only the C runtime and Windows system libraries.

## Team roles

<!-- Add more people here as the team grows. You can add a link to your GitHub profile after your name. -->

| Role | Members | Responsibility |
| --- | --- | --- |
| Committers (authors) | Sk Md Jannatul Naeem (project owner) | May change the source code directly |
| Reviewers | Sk Md Jannatul Naeem (project owner) | Review every pull request from outside contributors before it is merged |
| Approvers | Sk Md Jannatul Naeem (project owner) | Approve each signing request in SignPath |

All members use multi-factor authentication for GitHub and SignPath.

## Release process

1. A maintainer runs the **Release** workflow (see [RELEASING.md](RELEASING.md)).
2. The workflow builds the app from the current commit of `main`, then submits it to SignPath.
3. An approver checks that the signing request comes from the expected workflow run and version, then approves it.
4. The workflow builds the installer around the signed app, submits the installer, and after approval publishes the release with SHA-256 checksums and a build provenance attestation.

## Privacy

The program sends no personal data. Its only network use is checking for and installing updates from this project's own GitHub releases, described in the [privacy policy](../PRIVACY.md). It is shown during installation ("Keep Net Speed Meter up to date automatically", which can be unticked), announced in the portable version's first notification, and can be switched off at any time in the app's menu (Updates).
