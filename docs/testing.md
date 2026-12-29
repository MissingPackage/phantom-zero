# Device test plan

Record the Flipper model, firmware revision, SDK and exact build of PHANTOM. Keep test results separate from the synthetic demo.

## 0.6 checks

Built for Flipper Zero with RogueMaster RM-420 (28 November 2026, `8b29aaa1`, API 88.27). The installed FAP is 31,968 bytes, SHA-256 `3208f53a7a217f13f423f36864a4663b5aed21c0cde233ee4b5e0f7c91bbeb44`. The host model grew from 936 to 968 bytes. The device reuses the IR timing buffer for weather reception or the LF protocol table. The readers operate one at a time.

- **LF memory regression.** In an [initial build](ram-0.6-lf-before.csv), ten LF starts and stops reduced free heap from 98,512 to 95,920 bytes on the same screen. The InstaFob decoder in this SDK frees its debug string with plain `free`. PHANTOM now excludes that decoder locally. In the [repeat run](ram-0.6-lf.csv), settled samples were 95,832 bytes after cycle one and 95,856 after each of cycles two through ten. The largest free block remained 72,720 bytes. Compare samples within each run. The two runs started with different amounts of free memory.
- **Reader checks.** On hardware, NFC and LF RFID reached the no-match screen without a tag. Weather reception and manual cancellation were exercised at 433.92 MHz. No known physical tag or weather sensor was available to confirm a positive match. Demo results are synthetic.
- **Mixed operation.** During [five cycles](ram-0.6-readers.csv) through Scan, Weather, NFC and LF RFID, Home samples stabilized at 95,728 bytes from cycle two through the final return. The lowest observed free heap was 80,272 bytes during NFC. The largest free block returned to 72,720 bytes after each reader. These are point samples.
- **Exit and relaunch.** After a Demo discovery and exit, Infrared, Sub-GHz, NFC and 125 kHz RFID each launched and closed normally. The stock Sub-GHz app left 19,384 bytes free at its menu. The earlier out-of-memory reboot did not recur in this test.
- **Host regression tests.** Normal and sanitizer builds passed with 300 simulated launches and 600 Identify sessions covering cancellation, timeouts, simulated tag callbacks and cleanup. Synthetic pulses exercise the three weather formats and invalid inputs. All 14 IR protocol labels passed with the matching firmware encoder and decoder.

## 0.5 checks

The tested FAP was compiled from RogueMaster `8b29aaa1` for RM-420 (28 November 2026), API 88.27. Size 24,820 bytes, SHA-256 `ee947824d8187c412c5d3eed85b8ed80635edf0567e1947b8742951425c95302`. The host model occupies 936 bytes. The device also allocates the IR decoder and a fixed queue of 128 packed timings. The app stack remains 4096 bytes.

- **30-minute device run.** The [61 live samples](ram-0.5-rm420.csv) ranged from 109,176 to 109,272 bytes free with a 90,264-byte largest block.
- **Places on device.** Captured A and B at the same spot, held OK and checked the 16-byte SD record. After exit and relaunch the LOADED screen showed the same two triples. The test record was removed afterward.
- **Display and controls on device.** Checked the live waterfall, freeze and resume, IR Wave waiting state and the LED + vibration test command. USB confirms the app stayed responsive. The physical light and vibration were not independently observed.
- **Host IR tests.** Run `make test-ir RM_ROOT=../rm` with the matching checkout. The native harness feeds synthetic timings from the firmware encoder into PHANTOM's interrupt queue, drains it on the application thread and checks the firmware decoder's label. Adjacent equal-level intervals merge into one physical interval. All 14 variants matched. These tests do not check optical reception, signal distortion or recognition rates in the field.
- **Host regression tests.** `make test` and `make sanitize` cover A-only or B-only records, sequence wrap, checksum errors, frozen and incomplete captures, packed waterfall levels, IR queue overflow, zoom, notification cooldown, a million visits and 300 simulated launches.

## 0.4 hardware results

Installed on a Flipper Zero running RogueMaster RM-420 (28 November 2026, `8b29aaa1`, API 88.27). The 18,936-byte FAP has SHA-256 `d277c8ab3876002c9891fd1111aef111e61dfc99dbec3df7a17947061f858774`.

- Two live captures at the same position returned A = (−95, −91, −100) dBm and B = (−95, −92, −100) dBm. Places displayed (0, −1, 0) dB. Cancelling a retake preserved both columns. This checks repeatability at one spot only.
- Sampled free heap was 103176 bytes on the desktop, 114296 bytes during Live and 103200 bytes back on the desktop. The 696-byte host model remains within the 712-byte budget. Stack allocation remains 4096 bytes.
- Infrared and Sub-GHz launched and closed after PHANTOM. The earlier out-of-memory reboot was not reproduced.
- Host tests passed with and without address and undefined behavior sanitizers, including invalid readings, mid-sweep starts, median outliers, cancelled retakes, a million simulated visits and 240 simulated launches.

