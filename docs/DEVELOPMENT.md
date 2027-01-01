# Building and testing TinyPaws

## Windows x64

Use PowerShell 7.2 or newer, a recent Windows 11 SDK and Visual Studio with MSVC x64 and Desktop development with C++. The application targets Windows 10 and Windows 11 x64. Some developer tools use newer performance counter structures from a Windows 11 SDK. No additional runtime needs to be installed to use the downloadable executable.

Run commands at the source root. The MSVC wrapper locates the toolchain through vswhere. The default app build uses the committed images. A fresh checkout is recommended for generation and integration work.

```powershell
.\tools\build.ps1 app
.\tools\build.ps1 test
.\tools\build.ps1 inspect
.\tools\build.ps1 mac-core
```

The Windows executable is `build\TinyPaws.exe`. The Mac model test runs common C++ code on Windows. A real Mac build requires the [separate macOS instructions](../macos/README.md). CMake is an alternate developer path. The reference Windows builds used the direct MSVC wrapper.

### Alternate CMake build

The following commands use [the Visual Studio 18 2026 generator](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html) and were exercised with Kitware CMake 4.5.2, the x64 MSVC 19.52 compiler and SDK 10.0.26100.0. CMake 4.2 or newer is needed for this specific generator. No download is performed by the project.

```powershell
cmake -S . -B build-vs -G "Visual Studio 18 2026" -A x64
cmake --build build-vs --config Release --parallel 1
ctest --test-dir build-vs -C Release --no-tests=error --output-on-failure
```

The alternate app is `build-vs\Release\TinyPaws.exe`. The default build includes both test binaries. Build additional diagnostic tools with explicit targets such as `cmake --build build-vs --config Release --parallel 1 --target probe ownership`. The packaged artifact is from the direct MSVC wrapper. Do not expect a Visual Studio project build to have that same hash.

### MSVC script options

| Build argument | Output or check |
| --- | --- |
| `app` | Release executable in build |
| `test` | Physics, behavior, storage, window geometry and gestures |
| `mac-core` | Shared engine and macOS desktop model |
| `art` | Regenerate core.png, tabby.png, the icon and pose sheet from the articulated drawings |
| `export` | Generate the macOS PNG strips, icon set and Store visual assets |
| `atlas` | Check frames, directions and alpha, then render motion reviews |
| `analyze`, `inspect` | Static analysis of the main translation unit and import list of the executable |
| `ownership` | Build an instrumented test for settings fonts, brushes, bitmaps and device contexts. Run separately on a disposable host. |
| `raster`, `cache`, `codec` | Offscreen path sampler, constrained cache replay and compression comparison |

Use a disposable checkout to regenerate assets. These commands write generation outputs.

```powershell
New-Item -ItemType Directory -Force -Path alpha50, evidence/a50/panel-review | Out-Null
.\tools\build.ps1 art
.\tools\build.ps1 app
.\tools\build.ps1 atlas
.\tools\build.ps1 export
```

## Exercise the package

The following single command builds the application, runs logic checks, builds the diagnostic helpers, and creates a separate portable package. It refuses an existing revision and never launches the pet.

```powershell
.\tools\testkit.ps1 -Revision r4
```

The staging directory is `UserTesting\v0.5.0-alpha.1\r4`. Choose a fresh revision number for a new run. Portable archive metadata depends on when files are staged. Compare the executable digest independently of the archive digest. Test a trusted package in a suitable disposable environment. Keep the screen on for ordinary tests and close any active TinyPaws instance. Use the private-desktop fixtures only for software you built or verified. For example, these commands exercise moving edges, play between two animals and the time-series sampler.

```powershell
.\tools\trial.ps1 -Revision r4 -Trial platforms
.\tools\trial.ps1 -Revision r4 -Trial social
.\tools\trial.ps1 -Revision r4 -Trial matrix
```

A standalone launch or portable startup check uses the interactive test session. The `display-off` check requires an already dark physical display. The `ui` fixture reads only its own test application’s client on a private desktop, where it verifies the contrast of the primary button. It refuses an existing portable profile. The separate [test guide](TESTING.md) describes the extended checks. The other integration trials create a private Win32 desktop. The optional display simulation is a separate emulation on an owned test process. It does not wake the device. Never use a simulated run to qualify physical sleep, lid, power or fullscreen behavior. Do not change application control policies if launch is denied.

Use `soak` for a 30-minute run and `duo120` for a two-hour run. Do not splice interrupted samples. Use the same revision and a unique `-Attempt` for a repeat and pass the same attempt to `tools/summarize.ps1`. For two animals add `-Pair` to the summarizer. The comparative tools require the exact earlier local v0.4 r2 package, which is not part of this source distribution. The public validation summary omits private logs, machine paths and preference files.

For the [Store packaging rehearsal](../store/README.md), use a testkit build with matching input hashes. MakePRI and MakeAppx need to be available in the Windows SDK. The default manifest holds an intentionally unregistered test identity. Do not install or submit it. Keep actual account details and signing material outside the repository.

## macOS

Extract the Mac source kit, or use a checkout of this repository with the generated strips present. Run `bash macos/Build.command` on an appropriate Mac. Review the restrictions in [the Mac guide](../macos/README.md). Do not expect a prebuilt .app in the download.

إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon  
Copyright © 2026 Murad Adnan Khayoon.
