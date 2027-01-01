# Windows performance · TinyPaws v0.5.0-alpha.1 r4

[Validation](VALIDATION.md) · [Test guide](TESTING.md) · [Known issues](KNOWN_ISSUES.md)

## What the measurements include

The test executable is 4,472,832 bytes and the portable Windows ZIP is 4,294,772 bytes. The program is 522.5 KiB smaller than the 0.4 r2 reference. Its SHA-256 is `98F3E7D82D98347513AB94D98672259FE02BCCC1D400AD825F53A797B8550E54`. The ZIP digest is `1EFDBE851425439590E0FA8C6A4D6AC84E8114C41CABF558FAFC83CD33CFB35E`. The source and review kits are separate downloads.

The test machine ran Windows 11 Pro x64 on an Intel Core Ultra 9 275HX with 24 logical processors. The desktop was 2560 × 1600 at 144 DPI. The default 64 logical pixels correspond to 96 physical pixels here. The balanced mode was used unless otherwise indicated. The display was physically off for the short private-desktop tests. A simulated display-on notification was sent to the owned child at the beginning of a test when needed. The machine was on external power.

- CPU % is 100 × the change in process kernel and user CPU seconds divided by elapsed wall time and by 24. Core % is the single-core equivalent. Short samples can round down to zero. Long averages are weighted by duration. Host % is total machine activity, including unrelated processes.
- Memory is in MiB. WS includes shared pages, PWS is the private working set and Private Bytes measures private commitment. Samples use process counters. Peaks between samples may be missed.
- I/O uses process transfer counters. It does not identify physical disk sectors. The test reader stores the results. The product writes preferences on changes. Animation signals are the app’s timer callbacks. System wakeups were not independently traced.
- An interval is the gap between two updates submitted by the application. The program can avoid re-presenting an identical image. DWM presentation, monitor scan-out and game frame times were not measured. Quantiles use nearest rank.
- An actual standalone start during the display-off condition created its window in 71.918 ms, submitted a first frame in 108.996 ms and had accepted the tray icon. The pet then stayed hidden. A separate portable launch confirmed no ongoing frames or movement signals while the physical display remained off. The private test reader intentionally delays observation for display simulation. Those timings are excluded from startup results.

Five additional verified portable starts ran on fresh private desktops with the physical display off and no simulated return. First submission took 78.621 to 90.216 ms with a median of 87.482 ms. All five produced one frame and suspended. Two were already hidden before a visible style could be observed. These observations do not measure a physical display-on launch or force the operating system into a cold start.

## One pet, nine consecutive intervals

Each stage used about 1.25 seconds of warm-up. Commands requested walking every three seconds, running every 1.2 seconds and petting every 150 ms. The process retains some resources between rows. Ordinary UI actions can change the pet’s pose.

| State | Seconds | CPU % | Core % | WS | PWS | Private bytes | Threads | Handles | GDI | USER | Read / write B | Updates | Signals | Host % |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Sleep with breathing | 12.005 | 0.000000 | 0.00000 | 20.33 | 5.63 | 6.27 | 6 | 149 | 12 | 11 | 0 / 0 | 8 | 8 | 13.89 |
| Sit | 12.005 | 0.010846 | 0.26030 | 20.33 | 5.63 | 6.27 | 6 | 149 | 12 | 10 | 0 / 0 | 39 | 38 | 15.46 |
| Walk | 12.010 | 0.043367 | 1.04081 | 20.30 | 5.59 | 6.21 | 4 | 149 | 12 | 10 | 0 / 0 | 257 | 257 | 15.58 |
| Run | 12.005 | 0.005423 | 0.13015 | 20.30 | 5.59 | 6.21 | 4 | 149 | 12 | 10 | 0 / 0 | 250 | 251 | 16.24 |
| Repeated petting | 12.013 | 0.000000 | 0.00000 | 20.29 | 5.57 | 6.18 | 3 | 149 | 12 | 10 | 0 / 0 | 79 | 240 | 15.72 |
| Settings open | 12.001 | 0.065099 | 1.56238 | 38.05 | 8.07 | 9.59 | 11 | 371 | 56 | 64 | 0 / 0 | 192 | 221 | 16.53 |
| Settings closed | 12.002 | 0.005424 | 0.13018 | 38.06 | 8.07 | 9.59 | 11 | 371 | 53 | 47 | 0 / 0 | 114 | 143 | 14.38 |
| Paused | 12.004 | 0.000000 | 0.00000 | 38.05 | 8.05 | 9.56 | 10 | 368 | 53 | 46 | 0 / 0 | 0 | 0 | 15.43 |
| Hidden | 12.009 | 0.000000 | 0.00000 | 38.02 | 8.02 | 9.47 | 7 | 368 | 53 | 46 | 0 / 0 | 0 | 0 | 17.83 |

