# Device test plan

Record the Flipper model, firmware revision, SDK and exact build of PHANTOM. Keep test results separate from the synthetic demo. All physical checks are pending.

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

The device harness runs the real application loop against a single-threaded test double for the firmware APIs. It repeats seven scenarios 30 times, including Back with a full input queue, failed profile sync and retry, IR already busy, an invalid frequency, pause, demo and menu exit. It checks resource lifetimes and receiver shutdown calls. Real interrupt races, physical SD failures, firmware assertions and RF sensitivity require a Flipper.

Before changing thresholds, collect independent quiet sessions on multiple days. Reserve entire days for validation. Report events per quiet hour, observed opportunities per band and missed known intervals alongside the actual dwell times. Avoid interpreting the fraction of high visits as a continuous duty cycle.
