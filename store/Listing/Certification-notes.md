# TinyPaws · certification notes for owner review
إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon  
Copyright © 2026 Murad Adnan Khayoon.

Native Win32 x64 desktop utility. The MSIX declares runFullTrust because the program uses its own layered, non-activating top-level windows, the Windows notification area, per-monitor DPI, session and display events, and optional desktop window-edge tracking. It runs at the current user's normal integrity level. It does not request administrator privilege, install a service, enable auto-start, add a driver, inject code, read process memory or capture the screen.

The user may opt into foreground exclusions. The app requests a process handle with PROCESS_QUERY_LIMITED_INFORMATION only for the active application to compare its executable file name locally. Geometry and visibility checks use public Win32 and DWM calls. WinEvent hooks are out-of-context. No login, payment, telemetry, network connection or external download is required.

## Steps for a tester

1. Start TinyPaws on a normal Windows desktop, outside a full-screen program. The default orange cat appears above the taskbar. Look for the cat icon in the notification area, including its overflow area.
2. Click the cat, double-click it, then drag it and release. A quick horizontal release produces a short glide. Shake a few times to see dizziness. Reduce motion and Pin constrain interactions.
3. Click the tray icon. Under My pets, select the black cat and add it. Save changes. Place the two awake pets apart on the same surface. Right-click the cat and choose Games, then Play together. A short greeting can replace the chase in a tight space.
4. Choose Settings, Behavior, then Use window edges. Drop the cat above a visible, non-maximized, standard window. Move, minimize or close it. For a jump, keep a second similar window close by with its caption visible. Custom frames and hidden or covered edges can be declined.
5. Turn on Click through and use the tray to turn it off. Hide or pause, then restore. Closing settings keeps the companion active. To terminate the entire process use the notification icon and Exit.

Before any submission, repeat these steps from the actual Store package in a suitable test environment. Include truthful notes about any remaining restrictions and current system compatibility. The validation-only package is unsigned and uses a local placeholder identity. No public release authorization is implied.
