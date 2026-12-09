# Contributing

Thanks for helping improve Net Speed Meter!

## Reporting a bug or asking for a feature

Open an [issue](../../issues/new/choose). For bugs, please include your Windows version, the app version (right-click › About), and what you expected to happen.

## Changing the code

1. Fork the repository and create a branch.
2. Make your change. Keep the app small and dependency-free: plain C and the Win32 API only.
3. Build and test it:
   ```sh
   bash scripts/build.sh
   cc -std=c11 -DNSM_PARSE_ONLY -Isrc tests/test_update.c src/update.c -o test_update && ./test_update
   ```
   Then try `dist/NetSpeedMeter-Setup-*.exe` on Windows. Every pull request is also built by GitHub Actions; the result can be downloaded from the run's **Artifacts**.
4. Add a line to the top section of `CHANGELOG.md`.
5. Open a pull request describing what changed and why.

Every pull request from someone outside the core team is reviewed by a team member before it is merged (this is also part of the [code signing policy](docs/CODE_SIGNING_POLICY.md)).

## Style

- C11, 4-space indents, `CamelCase` for functions, `g_` prefix for globals.
- Wide (`wchar_t`) Win32 APIs only.
- No new third-party libraries or network connections without discussion first; any new network use must be described in [PRIVACY.md](PRIVACY.md) and be possible to switch off.

By contributing you agree that your contribution is licensed under the [MIT License](LICENSE).