A separate idle check over 10.531 seconds yielded 0.006182% CPU. All commands in the interaction stage were acknowledged. The short tests remained below the specified sleeping, walking and interaction targets. This does not establish a power or CPU guarantee for other conditions.

### Submission intervals in milliseconds

| State | Intervals | p50 | p95 | p99 | Longest |
|---|---:|---:|---:|---:|---:|
| Sleep with breathing | 7 | 1513.980 | 1515.685 | 1515.685 | 1515.685 |
| Sit | 38 | 343.164 | 359.691 | 359.738 | 359.738 |
| Walk | 256 | 46.783 | 47.779 | 49.286 | 61.757 |
| Run | 249 | 46.829 | 48.995 | 78.244 | 94.481 |
| Repeated petting | 78 | 156.584 | 203.251 | 234.289 | 234.289 |
| Settings open | 191 | 46.771 | 49.029 | 281.763 | 1511.515 |
| Settings closed | 113 | 46.719 | 279.525 | 1513.955 | 1514.490 |

No intervals can be computed for the hidden and paused stages. Sparse updates while asleep or sitting are intentional. Independent three-second walking samples recorded 38, 64, 65 and 181 submissions for Ultra Light, Balanced, Smooth and the optional 60 mode. Simulated AC/battery events changed active animation from 59.9890 to 12.8317 updates per second. This did not require unplugging the machine.

## Adding and removing pets

| Pets | Seconds | CPU % | WS | PWS | Private bytes | Threads | Handles | GDI | USER | Writes B |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 12.048 | 0.010808 | 20.34 | 5.62 | 6.28 | 6 | 149 | 12 | 11 | 0 |
| 2 | 12.054 | 0.064813 | 24.59 | 9.05 | 9.78 | 7 | 158 | 17 | 14 | 0 |
| 5 | 12.059 | 0.097175 | 29.56 | 13.91 | 14.70 | 5 | 161 | 23 | 17 | 0 |
| 1 | 12.049 | 0.010807 | 22.21 | 6.68 | 7.86 | 5 | 157 | 15 | 13 | 0 |
| 0 | 12.044 | 0.000000 | 17.96 | 2.43 | 3.09 | 4 | 157 | 13 | 13 | 0 |
| 1 | 12.048 | 0.016211 | 21.97 | 6.44 | 7.06 | 4 | 157 | 15 | 13 | 0 |

The second pet added 3.43 MiB to PWS. Adding the next three cost 1.62 MiB each on average. Across the four extra pets, the mean increment was 2.07 MiB each. Order matters. Different characters and their recent poses warm different assets.

## Active play

| Toy | Initial command ms | Seconds | Contacts | Updates | CPU % | PWS | Writes B |
|---|---:|---:|---:|---:|---:|---:|---:|
| Ball | 8.143 | 5.172 | 1 | 81 | 0.125885 | 7.46 | 0 |
| Yarn | 9.184 | 5.155 | 2 | 72 | 0.025260 | 7.48 | 0 |
| Butterfly | 22.078 | 5.147 | 2 | 78 | 0.012649 | 7.13 | 0 |
| Feather | 7.532 | 5.165 | 2 | 78 | 0.012606 | 7.13 | 0 |
| Laser | 6.452 | 5.147 | 6 | 40 | 0.012648 | 7.13 | 0 |

