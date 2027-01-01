# TinyPaws release notes

## v0.5.0-alpha.1 · revision 4

January 2027 · unsigned Windows x64 prerelease

- Fixed a lost walk or run command during the first half of an edge turn. Both movement modes now head inward on a single request. A ledge with no room still keeps the animal seated.
- Reused settings fonts across pages and moved their final cleanup until after child controls are gone. The app returns the drawing brush and color after each button.
- Added shared motion checks across the five species and a separate test of settings resource lifetimes. Two optional CMake targets reproduce simulated-day checks and measure stock Win32 controls without loading TinyPaws.
- Updated standalone and portable instructions. The Windows and Mac model tests and the Store rehearsal refer to this revision.
- **Open** · The strict GDI count test after repeated settings cycles failed. [Read the limits and recovery steps](docs/KNOWN_ISSUES.md).

## v0.5.0-alpha.1 · revision 3

January 2027 preview, built from the December 2026 Windows candidate. This public source update includes the changes made since v0.3.

- The feet follow distance traveled. New poses cover settling, approaching an edge, grooming, curling up and inviting a companion to play.
- Two pets can greet, chase and take turns leading. Picking one up stops the interaction. A third pet can interrupt it.
- Window landings respond to movement and resizing. If a target disappears or moves out of reach, the jump is abandoned.
- Behavior settings control automatic play, window edges, exploration, release momentum and shake sensitivity.
- Focus settings can hide pets while selected apps are in front and can reduce contact with the pointer.
- A smaller set of embedded animation frames works with a bounded cache for additional artwork. Motion timers stop while hidden or paused on the tested desktop.
- A separate macOS source preview and a Microsoft Store validation layout are included. Neither is a signed distribution.

Earlier settings are left in place. The previous public source remains available in the Git history.

إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon  
Copyright © 2026 Murad Adnan Khayoon.
