# Distributing C64Wizard

This note covers what to check before you hand C64Wizard to other people: what the app
contains, why it ships without Commodore ROMs, and the packaging script (signing,
notarization, DMG). It is not legal advice.

## What the app contains

- **C64Wizard's code** is based on C64 Studio by Georg Rottensteiner (MIT License, see
  `LICENSE`).
- **Qt** comes from Homebrew and is LGPL. `macdeployqt` copies the Qt frameworks into the app
  as separate, replaceable frameworks, which is the usual way to meet the LGPL. Ship Qt's
  license texts with the app, and say where Qt's source can be found.
- **No Commodore ROMs.** Neither the repository nor the app contains a ROM. Every machine's
  character ROM (the C64's included) is read at run time from the VICE the user has
  installed (`share/vice/C64/chargen-901225-01.bin` and the other machines' folders). A C64
  character ROM file can also be chosen in Preferences > General. Without either, new charsets
  start empty, the C64 font isn't offered, and Load ROM Charset says what is missing.

## Why no ROMs

The Commodore 8-bit ROMs are still under copyright, and who holds it depends on whom you ask:

- **Cloanto**, which sells *C64 Forever*, says the CBM 8-bit system ROMs are copyrighted
  works owned by Amiga Corporation and may only be used or distributed under license.
  Sources: <https://www.c64forever.com/kb/13-122>, <https://cloanto.com/kb/13-122>.
- **Debian** says the copyright on VICE's ROM images belongs to Tulip and that
  redistribution is not permitted, so Debian ships VICE without its ROMs.
  Source: <https://sources.debian.org/src/vice/3.7.1%2Bdfsg1-2/debian/README.ROMs>.
- **The MEGA65's Open ROMs** are a clean-room KERNAL/BASIC rewrite without a character set.
  Source: <https://github.com/MEGA65/open-roms/>.

Reading the ROMs from the user's own VICE avoids the question. Keep it that way: don't add
ROM files to the repository or the app's resources.

## Packaging: `scripts/package-macos.sh`

```bash
scripts/package-macos.sh                 # build-release/ and dist/C64Wizard-<version>.dmg
```

What it does:

1. It configures a Release build and builds the app.
2. It copies the app to `dist/stage` and runs `macdeployqt`. It then drops the Homebrew Qt
   plugins C64Wizard doesn't use (SVG and PDF images, the virtual keyboard), along with any
   frameworks only those plugins needed. Finally it checks that no library is loaded from
   outside the app.
3. It signs the app:
   - **ad hoc** (`-`) by default. An ad-hoc app runs on the Mac that built it. Elsewhere,
     Gatekeeper blocks it unless the user allows it in System Settings > Privacy & Security.
   - with your **Developer ID** when `C64W_CODESIGN_IDENTITY` is set (for example
     `"Developer ID Application: Your Name (TEAMID)"`), using the hardened runtime and a
     secure timestamp.
4. It makes the DMG (the app plus an Applications link) and signs it with the same identity.
5. It notarizes and staples the DMG, but only with a Developer ID **and** notary
   credentials in the environment:
   - `C64W_NOTARY_PROFILE`: a keychain profile made once with
     `xcrun notarytool store-credentials`; or
   - `C64W_APPLE_ID`, `C64W_TEAM_ID` and `C64W_APP_PASSWORD` (an app-specific password).

   Without them it says the DMG isn't notarized and stops there. Nothing is uploaded.

The script never asks for credentials and never stores them.

I checked the ad-hoc path on this Mac (Qt 6.12.1 from Homebrew):
- the DMG was built (about 39 MB; the app is about 82 MB);
- it mounts read-only;
- `codesign --verify --deep --strict` passes;
- the app started from the mounted DMG and loaded Qt only from inside itself.

The Developer ID and notarization steps have not been run: they need your certificate and
Apple account.

## Before a release

- [ ] Set the version in `CMakeLists.txt` (`project(... VERSION x.y.z)`).
- [ ] Get a Developer ID Application certificate. Set `C64W_CODESIGN_IDENTITY` and a notary
      profile, then run the script.
- [ ] Ship the license texts: C64Wizard/C64 Studio (MIT) and Qt (LGPL).
- [ ] Try the DMG on a Mac that has never seen the app. Check that Gatekeeper accepts it,
      and test with and without VICE installed.