Two pets playing together recorded 169 updates over 10.8318 seconds, 0.102178% CPU, 9.53 MiB PWS, no observed process writes and 229 separation observations. Interruption by picking up a pet, hiding the pair or removing one participant was checked separately.

## Size changes at 150% scale

| Logical px | Actual px | WS | PWS | Private Bytes | Art cache | Handles | GDI | USER |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 64 | 96 | 20.37 | 5.63 | 6.29 | 4.09 | 147 | 12 | 10 |
| 96 | 144 | 25.52 | 10.73 | 11.45 | 9.04 | 147 | 12 | 10 |
| 128 | 192 | 27.60 | 12.75 | 13.53 | 10.91 | 147 | 12 | 10 |
| 160 | 240 | 27.77 | 12.84 | 13.61 | 10.91 | 147 | 12 | 10 |
| 32 | 48 | 17.70 | 2.98 | 3.84 | 1.10 | 147 | 12 | 10 |
| 24 | 36 | 17.38 | 2.67 | 3.44 | 0.64 | 147 | 12 | 10 |
| 32 | 48 | 17.94 | 3.22 | 4.08 | 1.10 | 147 | 12 | 10 |
| 48 | 72 | 19.25 | 4.52 | 5.29 | 2.37 | 147 | 12 | 10 |
| 64 | 96 | 21.02 | 6.27 | 7.04 | 4.09 | 147 | 12 | 10 |

The artwork cache is an internal size estimate. It is not added to PWS. Resolution caps can soften large images on high-DPI monitors.

## Repeated walking and running

Thirty seconds without the app preceded and followed each launch. Commands continued for at least one minute per gait. Mixed bins count two-second intervals whose start or end pose differed from the requested action. Brief turns can still occur inside these bins. The long gaps were retained.

| Build and trial | State | Seconds | CPU % | Updates | Updates/s | Signals | p50 | p95 | p99 | Max ms | >80 ms | Mixed bins | Host % before / during / after |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 0.4 r2 · 1 | Walk | 60.296 | 0.017276 | 1270 | 21.06 | 1273 | 46.747 | 48.104 | 77.793 | 141.072 | 3 | 0 | 14.71 / 15.02 / 14.71 |
| 0.4 r2 · 1 | Run | 60.333 | 0.019423 | 1244 | 20.62 | 1248 | 46.801 | 48.431 | 78.816 | 499.872 | 10 | 6 | 14.71 / 15.94 / 14.71 |
| 0.5 r4 · 1 | Walk | 60.289 | 0.017278 | 1271 | 21.08 | 1274 | 46.815 | 48.029 | 77.669 | 140.818 | 2 | 0 | 15.21 / 14.57 / 14.89 |
| 0.5 r4 · 1 | Run | 60.332 | 0.017266 | 1261 | 20.90 | 1263 | 46.789 | 48.331 | 78.533 | 142.101 | 5 | 0 | 15.21 / 14.59 / 14.89 |
| 0.5 r4 · 2 | Walk | 60.267 | 0.014044 | 1270 | 21.07 | 1273 | 46.796 | 47.992 | 78.057 | 140.033 | 3 | 0 | 14.88 / 15.06 / 14.88 |
| 0.5 r4 · 2 | Run | 60.311 | 0.021590 | 1263 | 20.94 | 1266 | 46.820 | 48.179 | 78.281 | 139.823 | 5 | 0 | 14.88 / 15.30 / 14.88 |
| 0.4 r2 · 2 | Walk | 60.318 | 0.008635 | 1269 | 21.04 | 1273 | 46.806 | 48.125 | 77.970 | 139.888 | 5 | 0 | 14.40 / 14.88 / 15.46 |
| 0.4 r2 · 2 | Run | 60.308 | 0.021590 | 1240 | 20.56 | 1243 | 46.815 | 48.285 | 78.511 | 501.521 | 8 | 2 | 14.40 / 15.08 / 15.46 |

