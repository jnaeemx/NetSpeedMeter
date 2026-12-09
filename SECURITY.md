# Security policy

## Supported versions

Only the [latest release](../../releases/latest) receives fixes.

## Reporting a vulnerability

Please do **not** open a public issue for security problems.
Use GitHub's private reporting instead: **Security › Report a vulnerability** on this repository's page.
We aim to reply within 7 days.

## Checking that a download is genuine

- Download only from this repository's **Releases** page.
- Each release has a `SHA256SUMS.txt`. In PowerShell:
  ```powershell
  Get-FileHash .\NetSpeedMeter-Setup.exe -Algorithm SHA256
  ```
  The result must match the line for that file.
- Releases also carry a GitHub build provenance attestation, which proves which workflow run built each file. With the [GitHub CLI](https://cli.github.com):
  ```sh
  gh attestation verify NetSpeedMeter-Setup.exe --repo jnaeemx/NetSpeedMeter
  ```
- Once code signing is active, right-click the file › **Properties** › **Digital Signatures** shows the signature.

## Updates

The app updates itself only from this repository's GitHub releases. Before installing, it checks the downloaded file's SHA-256 against the release's `SHA256SUMS.txt` and checks that the file is "Net Speed Meter" with exactly the expected version number. If anything does not match, nothing is installed. Protect the release process: keep two-factor authentication on for everyone with write access.
