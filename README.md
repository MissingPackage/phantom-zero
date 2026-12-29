# PHANTOM Zero

**See the invisible.** A pocket activity monitor for Flipper Zero. Watch changes in radio energy across three bands while the built-in infrared receiver counts bursts. No add-on board, SDR or phone required.

![Twelve PHANTOM pages rendered by the C engine with demo data](docs/screens.png)

**0.4 · Experimental.** Places compares two short RF measurements without changing the saved baseline. The gallery above uses simulated observations. See the [roadmap](docs/roadmap.md) and [hardware results](docs/testing.md).

## Try it

1. Copy the matching `phantom_zero.fap` to `SD Card/apps/Tools/` with qFlipper, or [build it](#build).
2. Open **Apps → Tools → PHANTOM**. Select **Demo** with Down and press OK for a deterministic session with no hardware access or SD profile writes.
3. For real readings, exit with Back, reopen and choose **Live Watch**. Allow about 9 seconds in a representative environment for the first calibration.
4. Press Right once to open **Ghost**. Try a button on your own IR remote. Press Right again to find the burst on **Timeline**. Press OK to freeze the display, then OK to resume.
5. From Watch, go left once to **Memory** and press OK to save the three reference levels. The newest valid profile loads on the next live launch.

| Control | Action |
| --- | --- |
| Left / Right | Cycle through twelve pages |
| Up / Down | Select a band, choose an RF or IR lane on Dex and Rhythm, or scroll through History |
| OK | Pause or resume sampling. In Memory, save a complete live profile |
| Hold OK in Memory | Clear this session and relearn. The previous SD profile remains until you save |
| Hold OK in Signal Dex | Save new discoveries to the SD card in Live mode |
| Up / Down in Places | Measure A / B. OK cancels a measurement in progress |
| Back | Exit from any page, including pause and calibration |

### Compare two spots

From Watch press Left twice for Places. Press Up at the first spot and wait about four seconds for A. Move to the second spot, press Down and wait for B. Each column gives the median of 15 fresh peak RSSI readings per band in dBm. The last column shows B minus A in dB. Positive values mean higher received energy at B. Differences of 12 dB or more in either direction are highlighted. Repeat the measurements to check whether the difference persists over time.

A missing reading restarts the 45-visit window. Press OK or leave Places to cancel a retake and keep the previous values. The two snapshots stay in RAM until you relearn or exit. They work independently of the calibration and Dex files.

### Find the beat

Start Demo. Press Right four times to open Signal Dex, then Up once to select IR. Press Right for Rhythm. After about 33 seconds the fourth synthetic IR burst completes three 9000 ms intervals. Go left to see the filled BEAT cell. Live mode measures elapsed sampling time, so real intervals will vary.

### Try the difference between a spike and a shift

In Demo, go right twice to Timeline. Around the 32-second mark you should see activity on both the 315 MHz and IR rows. Press OK to freeze, then Right for Compare. The recent 315 MHz median has risen, while a brief earlier peak on 433.92 MHz left little trace in its median. Repeat the demo if you miss it. Demo never touches your live profile.

## Reading the display

- **Watch** shows the most recent peak RSSI in dBm for each band. Bars show learning progress, then change above the reference. An inverted row indicates an active change. A missing value appears as two dashes. The ghost wakes for a new event.
- **Ghost** wakes for a change and shows the strongest active RF rise. A simultaneous IR indication means the detectors overlapped in time. When the signal fades, the last event and its age remain visible. PARTIAL warns of unavailable readings.
- **Timeline** keeps the last 48 sweeps, about 13 seconds. A solid mark means at least one observation met the trigger in that lane, a dot means a valid observation below threshold and a gap means no comparable reading. The newest column on the right fills one lane at a time. RF lanes start after calibration. Each IR mark covers up to three edge-count windows.
- **Compare** subtracts each frozen reference from the median of the last 15 consecutive valid post-calibration visits to that band, about four seconds. Left means lower, right means higher. The bars saturate at 21 dB and the numbers retain the full change. A missing visit restarts that band's window.
- **Signal Dex** has 12 cells. Each source earns SEEN for a high reading, RUN for three consecutive high visits, and BEAT for four event onsets with regular spacing. Filled cells stay earned through relearning. Hold OK here to save progress before exiting. Demo has its own temporary collection.
- **Rhythm** shows the last three gaps in milliseconds, newest at the bottom. Bars scale to the longest gap. MEAN appears when all three gaps are 1–60 seconds and each is within 10% of their mean. A missed visit clears that source's pattern. Resuming sampling clears all interval windows. An event sequence expires after 60 seconds without a new onset. Different transmitters can contribute to one pattern, so regularity alone cannot identify a device or protocol.
- **Scope** shows the last 60 valid visits to the selected frequency. The dotted line marks the trigger level once calibrated.
- **DNA** gives the frozen median, session peak including calibration, current difference in dB and high visits divided by valid post-calibration visits.
- **IR Pulse** shows edge counts per window and a running burst count. The graph clips at 25 edges per window.
- **History** holds the latest 16 events in RAM, newest first. The right column shows elapsed sampling time since each onset in seconds, minutes or hours. Time freezes on pause and excludes incomplete visits discarded by a pause or save. Pause to read a busy log.
- **Memory** shows calibration progress or the saved reference levels in ascending frequency order.

## What the readings mean

The internal CC1101 rotates through 315.00, 433.92 and 868.35 MHz using the 270 kHz OOK preset. PHANTOM takes the maximum of six RSSI observations about 15 ms apart per visit. A full pass takes roughly 270 ms plus overhead. Each band is unattended for most of a pass. Short transmissions can be missed. The three rows therefore describe different moments.

The first 31 valid visits per band define a median. A rise of at least 12 dB opens an event. Two visits at or below 6 dB above the median rearm it. IR uses six or more edges per window and rearms after two windows with fewer than two edges each. These thresholds are experimental. A change can come from ambient noise or interference. A burst count cannot identify a device or establish distance.

The app only measures received energy and IR activity. There is no transmission, payload decoding, replay, NFC or RFID polling. Profiles saved by 0.1 and 0.2 still work. Under `apps_data/phantom_zero`, the RF profile uses `a.bin` and `b.bin`. The 12 Dex flags use `dex_a.bin` and `dex_b.bin`. Each pair alternates between two 16-byte records with a sequence number and checksum. The app writes neither event history nor raw IR timings to disk.

## Build

For RogueMaster RM-420 (28 November 2026, API 88.27), use the matching firmware checkout. Run these commands from the PHANTOM repository on Linux.

```sh
git clone --no-checkout https://github.com/RogueMaster/flipperzero-firmware-wPlugins.git ../rm
git -C ../rm checkout --detach 8b29aaa1b6f4f5231848155022cb570b9fb4e66c
mkdir -p ../rm/applications_user/phantom_zero
cp -r application.fam ghost.png src ../rm/applications_user/phantom_zero/
(cd ../rm && ./fbt fap_phantom_zero)
```

For other firmware, use Python 3 and [uFBT](https://github.com/flipperdevices/flipperzero-ufbt) in a virtual environment with its own SDK. This example uses Momentum 012.

```sh
python3 -m venv ../phantom-env
. ../phantom-env/bin/activate
python -m pip install ufbt==0.2.6
ufbt update -t f7 --url https://github.com/Next-Flip/Momentum-Firmware/releases/download/mntm-012/flipper-z-f7-sdk-mntm-012.zip
ufbt
```

The output is `dist/phantom_zero.fap`. For another target, download its SDK and use `ufbt update -t f7 --local /path/to/sdk.zip`, then `ufbt -c` and `ufbt`.

| SDK used for 0.2 | API | Build and import check | Hardware |
| --- | --- | --- | --- |
| [Momentum dev d3f89dfe](https://up.momentum-fw.dev/builds/firmware/dev/flipper-z-f7-sdk-mntm-dev-d3f89dfe.zip) | 87.1 | Passed | Pending |
| Momentum mntm-012 | 87.1 | Passed | Pending |
| Official 1.5.1 | 88.2 | Passed | Pending |

The table above covers the older 0.2 release. Avoid running another radio task alongside PHANTOM.

## Run locally

On Linux, use a C11 compiler and Make. The simulator shares the device's C detection logic and 128 × 64 framebuffer.

```sh
make test       # calibration, hysteresis, storage, navigation and demo
make sanitize   # AddressSanitizer and UndefinedBehaviorSanitizer
make demo       # interactive desktop demo with Python 3 and Tk
make preview    # regenerate the screen gallery with Python 3 and Pillow
```

In the desktop demo, use arrows, Enter, R for hold OK, and Escape to quit. The desktop app always uses synthetic data. See the [device test plan](docs/testing.md) before reporting hardware results.
