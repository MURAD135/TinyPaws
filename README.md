# TinyPaws

**Small, animated companions for the Windows desktop**  
Developed by Murad Adnan Khayoon · تطوير: مراد عدنان خيون

[Windows preview](https://github.com/MURAD135/TinyPaws/releases) · [العربية](docs/README.ar.md) · [Build and test](docs/DEVELOPMENT.md) · [macOS source](macos/README.md)

![Two TinyPaws companions invite each other to play and swap places as the leader](docs/together.gif)

*This animation uses the project's artwork and movement model. It is a simulated preview.*

TinyPaws starts with one orange tabby on the taskbar. Click to pet it, drag to move it, or let it doze while you work. Add a black cat, a corgi, a penguin or a rabbit from the notification area. Each companion has its own movement, name and activity level. The Windows app runs offline without an account or an installer.

## Try v0.5.0-alpha.1 · r4

In r4, a new walk or run command turns a pet back onto its ledge even if it arrives halfway through a turn. The settings panel reuses fonts until its display scale changes.

This is an **unsigned Windows x64 prerelease**. The tested system ran Windows 11. Windows 10 x64 remains unverified. Two required DPI functions rule out builds earlier than version 1607. A Windows Sandbox test blocked this executable under Application Control. Respect your device's security policy if it blocks the app.

1. Download [TinyPaws.exe](https://github.com/MURAD135/TinyPaws/releases/download/v0.5.0-alpha.1/TinyPaws.exe) or the [portable ZIP](https://github.com/MURAD135/TinyPaws/releases/download/v0.5.0-alpha.1/TinyPaws-0.5.0-alpha.1-r4-win-x64.zip). Extract the complete ZIP into a writable folder if you choose the portable version.
2. Exit an older TinyPaws instance from the tray, then open the new executable. The cat appears near the taskbar.
3. Click the tray icon for settings. Right-click the cat or tray icon for commands. Closing settings leaves pets running. Choose **Exit** in the tray menu to quit.

Use [SHA256SUMS.txt](https://github.com/MURAD135/TinyPaws/releases/download/v0.5.0-alpha.1/SHA256SUMS.txt) to compare downloads. A matching digest verifies file integrity. It does not create a trusted publisher signature.

![A sheet showing the orange cat, black cat, corgi, penguin and rabbit in five different activities](docs/family.png)

## Things to try

| Action | What to watch for |
| --- | --- |
| Click or double-click | A quick response to petting or an invitation to play |
| Drag and release | Stop for precision or release during a quick horizontal sweep to glide |
| Shake gently from side to side several times while holding | Brief dizziness and recovery after landing. Adjust sensitivity in **Behavior** |
| **My pets** → add a second companion, then **Games** → **Play together** | Two awake animals greet each other and take turns leading a short chase when there is room |
| **Behavior** → **Use window edges** | Drop a pet just above a visible, non-maximized window. Move, resize or minimize it |
| **Windows** → **Jump to nearby window** | The pet can adjust its jump to small movements of a reachable target |
| **Games** | Pick a ball, yarn, butterfly, feather or laser dot. A solo game ends after 20 seconds |
| **Focus** | Enter up to four executable file names to hide pets while those apps are in front |

A nearby pet, a stable visible edge and enough room matter. Unpin and turn off reduced motion for the full range of play. Window exploration is opt-in. When click-through is enabled, use the tray to switch it off.

![Window and toy simulation rendered by TinyPaws](docs/play.gif)

*Illustrated windows and toys from the animation test, separate from the settings captures below.*

## Settings and privacy

| English | العربية |
| --- | --- |
| ![Behavior in English](docs/screenshots/en-dark-behavior.png) | ![إعدادات الحركة واللعب](docs/screenshots/ar-light-behavior.png) |

Windows stores preferences in `%LOCALAPPDATA%\TinyPaws-05a1`. The portable package stores a separate folder beside the executable. This version leaves older profiles in place. Choose **Ultra Light** for quieter animation. Balanced is the default. An optional 60 Hz target is available on external power.

**Open issue.** In a 600-cycle settings test the process-wide GDI object count increased by two from the warmed baseline and then stayed flat. The strict test failed. [Known issues](docs/KNOWN_ISSUES.md) gives the results and the limits of the separate checks of resources owned by the app.

[Architecture](docs/ARCHITECTURE.md) · [Validation](docs/VALIDATION.md) · [Performance](docs/PERFORMANCE.md) · [Test guide](docs/TESTING.md) · [Security](SECURITY.md) · [Changes](CHANGELOG.md)

## Build from source

Use Visual Studio with the C++ desktop workload, the x64 MSVC toolchain, a Windows SDK and PowerShell 7. Run the following from the source root.

```powershell
.\tools\build.ps1 test
.\tools\build.ps1 app
.\build\TinyPaws.exe
```

The app uses C++20, Win32, WIC and a small layered DIB per pet. Additional artwork uses Windows GDI+ on demand. The separate [Mac source kit](macos/README.md) targets AppKit on Intel and Apple silicon. Its native build has not been tested on a Mac. The [Microsoft Store materials](store/STORE-REVIEW.md) are for packaging review only. The placeholder MSIX is unsigned and should not be installed or submitted.

Created & Developed by Murad Adnan Khayoon · إنشاء وتطوير مراد عدنان خيون  
Copyright © 2026 Murad Adnan Khayoon.