## 0.3 hardware results

Tested on a Flipper Zero with RogueMaster RM-420, 28 November 2026, commit `8b29aaa1`, API 88.27. The temporary FAP was 18,188 bytes, SHA-256 `6f33d9f8d72aaaaae566055643bdddd723f719cbb0619c8c442d55dd01e418c5`. The installed 0.2 file was left intact.

- Live Watch completed calibration on all three bands. Navigation, lane selection, pause, resume, exit and three further live launches passed.
- Infrared and Sub-GHz both opened after exit. The previously reported out-of-memory reboot did not recur in this test. Its cause is still unknown.
- In a separate Demo run on the device, IR produced three 9000 ms intervals and earned BEAT. This checks rendering and timing logic with synthetic input. Real remote cadence, Dex persistence on physical SD and a long soak remain unverified.

| Memory observation | 0.2 | 0.3 |
| --- | ---: | ---: |
| C model, host bytes | 712 | 684 |
| FAP text and read-only sections, bytes | 7725 | 9533 |
| Requested stack, bytes | 4096 | 4096 |
| Free heap during Live, bytes, paired samples | 116752 | 114992 |

Use the same app state when comparing heap readings. The desktop and the running app have different memory footprints. During three additional 0.3 cycles, free heap one second after exit was 102592, 102608 and 102600 bytes. After settling it was 103208 bytes, compared with 103184 before the runs. Serial sessions and desktop activity contribute to variation. These are point samples, not peak usage.

## First hardware check

Start Live Watch, move to Ghost, and try a household IR remote. Exit with Back while activity is still visible. Immediately open the stock Infrared and Sub-GHz apps in turn, then relaunch PHANTOM. Verify that neither receiver is left busy and the device stays responsive. If anything fails, report the firmware revision, the last visible page and any exact assertion text.

## Full checks

1. **Exit path.** Press Back from the menu, during learning, while paused, on every screen and after rapid navigation. Repeat 20 launch and exit cycles. Check responsiveness, available heap and whether the stock IR and Sub-GHz apps reopen normally.
2. **Quiet baseline.** With other radio apps closed, start Live Watch. Confirm that all three counters reach 31. Note elapsed time and the three reference readings. Save, exit, relaunch and compare the restored values.
3. **IR activity.** Use a household remote you own. Try short taps, sustained presses and a quiet interval. Check whether the indicator and log rearm. The counters measure edges and bursts, so one button press can yield multiple bursts.
4. **RF activity.** Observe a known household weather sensor in your own lab. Compare changes with independently known sensor intervals over several sessions. Count missed intervals and changes during quiet windows. Avoid inferring origin from RSSI alone.
5. **Storage.** Keep a copy of the profile folder before testing. Save two different profiles. With the app closed, move the newer file aside and verify fallback to the older one. Check that relearning without saving leaves the last stored values intact. Confirm demo leaves the files unchanged.
6. **Soak.** Run for 30 minutes. Scroll the bounded history, pause and exit. Check heap, temperature, battery drain and resource cleanup. Report firmware crash messages exactly if encountered.

7. **Timeline.** Freeze with OK, move between Ghost, Timeline, Compare and History. Verify that elapsed times and bars hold. Resume and confirm the clock excludes the pause. Confirm that a saved baseline loads immediately while Compare still waits for 15 new valid visits.

## Host coverage

The host suite injects all 128 possible single-bit corruptions into one profile, checks older record fallback logic, tests median robustness with 15 outliers in 31 samples and exercises 3,000 demo ticks. A deterministic stress test runs one million visits with both valid and invalid samples. It checks bounds, missing data and frozen references. Targeted cases cover the timeline, median shifts and elapsed time across a clock wrap.

The device harness runs the real application loop against a single-threaded test double for the firmware APIs. It repeats ten scenarios 30 times, including Back with a full input queue, failed profile or Dex sync and retry, saving Places, notification cooldown, IR already busy, an invalid frequency, pause, demo and menu exit. It checks resource lifetimes and receiver shutdown calls. Real interrupt races, physical SD failures, firmware assertions and RF sensitivity require a Flipper.

Before changing thresholds, collect independent quiet sessions on multiple days. Reserve entire days for validation. Report events per quiet hour, observed opportunities per band and missed known intervals alongside the actual dwell times. Avoid interpreting the fraction of high visits as a continuous duty cycle.
