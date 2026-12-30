# Building TinyPaws

The MSVC build in `tools/build.ps1` is the verified path for v0.3.0-alpha.1 r3. It invokes the compiler through a batch script and checks both its diagnostics and test results. Run the wrapper from PowerShell 7 at the project root.

| Command argument | What it does |
| --- | --- |
| `app` | Builds the x64 Windows executable in `build/` |
| `test` | Builds and runs the logic, motion, gesture and settings checks |
| `inspect` | Prints the executable's imported libraries |
| `analyze` | Runs MSVC static analysis on the main translation unit |
| `art` | Regenerates the tabby atlas, review sheet and icon from the drawing code |
| `atlas` | Checks the built image resource and renders motion previews |

For example, to verify and regenerate the art in a disposable checkout, run the following.

```powershell
New-Item -ItemType Directory -Force -Path alpha30, evidence/a30/panel-review | Out-Null
.\tools\build.ps1 art
.\tools\build.ps1 app
.\tools\build.ps1 test
.\tools\build.ps1 atlas
```

The additional CMake configuration is available for MSVC. It has not been qualified to the same extent as the PowerShell build.

## Code map

- `src/app.cpp` owns Win32 messages, waiting, the tray and pet windows.
- `src/model.hpp`, `gesture.hpp` and `platforms.hpp` implement locomotion, handling and landing.
- `src/render.hpp`, `friends.cpp` and `play.hpp` implement the image cache, companion artwork and toy interactions.
- `src/panel.hpp` and `storage.hpp` manage bilingual settings and recovery from the previous valid settings slot.
- `art/paint.cpp` and `art/rig.hpp` generate the original tabby art. The checked-in PNG and ICO files are build inputs.
- `tests/` includes developer diagnostics. The UI, recovery and power-event fixtures are for isolated test desktops and fresh portable profiles only. The recovery fixture deliberately corrupts a test settings slot. Keep it away from live settings.

## Portable build

After building the app, run `.\tools\stage.ps1 r3` then `.\tools\verify.ps1 r3` in a clean checkout. The staging script requires a new output directory. Local binaries and reports remain untracked. The verification script checks the archive contents, executable identity, hash and size.

Created & Developed by Murad Adnan Khayoon · إنشاء وتطوير مراد عدنان خيون<br>
Copyright © 2026 Murad Adnan Khayoon.
