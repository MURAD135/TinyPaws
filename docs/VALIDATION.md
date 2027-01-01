# TinyPaws v0.5.0-alpha.1 · r4 validation

[Windows downloads](https://github.com/MURAD135/TinyPaws/releases/tag/v0.5.0-alpha.1) · [Performance](PERFORMANCE.md) · [Reproduction guide](TESTING.md) · [Open issues](KNOWN_ISSUES.md) · [العربية](README.ar.md)

**1 January 2027** · Unsigned Windows x64 preview. A strict GDI check failed. A clean guest policy blocked launch. No Store certification or Mac release is claimed.

## Which bytes were tested?

| Product | SHA-256 |
|---|---|
| TinyPaws.exe | `98F3E7D82D98347513AB94D98672259FE02BCCC1D400AD825F53A797B8550E54` |
| Portable Windows ZIP | `1EFDBE851425439590E0FA8C6A4D6AC84E8114C41CABF558FAFC83CD33CFB35E` |
| Mac source ZIP | `4E4BDFBAE216A650979D0B4C8BB393F52A553ECE5506310BA15B71E7EF4755BA` |
| Store preparation ZIP | `5AE1274FE487018FD0419EDDDFCA004A501A7F7F7E1FB28A4DA4B6909614287A` |

Windows 11 Pro x64 build 26300, 24 logical processors, 2560 × 1600 desktop and 144 DPI. The Windows app was compiled with the MSVC build script. For package trials the executable was unpacked from the portable ZIP and compared with the standalone file. New trial folders kept user settings intact. MSVC and Clang analysis of the Windows sources also ran. The results below keep model, isolated process and physical observations separate.

The [alternate CMake build](DEVELOPMENT.md) used CMake 4.5.2, Visual Studio 18 2026, MSVC 19.52 and SDK 10.0.26100.0. The first parallel attempt stalled before compilation in a restricted process environment and was stopped. A single-worker build and a two-worker retry outside that restriction produced the same alternative app hash. A final single-worker build with the optional diagnostics compiled 20 targets and passed both CTest suites. The CMake app has different code bytes from the distributed build. Its Windows resources, metadata, hardening flags and imported DLL list match. Only the direct MSVC application is a release download.

One art exporter differed between CMake runs. Both generated exactly 177 PNGs, each byte-identical to its counterpart in the source tree. The exporter is a development tool.

## Behavior and interaction

| Check | Observed result |
|---|---|
| Windows logic | 214 passing checks, including settings, physics, edge geometry, gestures, behavior, social play and state transitions. |
| Edge-turn regression | Under r3, a repeated command led to a sit in 1,680 of 3,080 cases. The same diagnostic under r4 recorded zero. A second set changes gaits mid-turn. The tests cover both edges, five species and seven sizes. They also cover unprompted turns, a ledge as narrow as the pet and blocked commands. |
| Application during a turn | In a private Windows fixture the earlier executable sat at both ends. In r4 a single request moved the pet from x=1643 to 1625 on the right and from 0 to 17 on the left by the checks at 311 and 314 ms. This is an observation window, not a latency estimate. |
| Moving windows | Win32 fixtures exercised landing, partial and complete occlusion, reattachment after reveal, resizing, minimizing, disappearing support, redirection in flight and abandonment of a target that moved out of reach. |
| Companions | Two real pet windows greeted each other and chased in the fixture. The measured sequence lasted 10.83 s with at least 100 px between origins. Repeated invitations, cancellation, pause, pinning, sleeping, reduced motion and removal were checked. |
| Toys and gestures | Ball, yarn, butterfly, feather and laser showed contacts. The fixture checked interruption and automatic timeout. Separate tests exercised click, double-click, drag, throw, shake, recovery and reduced motion. Motion uses the distance actually traveled. The results cannot score the subjective quality of a gait. |
| Scale and artwork | Tested the sequence 1 → 2 → 5 → 1 → 0 → 1 pets. The export test checked 1,435 pet frames in 145 strips and 60 toy frames. The two animated examples in the README are simulations rendered with project artwork. |
| Endurance | The portable build completed 180 samples over 1801.5748 seconds with one pet and 720 over 7206.2293 seconds with two, with no reported draw errors. The paired run recorded 6 greetings and 6 chases. |

The private desktop is a desktop object on the Windows host. Test input was sent to applications started for the test. During motion trials the real display was off. The harness could issue one display-on notification to its own test child. It did not turn on the hardware. The private desktop is **not** a clean guest operating system.

### Simulated time

The optional [model stress test](../tests/long_play.cpp) advances a virtual clock through individual deadlines and a deterministic mix of input. It uses the portable model through the macOS C++ adapter. Thirty-six separate simulated 24-hour scenarios covered one, two and five pets plus a changing roster. The mixed cases contained 281,222 scripted events, including 6,474 changes of virtual screen during dragging. All 176,182,167 per-pet state inspections respected the tested geometry, frame, ownership and numeric invariants. The first four sessions matched under a debug build with runtime checks. The full sequence reproduced from the Mac source kit headers and the CMake source build. These are logical checks. They cannot establish actual 24-hour endurance, frame rates, memory behavior or AppKit compatibility.

## Settings, recovery and access

- The UI fixture covered five pages in English and Arabic, left-to-right and right-to-left, in dark and light modes. Three independent runs produced 20 client images each at 144 DPI. The 20 first-run images were inspected. Visible content outside the animated preview matched the r3 reference pixel for pixel. A different in-process test compared 56 cases at 96 and 144 DPI, with small differences at focused field corners. This is simulated scale coverage.
- The first printing-based test could accept an empty button in a light theme. We preserved its failure. Standard window printing missed button content in 16 of 200 observations. A different printing option could pass a button check while omitting nearby text. The separate test reader now checks ownership and visibility before reading the isolated client, measures both fill and text and compares the complete static area. It passed 200 button observations and 180 consecutive region comparisons. This change affected the test only. No screen capture code was added to the application.
- Two checks of the main settings page each found 18 named visible UI Automation elements, 15 focusable elements and 15 tab stops. Focus settings had seven tab stops. Tab navigation, cancel, Escape, Arabic and English names, draft cancellation and repeated open/close were exercised. Real screen readers and physical mixed-DPI behavior remain unverified.
- Launching a second instance opened the existing settings. After corrupting the newest disposable settings file, the app read the previous size value of 96 instead of 97. A new save survived another restart.
- **Strict whole-process GDI test failed.** Two trials at 200 cycles increased by two objects. After the warm-up of a longer trial the observed counts were 57, 59, 59 and 59 at 0, 200, 400 and 600. An independent source test found zero outstanding owned resources and zero stale control-font references after the fix, down from 360 stale references. The failed process counter remains open. The short panel checks do not supersede it.
- Stock Windows control windows reproduced the same two-object difference in ten independent processes from five cases in both running orders, including a button without an edit field. All ten measurements remained level from 200 to 600 closes, including an extra 30-second reading. Earlier controls with a slower window lifetime showed no increase. The faster fixture also kept one other static window alive. These factors were not isolated from each other. No surviving edit caret was observed. There is no basis to subtract the control delta from the app or attribute it conclusively to Windows.

## Startup, isolation and limits

On the host the standalone process reached its first frame submission in 108.996 ms and the shell accepted its tray icon. A portable launch stopped rendering as the physical display was off. Five further isolated starts without display simulation reached a median first submission of 87.482 ms. These measurements cannot establish when a user saw the first frame. A simulated battery notification lowered activity. Simulated display-off and pause stopped painting and animation signals. Two foreground scenarios returned **BLOCK** because the isolated full-screen window and the excluded-application fixture could not obtain foreground status.

Windows Sandbox build 26100 received a read-only test input and a separate output location. Network, clipboard, camera, microphone, printer and virtual GPU redirection were disabled. The file hashes matched. Application Control denied startup, with Code Integrity events 3077 and 3033 referencing the product. The security policy stayed in place. See [Microsoft's event explanations](https://learn.microsoft.com/en-us/windows/security/application-security/application-control/app-control-for-business/operations/event-id-explanations).

No verified results for Windows 10, 4 GiB machines, protected fullscreen games, physical battery drain, GPU power state, physical suspend or hibernate, game frame time, all multi-monitor combinations or long beta and stable endurance. Process or timer counts alone cannot establish these properties.

## Platform preparation

- **Microsoft Store.** A separate draft kit contains a validation-only MSIX with placeholder identity. The unpacked EXE matched the Windows release. Checks covered 20 entries, 18 block-map files, 87 blocks, 15 images and two localized resource values. The screenshots came from the portable Windows app. No install, Partner Center submission, distribution signing or certification took place. See the [review guide](../store/STORE-REVIEW.md).
- **macOS.** Source only. The archive contains 178 checked files plus its manifest. Shared C++ tests passed 89 checks after extraction on Windows. They overlap the Windows model checks. The shell script was syntax checked. AppKit compilation, application startup, input across Spaces, performance, VoiceOver and notarization still require a Mac. See [how to build](../macos/README.md).

## طريقة تشغيل وتجربة البرنامج

نسخة Windows تجريبية غير موقّعة. استخرج الحزمة المحمولة وشغّل TinyPaws.exe، ثم اختر «السلوك» لتجربة حواف النوافذ والرج. فشل فحص GDI طويل التكرار بفرق كائنين، ومنعت سياسة الضيف تشغيل الملف. إذا منع النظام التشغيل فاترك الحماية مفعلة. للرجوع اختر «خروج» من الأيقونة وشغّل الإصدار السابق من مجلده الأصلي.

إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon
<br>Copyright © 2026 Murad Adnan Khayoon.