In r4, 10 of 2,522 running intervals exceeded 80 ms. In 0.4 r2, 18 of 2,482 did. The longest 0.4 interval included a change of activity within its sampling bin. The 0.5 r3 control sat down in response to both early edge-turn commands. The identical fixture observed r4 move inward on each side. Typical interval distributions still overlap.

A separate position trace of the actual pet window, outside the normal CPU test, observed 1,262 updates while walking for 60.012 seconds and 1,255 while running for 60.004 seconds. A near-edge region was defined as half the window width. Nine of the ten intervals longer than 80 ms occurred within 17 pixels of an edge. For each of those nine, two or three timer callbacks occurred between updates that moved the window by only one or two pixels. The remaining interval was 80.018 ms away from an edge. No seated stop was observed. One polling interval contained more than one submission. These observations help explain the edge effect without assigning all timing variation to it.

## Three alternating comparison pairs

Each comparison used a new portable extraction. The order was old, new, new, old, old, new. The table shows medians of three observations for each build. The PWS delta is r4 minus the reference.

| State | CPU 0.4 % | CPU 0.5 % | Range 0.5 % | PWS 0.4 | PWS 0.5 | Delta KiB | Signals 0.4 / 0.5 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Sleep with breathing | 0.000000 | 0.000000 | 0.000000 – 0.005424 | 6.188 | 5.617 | -584 | 8 / 8 |
| Sit | 0.005423 | 0.000000 | 0.000000 – 0.000000 | 6.188 | 5.617 | -584 | 48 / 40 |
| Walk | 0.027097 | 0.005423 | 0.005422 – 0.021677 | 6.168 | 5.586 | -596 | 257 / 257 |
| Run | 0.005423 | 0.021678 | 0.021674 – 0.021688 | 6.168 | 5.586 | -596 | 251 / 250 |
| Repeated petting | 0.010842 | 0.005423 | 0.005423 – 0.016271 | 6.137 | 5.566 | -584 | 240 / 240 |
| Settings open | 0.010841 | 0.021677 | 0.005419 – 0.048775 | 8.609 | 8.930 | +328 | 143 / 80 |
| Settings closed | 0.016257 | 0.016262 | 0.000000 – 0.016271 | 8.609 | 8.945 | +344 | 128 / 118 |
| Paused | 0.005424 | 0.005423 | 0.000000 – 0.005423 | 8.594 | 8.945 | +360 | 6 / 0 |
| Hidden | 0.005423 | 0.000000 | 0.000000 – 0.005424 | 8.570 | 8.914 | +352 | 0 / 0 |

Walking PWS fell by 596 KiB. After closing settings it rose by 344 KiB. Median running CPU increased in these short samples. The median walking p95 was 47.778 ms on the reference and 47.827 ms on r4. Median running p95 was 48.283 and 48.500 ms respectively. Differences this small are sensitive to other work and counter precision. The test does not demonstrate a general speed-up.

## Settings retention · strict test failed

In two independent r4 processes, 40 warm-up cycles, 200 additional panel closes and a rest left GDI counts of 58 → 60 and 57 → 59. In a separate longer test, samples taken after equal ten-second rests measured 57 after warm-up, then 59 after 200, 400 and 600 closes. The USER count changed from 51 to 49 and process handles fell from 379 to 376. PWS rose from 9,116 to 9,276 KiB. Activity resumed with 31 updates. During the first quiet period, the GDI count changed from 59 to 57 without opening another window. The aggregate counter does not identify who owns each resource.

A different, source-instrumented test exercised 100 settings windows and 900 controls. It recorded 360 fonts, 400 brushes, 101 bitmaps and 101 memory contexts all released, and zero instances of a borrowed font still in use when freed. Earlier code had 360 premature font releases. That result addresses a lifetime error. It does not erase the failed whole-process count test.

## Why the software renderer was retained

