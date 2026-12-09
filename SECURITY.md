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
  Get-FileHash .\NetSpeedMeter-Setup-1.1.0.exe -Algorithm SHA256
  ```
  The result must match the line for that file.
- Releases also carry a GitHub build provenance attestation, which proves which workflow run built each file. With the [GitHub CLI](https://cli.github.com):
  ```sh
  gh attestation verify NetSpeedMeter-Setup-1.1.0.exe --repo jnaeemx/NetSpeedMeter
  ```
- Once code signing is active, right-click the file › **Properties** › **Digital Signatures** shows the signature.
