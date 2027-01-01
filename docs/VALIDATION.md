# Validation notes · v0.5.0-alpha.1 r3

The Windows executable tested in this preview has SHA-256 `FE4ADAD670D34DC29A0F30AFDA592109377CFA5AF7AAD5E7CE07F7B158F36A08`. The portable Windows archive has SHA-256 `EF6DCD99752FF43472D71537BA5DD9AEEA404E3C8A3ECAB52091D7BE7E72C8E1`. These are test results for this binary and environment. They are not guaranteed minimums on other computers.

## Windows measurements

The reference environment was Windows 11 x64, a 2560 × 1600 desktop at 150% scaling and 24 logical processors. The default tabby is 64 logical pixels and 96 physical pixels here. The standalone program submitted its first frame in 123.3 ms in the observed launch. The portable window was detected after 119.6 ms in a separate launch. Neither figure measures the light emitted by the display.

| Scenario | Duration | CPU, system capacity | Working set | Private working set | Private bytes | Updates | Animation signals |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Breathing in sleep | 12.01 s | 0.0000% | 20.34 MiB | 5.61 MiB | 6.27 MiB | 8 | 8 |
| Sitting | 12.01 s | 0.0000% | 20.34 MiB | 5.61 MiB | 6.27 MiB | 38 | 38 |
| Walking | 12.01 s | 0.2222% | 20.30 MiB | 5.58 MiB | 6.21 MiB | 255 | 255 |
| Running | 12.01 s | 0.1571% | 20.27 MiB | 5.58 MiB | 6.21 MiB | 249 | 251 |
| Repeated petting | 12.01 s | 0.0000% | 20.26 MiB | 5.56 MiB | 6.18 MiB | 79 | 240 |
| Settings open | 12.00 s | 0.1247% | 37.58 MiB | 7.94 MiB | 9.41 MiB | 133 | 183 |
| Settings closed | 12.01 s | 0.0596% | 37.59 MiB | 7.94 MiB | 9.41 MiB | 147 | 175 |
| Paused after settings | 12.02 s | 0.0054% | 37.60 MiB | 7.93 MiB | 9.39 MiB | 0 | 0 |
| Hidden after settings | 12.01 s | 0.0054% | 37.55 MiB | 7.88 MiB | 9.30 MiB | 0 | 0 |

CPU is 100 × change in process user and kernel time divided by elapsed wall time and by the logical processor count. A zero in a short interval may be a consequence of counter resolution. Animation signals count the app's timer callbacks. Operating system wakeups were not separately measured. Frame intervals are measured at submission. The walking median was 46.86 ms and p95 was 48.42 ms. A 141.45 ms gap occurred in one run interval.

- Six alternating launches of v0.4 r2 and v0.5 r3 covered 54 intervals. Median private working set while walking fell by 592 KiB to 5.58 MiB. After closing settings the median was 312 KiB higher. The running CPU and interval distributions overlapped, and background load varied substantially.
- The separate group test observed 5.64, 8.36 and 15.26 MiB of private working set with one, two and five pets respectively. Removing all pets left 2.50 MiB in that process. Memory after returning to a single pet depends on earlier activity.
- A single-pet endurance run covered 1,801.48 seconds and 180 measurements. It recorded a weighted 0.0080% CPU, peak sampled private working set of 7.21 MiB, 7,784 image updates, no drawing errors and no process I/O writes in the measurement interval. Sleep was a large part of this autonomous run.
- The first attempt at a separate two-hour paired-pet run was interrupted after 87 measurements. It does not count as a completed run. Extended retest results belong with the [prerelease notes](https://github.com/MURAD135/TinyPaws/releases).
- An offscreen comparison kept the same reference art in all four renderers. Each produced the expected pixels for the 52 movement frames at 96 and 160 px. Copying prebuilt images was fast, but at 96 px it added about 1.83 MiB over compact DIB spans. The comparison used only the software Direct2D DC path. It did not measure desktop composition or GPU power.

## Functional scope

- 208 Windows checks include motion continuity, movement bounds, settings recovery, 128 gate combinations, 320 paired timelines and randomized geometry/state transitions. The separate 83-check Mac model suite overlaps the shared tests. Do not add the two counts as independent coverage.
- The private-desktop tests used real Win32 windows, including a target moving and resizing during the jump, partial and complete obstruction, minimization and destruction. Custom title bars, narrow occluders and mixed physical monitors still need real-world verification.
- The timing of a simulated press and drag was 0.223 ms and 1.471 ms at the application message boundary. This does not measure full input latency.
- Automated checks covered English and Arabic, light and dark appearance, keyboard traversal and UI Automation button names. Twenty captured clients were compared pixel-for-pixel to the settings images prepared for review. Live screen reader testing remains outstanding.
- Display, power and lock messages were also tested synthetically. A foreground window could not be established for two private-desktop checks. Fullscreen games, physical sleep, battery life, GPU memory, discrete-GPU state, energy, lower-spec machines and the effect on game frame times remain unqualified.

## Distribution limits

The Windows executable is unsigned. It ran on the primary Windows test host, but a Windows Sandbox guest blocked the matching file under Application Control, event 3077. This remains an open compatibility limitation. The Store layout uses an explicit placeholder identity and has not been installed or certified. No native macOS build or launch was performed on the Windows host.

## ملخص عربي

اختُبر ملف Windows المحدد أعلاه على مضيف Windows 11. كان متوسط استخدام المعالج خلال نصف ساعة تلقائية 0.0080%، وبلغت أعلى عينة من الذاكرة الخاصة المقيمة 7.21 MiB. تختلف النتيجة عند الجري أو فتح الإعدادات. مُنع التشغيل في ضيف Windows Sandbox بضوابط الأمان الأصلية. لم تُثبت هذه التجربة استهلاك البطارية أو نوم بطاقة الرسوميات أو أداء الألعاب. يتضمن [الإصدار التجريبي](https://github.com/MURAD135/TinyPaws/releases) حالة الفحوص الممتدة.

إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon  
Copyright © 2026 Murad Adnan Khayoon.
