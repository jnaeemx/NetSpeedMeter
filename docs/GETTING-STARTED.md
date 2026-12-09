# Putting Net Speed Meter on GitHub (first time only)

> **Status:** steps 1–4 are done. The project lives at <https://github.com/jnaeemx/NetSpeedMeter>.
> Still to do once: [protect the main branch](#protect-the-main-branch), set GitHub Pages' source to **GitHub Actions** (see [SEO.md](SEO.md)), turn on two-factor authentication, and set the social preview image.

This takes about 15 minutes. You need a free GitHub account.

## 1. Create the repository

1. Sign in at <https://github.com>. Turn on **two-factor authentication** now (Settings › Password and authentication). SignPath requires it later, and it protects your project.
2. Click **+ › New repository**.
   - Name: `NetSpeedMeter`
   - Visibility: **Public** (needed for open source, free signing and free build minutes)
   - Do **not** add a README, license or .gitignore (they are already in this folder).
3. Click **Create repository**.

## 2. Upload the files

**Easiest, in the browser:** on the new empty repository page, click **uploading an existing file**, then drag **everything inside** the `NetSpeedMeter` folder (including the `.github` folder) into the page. Click **Commit changes**.

> On Windows, if you can't see the `.github` folder, turn on View › Show › Hidden items in File Explorer. It must be uploaded, or the automatic builds won't exist.

**Or with GitHub Desktop / git:**
```sh
cd NetSpeedMeter
git init -b main
git add .
git commit -m "Net Speed Meter 1.1.0"
git remote add origin https://github.com/jnaeemx/NetSpeedMeter.git
git push -u origin main
```

## 3. Check the automatic build

Open the **Actions** tab. A **Build** run starts by itself; after about a minute it should show a green ✓.
(If Actions asks to be enabled, click the green button to enable it.)

## 4. Publish the first release

**Actions › Release › Run workflow › Run workflow.**
After about 2 minutes, **Releases** (right side of the repository page) shows **Net Speed Meter 1.1.0** with the installer, the portable zip and checksums.

Share this link with users: `https://github.com/jnaeemx/NetSpeedMeter/releases/latest`

## 5. Personalise

- Your name (Sk Md Jannatul Naeem) is already set as the developer in the app, installer, license and docs.
  Optionally add a link to your GitHub profile next to your name in `docs/CODE_SIGNING_POLICY.md`.
- Add a screenshot of the widget as `docs/screenshot.png` and show it in `README.md`.
- Repository page › ⚙ next to **About**: add a description ("Tiny download/upload speed meter for Windows") and topics (`windows`, `network-monitor`, `speed-meter`).

## 6. Remove the "Windows protected your PC" warning

Follow [WINDOWS-WARNINGS.md](WINDOWS-WARNINGS.md): apply to SignPath Foundation for free signing, then add one secret and three variables. The release workflow does the rest.

## 7. From now on

Every update: change the code → raise `VERSION` → add notes to `CHANGELOG.md` → **Actions › Release › Run workflow**. Full guide: [RELEASING.md](RELEASING.md).

## Protect the main branch

GitHub shows "Your main branch isn't protected" until you add a rule. The rule below stops anyone (including you, by accident) from deleting `main` or force-pushing over its history. Normal pushes and releases keep working.

**Quickest: import the ready-made rule**
1. On GitHub, open `.github/rulesets/protect-main.json` in this repository and click **Download raw file** (the ⤓ icon).
2. Go to **Settings › Rules › Rulesets › New ruleset ▾ › Import a ruleset** and choose the downloaded file.
3. Check that it says *Enforcement: Active*, target *Default branch*, rules *Restrict deletions* and *Block force pushes*. Click **Create**.

**Or by hand:** Settings › Rules › Rulesets › **New ruleset › New branch ruleset** › Name: `Protect main` › Enforcement status: **Active** › Target branches: **Add target › Include default branch** › leave **Restrict deletions** and **Block force pushes** ticked › **Create**.

**Optional, once other people contribute:** import `.github/rulesets/require-build.json` too. It requires the *Build and test* check to pass before anything is merged into `main`. Repository admins (you) and the Release workflow (GitHub Actions, which commits the new version number) can still push directly. Others, and tools such as Claude, then need to open a pull request.
