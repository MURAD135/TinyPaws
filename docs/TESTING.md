# Trying and testing TinyPaws v0.5.0-alpha.1 · r4

[Windows and Mac builds](DEVELOPMENT.md) · [Measured results](PERFORMANCE.md) · [Current limits](KNOWN_ISSUES.md) · [الدليل العربي](README.ar.md)

## Start with one cat

1. Close any earlier copy using **Exit** in its notification-area menu. Extract the whole Windows portable ZIP to a fresh writable directory. Compare the archive and its EXE with the [release checksums](https://github.com/MURAD135/TinyPaws/releases/download/v0.5.0-alpha.1/SHA256SUMS.txt).
2. Open TinyPaws.exe. The default cat should start above the taskbar. Click it once, double-click, drag, stop before releasing, and try releasing with a little sideways motion. With reduced motion off, shake from side to side several times while holding it, then let go. It should recover on its own.
3. Ask it to run as it begins turning at the left and right limits. It should move inward if space permits. During an ordinary autonomous turn it can choose a slower walk.
4. Turn on window edges under **Behavior**. Use two ordinary, visible, overlapping windows with blank content. Move the landing window a little during a jump. Test resizing, covering, minimizing and closing it. The pet should not remain on a missing support.
5. Add a companion. When both are awake and unpinned, with space on the same surface, try **Games → Play together**. Interrupt it by dragging one pet. Try the five individual toys, then use Hide and Pause from the tray. Click-through can always be turned off from the tray.
6. Check all five settings pages in both languages and both color themes. Use Tab, Shift+Tab, Escape, save and cancel. Check the caption on each primary button as well as the rest of the page, including About.

If security policy rejects the application, leave the protection enabled. Record the message and stop the launch attempt. To roll back, exit this copy and use an earlier copy in its original folder. Portable copies keep local preferences next to the executable. Standalone 0.5 previews share a profile, so use a separate portable directory when comparing revisions.

## Developer checks

Work from a clean checkout in a suitable isolated environment. Use the [build guide](DEVELOPMENT.md) first. These tests do not require a network connection.

```powershell
.\tools\build.ps1 test
.\tools\build.ps1 mac-core
.\tools\build.ps1 ownership
.\build\ownership.exe
```

The ownership test runs the actual settings and drawing headers in a separate process. It checks acquisition and release of fonts, brushes, bitmaps and memory device contexts. It checks WM_GETFONT on live controls and keeps its own desktop alive until the child exits. It is a separate test from counting all GDI objects in the packaged app.

To test a package, create the test kit first. Use a new revision number in a directory that already has an r4. For a clean checkout only, one possible sequence is below.

```powershell
.\tools\testkit.ps1 -Revision r4
.\tools\trial.ps1 r4 ui
.\tools\trial.ps1 r4 platforms
.\tools\trial.ps1 r4 social
.\tools\trial.ps1 r4 games
.\tools\trial.ps1 r4 group
.\tools\trial.ps1 r4 matrix
```

Run only one TinyPaws instance at a time. The UI reader refuses a pre-existing test profile. All client captures are of the settings window owned by that isolated process. No global screenshots or real user settings are needed. The power fixtures may send simulated notifications to their own test process. Their measurements cannot establish physical display, battery or GPU behavior.

The extended follow-up compares two specific portable packages with known digests. Its panel test warms up, opens and closes settings another 200 times, checks that the extra gallery surfaces are gone, waits, and rejects an increase in GDI or USER objects. The motion test brackets each session with 30 seconds without the app. It checks two one-minute command streams, including edges and state transitions. Record all outcomes, including an exit code of 1 when the original retention check fails. Earlier packages are not included in this source kit. Do not point comparison tests at an unrelated binary.

Use separate folders for interrupted and repeated endurance tests. Do not join rows from multiple runs. A 30-minute run requires 1,800 seconds and 179 observations. A two-hour run requires 7,200 seconds and 719 observations. Both require a maximum 20-second sampling gap, valid process identity, progress, no rendering errors and orderly termination. Modes `soak` and `duo120` use these durations. Add `-Pair` to the summarizer for `duo120`.

## Optional, isolated diagnostics

The model harness uses C++ only. With [CMake configured](DEVELOPMENT.md) it can run four virtual days, or nine sets of four with `--extended`. The assertions cover supported coordinates, animation indices, timer progression, frozen scenes and valid ownership of games. It prints state observations and scripted actions. Counts include repeated poses. This is a simulated clock.

```powershell
cmake --build build-vs --config Release --parallel 1 --target long-play
.\build-vs\Release\long-play.exe --extended
```

The separate [Win32 control](../tests/reference.cpp) uses stock windows with no TinyPaws code. It runs on its own private desktop. Build it with the CMake target `reference`. Run each case from a **new empty directory** on a suitable test system. Use one numeric argument per process. An existing stock.csv prevents reuse.

| Argument | Behavior |
|---|---|
| 0 | Button only |
| 1 | Text fields, keyboard focus stays on the button |
| 2 | Focus the first edit then return to the button before the wait |
| 3 | Keep focus on the edit until close |
| 4 | Return focus to the button immediately before close |

Use order 0 through 4 and then 4 through 0. Each valid process produces 239 rows. Compare the last `rest` sample at 0, 200, 400 and 600 closes. The four later `extra` observations provide context. Exit status describes correct fixture operation. A positive object delta is still a failed balance check. This control cannot replace the measurements of the actual executable.

## What feedback helps

Describe the build, display scale, selected pets, behavior and steps that reproduce a problem. Comments on character appeal, natural movement, size, responsiveness, settings, overall usefulness and quiet operation are valuable. Keep private data out of any screenshots or descriptions.

إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon
<br>Copyright © 2026 Murad Adnan Khayoon.
