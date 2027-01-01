# TinyPaws preview security and privacy

The Windows application runs as a normal user. It does not require an account, advertising SDK, usage telemetry, internet connectivity, elevated privileges or a background service. Its graphics come from bundled assets. The test helpers and development scripts do not ship inside the Windows executable.

- Pets use their own mouse events, pointer coordinates and Windows notifications. Optional edge detection uses window geometry and visibility. The application does not capture the screen, record keystrokes, read document contents, inject code or read another process's memory.
- If application exclusions are configured, the app uses a limited query of the foreground executable's path for local file-name matching. Protected processes may prevent a match. Programs with identical executable names share the rule.
- Windows settings, pet names and entered executable names stay in two rotating local files. These preferences are unencrypted and the previous file can retain an older choice. Do not enter sensitive information. File layout and bounds checks are intended for recovery from corruption.
- The Windows standalone profile is in `%LOCALAPPDATA%\TinyPaws-05a1`. The portable ZIP uses its own TinyPaws-05a1 folder. Quit before moving a profile. Earlier versions have separate folders.
- The macOS experiment uses local preferences. It has not been qualified on a Mac. The Windows Store review material includes a [draft policy](store/Listing/privacy.html).

## Isolated test fixtures

The Windows download includes the pet and its assets. The separate development tools create disposable profiles. The UI test checks a private desktop, a non-null window handle and the process and thread identities before reading the client pixels of its own test window. Test captures contain dummy names and example application names. They are saved locally in the test directory. These readers are compiled as separate test programs.

## Release status

This is an unsigned alpha. Windows Application Control denied execution in a clean Sandbox test. Do not disable security settings, install a test root or add exclusions to work around a block. The separately provided validation MSIX uses an intentionally invalid distribution identity. It is for inspection only.

The downloadable Windows app uses a statically linked MSVC runtime and Windows components. No separate third-party runtime DLL is included. The development tools may require their own licenses. This update does not grant a new license or transfer any rights.

When describing a problem, include the revision, Windows version, selected settings and steps to reproduce using an empty document or a harmless test window. Avoid personal paths, application lists, screenshots of other programs or your preference files. Do not post sensitive security details publicly.

إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon  
Copyright © 2026 Murad Adnan Khayoon.
