# Known issues · v0.5.0-alpha.1 r4

This is a Windows x64 prerelease. Its measured results apply to the identified build. It is not certified for a store.

- **Policy and signing.** The executable is unsigned. A Windows 11 host ran it successfully. In a separate Windows Sandbox guest, Application Control rejected the same file, with Code Integrity events 3077 and 3033. Do not change protections or install a certificate to work around this.
- **Settings resources.** The extended process-wide GDI test failed. The count went from 57 after warm-up to 59 after 200 closes and remained 59 at 400 and 600. The reference version also exhibited a two-object difference. The app’s own instrumented test released the resources it recorded. The exact cause of the process-wide difference remains unresolved. It is not evidence of a known growth rate per window. [Details](PERFORMANCE.md).
- **Animation.** Most walking and running intervals were short, but visible gaps can occur on turns or transitions. A performance mode is a target. A frame can be skipped when the pixels and position do not change. Cold preparation of a new pose, CPU load or scheduling can also affect timing. GPU activity, hardware battery consumption and games still need physical testing.
- **Desktop integration.** Each species can appear once. Window play is optional. Custom frames, very narrow occlusion, differently scaled monitors and taskbar auto-hide need more testing. A foreground rule uses the active executable name. Protected applications may prevent a match. Two foreground tests were blocked by the isolated desktop.
- **Accessibility and compatibility.** Automated keyboard and UI Automation checks do not establish screen reader usability. Windows 10, low-memory PCs and real sleep, hibernation and lock transitions need further testing.
- **Platforms.** The [Mac source kit](../macos/README.md) uses a menu bar and has no verified native build. Windows-style external window perching, app exclusions and the full gallery are not in the Mac preview. The [Store review kit](../store/STORE-REVIEW.md) contains an unsigned validation-only MSIX. Do not install or submit it. No publisher identity or store certification is included.

## Windows version boundaries

The executable imports [GetDpiForWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdpiforwindow) and [AdjustWindowRectExForDpi](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-adjustwindowrectexfordpi) directly. These functions require at least Windows 10 version 1607. This is a lower bound from the imports, not a confirmed minimum supported OS. The manifest prefers [Per-Monitor V2](https://learn.microsoft.com/en-us/windows/win32/hidpi/high-dpi-desktop-application-development-on-windows) with a Per-Monitor fallback. The [high-resolution timer option](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw) is available from Windows 10 version 1803. A standard timer remains in use if creation fails. The separate Store rehearsal declares a minimum build of 17763. No Windows 10 system was run as part of these tests.

## Rollback

Exit from the system tray. Launch the previous copy in its separate directory. Standalone 0.5 reviews share their settings. For a clean comparison, use a fresh portable ZIP directory and keep portable.mode with its executable. Avoid deleting installed preferences or copying one profile format over another.

## ملخص التجربة

شغّل ملف Windows المستقل أو استخرج ZIP المحمول كاملًا. ما زال فحص GDI للفتح المتكرر غير ناجح. إذا منع Windows التشغيل فاترك الحماية مفعّلة. حزمة المتجر للفحص، ونسخة Mac شيفرة مصدرية. للرجوع اختر «خروج» ثم شغّل النسخة السابقة من مجلدها. [الدليل العربي](README.ar.md) و[نتائج التجربة](VALIDATION.md).

إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon
<br>Copyright © 2026 Murad Adnan Khayoon.