An earlier offscreen comparison of the same pet drawing paths used 52 movement frames at 96 and 160 pixels. The four renderers produced matching pixels. At 96 pixels the faster copy of precomputed images used roughly 1.83 MiB more PWS than the compact DIB spans. At 160 pixels it used about 5.08 MiB more. GDI+ and the software Direct2D device-context path were also sampled. No accelerated Direct2D or GPU power comparison was performed. The r4 edge fix and settings changes do not alter the pet drawing path. The generated assets were rechecked instead of repeating that benchmark.


## Real-time endurance

The portable build completed 180 samples over 1801.5748 seconds with one pet and 720 over 7206.2293 seconds with two, with no reported draw errors. The paired run recorded 6 greetings and 6 chases. The three memory values in each cell are the first, last and largest observed sample, in MiB. Ranges show the observed minimum and maximum. Positions and poses were sampled rather than inferred from how often they were drawn.

| Measurement | Solo | Pair |
|---|---:|---:|
| Seconds | 1801.5748 | 7206.2293 |
| Samples | 180 | 720 |
| Max gap s | 10.01655 | 10.01695 |
| Weighted CPU % | 0.003216 | 0.009333 |
| Max sample CPU % | 0.039007 | 0.097557 |
| WS | 20.36 / 22.76 / 23.05 | 24.78 / 28.33 / 28.43 |
| PWS | 5.64 / 7.10 / 7.41 | 9.27 / 12.63 / 12.73 |
| Private Bytes | 6.29 / 7.71 / 8.13 | 9.96 / 13.36 / 13.61 |
| Threads | 2 – 6 | 2 – 7 |
| Handles | 149 – 157 | 154 – 156 |
| GDI | 12 – 15 | 17 – 17 |
| USER | 10 – 13 | 12 – 14 |
| Updates | 7466 | 33082 |
| Signals | 8826 | 40347 |
| Read / write B | 0 / 0 | 0 / 0 |
| Draw errors | 0 | 0 |
| Primary sleeping samples | 107 | 396 |

The four successive quarters had median private working sets of 6.441 / 6.988 / 7.086 / 7.086 MiB for the solo run and 12.090 / 12.648 / 12.121 / 12.363 MiB for the pair. An independent readback of both CSVs verified 75 periodic records against the log, checked the timers, process identity, exit status and memory limit, and recomputed the weighted CPU averages. Each run was a single uninterrupted session on an isolated desktop. One simulated display-on event went to the test process in each run. Separate Windows control fixtures and development builds overlapped portions of the tests. Host activity averaged 15.60% and 16.00% respectively. These sessions do not measure an otherwise-idle device.

## Limits of the evidence

There were no process transfer bytes in the two measured endurance intervals. Three independent Windows process-counter snapshots during the solo session and five in the paired session found no TCP or UDP endpoints for the application. They sample instants. The system did not expose per-process WDDM engine or memory instances in those snapshots. GPU use, dedicated and shared GPU memory, energy per hour, discrete GPU sleep and impact on game frame times are unknown. No physical battery run was performed.

The Windows ZIP and executable passed their size goals. Measured solo walking and nap CPU values were under their numerical targets on this host. Startup to first presentation on a lit screen, 8-hour beta and 24-hour stable endurance, screen-reader use and clean guest operation remain open. The strict settings GDI check failed. No sign-off for stable distribution follows from these measurements.

## طريقة تشغيل وتجربة البرنامج

استخدم مرفق Windows من [الإصدار التجريبي](https://github.com/MURAD135/TinyPaws/releases/tag/v0.5.0-alpha.1). اختبر قطًا واحدًا في الوضع فائق الخفة، ثم أضف رفيقًا. تم قياس نصف ساعة لقط وساعتين لرفيقين على سطح معزول. لم يتحقق شرط GDI لواجهة الإعدادات، ولم نُثبت نوم البطاقة المنفصلة. اترك الحماية مفعّلة إذا رفض النظام التشغيل. للرجوع أغلق البرنامج من أيقونته ثم افتح الإصدار السابق من مجلده.

إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon
<br>Copyright © 2026 Murad Adnan Khayoon.
