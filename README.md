# PHANTOM Zero

**See the invisible.** A pocket activity monitor for Flipper Zero. Compare radio energy across three bands, inspect infrared pulses and identify supported weather sensors and tag protocols. No add-on board, SDR or phone required.

![PHANTOM launcher, monitoring pages, Identify and Lab rendered by the C engine with demo data](docs/screens.png)

**0.6 · Experimental.** A new launcher, rolling signal traces, a Lab index and an Identify screen for weather sensors, NFC and LF RFID. The gallery above uses simulated observations. See the [roadmap](docs/roadmap.md) and [hardware results](docs/testing.md).

## Try it

1. Copy the matching `phantom_zero.fap` to `SD Card/apps/Tools/` with qFlipper, or [build it](#build).
2. Open **Apps → Tools → PHANTOM**. On the initial home screen Left or Right selects **Live** or **Demo**. Demo uses synthetic data without starting receivers, reading tags or writing profiles. Once a monitoring session has started, exit the app to change modes.
3. For real readings choose **Live** and press OK on **Scan**. Allow about 9 seconds in a representative environment for the first calibration.
4. Press Right once to open **Ghost**. Try a button on your own IR remote. Press Right again to find the burst on **Timeline**. Press OK to freeze the display, then OK to resume.
5. From Scan, go left once to **Memory** and press OK to save the three reference levels. The newest valid profile loads on the next live launch.

### Home

| Entry | Function |
| --- | --- |
| Scan | Live traces and event count. The marker on the IR row shows sampling activity |
| Identify | Choose one reader with the arrows and press OK to start. OK cancels. Back stops and returns home |
| Dex | Jump straight to the pattern collection |
| Lab | Browse all 15 tools. Up and Down move one row, Left and Right jump five rows |
| Config | Jump to LED and vibration settings |

### Identify

The three readers run independently of Scan. Returning to the launcher stops the active receiver. The app closes the reader on a match, timeout, cancellation or exit. A result stays on screen until the next action. Demo animates an example for each reader.

- **Sub-GHz** listens at 433.92 MHz for up to 90 seconds. Supported outdoor sensor formats are ThermoPro TX4, Nexus TH and Acurite 609TXC. PHANTOM requires two matching frames for the first two formats and checks the additive checksum for the third. The display shows the family, temperature and humidity when available. Similar devices can share a format. A label does not prove a specific make or model.
- **NFC** and **LF RFID** actively power the reader field only after OK. Present one of your own tags for up to 10 seconds. PHANTOM displays the first reported NFC protocol or the LF protocol name. The firmware does the detection. PHANTOM does not request, display or save the tag identifier or contents. There is no write, emulation or replay mode.
- **No match** means no supported result arrived before the deadline. **Low memory** means the reader was not started. The app checks total and contiguous free RAM before opening either tag reader.

On the tested RM-420 build, PHANTOM omits InstaFob from the LF reader list. Repeated reads with that decoder enabled reduced available RAM. See the [measurements](docs/testing.md). This change is local to PHANTOM.

### Monitor controls

| Control | Action |
| --- | --- |
| Left / Right | Cycle through fifteen pages |
| Up / Down | Select a band, choose an RF or IR lane on Dex and Rhythm, or scroll through History |
| OK | Pause or resume sampling. In Memory, save a complete live profile |
| Hold OK in Memory | Clear this session and relearn. The previous SD profile remains until you save |
| Hold OK in Signal Dex | Save new discoveries to the SD card in Live mode |
| Up / Down in Places | Measure A / B. OK cancels a measurement in progress |
| Hold OK in Places | Save the available measurements, even if only one is complete |
| Up / Down in IR Wave | Change the time scale |
| Up / Down in Alerts | Select Off, LED, Vibration or both. Hold OK for a short test in Live |
| Back | Return to the launcher or Lab index. Back from Home exits |

### Compare two spots

From Scan press Left twice for Places. Press Up at the first spot and wait about four seconds for A. Move to the second spot, press Down and wait for B. Each column gives the median of 15 fresh peak RSSI readings per band in dBm. The last column shows B minus A in dB. Positive values mean higher received energy at B. Differences of 12 dB or more in either direction are highlighted. Repeat the measurements to check whether the difference persists over time.

A missing reading restarts the 45-visit window. Press OK or leave Places to cancel a retake and keep the previous values. Hold OK in Places to save the current A/B pair. The next Live session loads the newest valid pair automatically. Relearning the Scan baseline leaves Places intact. A new measurement only replaces the saved value after you save again.

### Recognize an IR remote

Open IR Wave (six Left presses from Scan). Tap a button on your own remote, then press OK to freeze the display. The horizontal axis is time. A high trace represents an infrared mark and a low trace represents a gap. Up and Down cycle between 10, 5 and 2.5 ms per division. The display shows the first 48 intervals of the burst. A plus sign means more intervals arrived. The decoder continues processing beyond the preview. Fine transitions can merge at low zoom.

Live mode uses the firmware IR decoder. The tested variants on RogueMaster are NEC, NECext, NEC42, NEC42ext, Samsung32, RC5, RC5X, RC6, SIRC, SIRC15, SIRC20, Kaseikyo, RCA and Pioneer. UNKNOWN means the decoder has no label yet. IR BUFFER FULL indicates lost timings. PHANTOM discards the incomplete sequence and waits for fresh input. Demo shows a synthetic NEC example.

### Read the waterfall

Press Left five times from Scan. Each group samples five frequencies around the indicated center, from −600 to +600 kHz in 300 kHz steps. The small tick marks the center. One row takes approximately 225 ms plus overhead. New rows enter at the top. A blank cell indicates no valid reading, sparse dots indicate below −95 dBm, a checkerboard indicates −95 to below −80 dBm and solid pixels indicate −80 dBm or higher. MAX refers to the newest row.

Waterfall temporarily takes over the receiver. Ordinary Scan sampling, rhythm tracking, IR decoding and event alerts are suspended on this page. Leaving it restores normal acquisition. Sweeps are sequential, so short events can be missed. The display samples energy at selected frequencies and cannot identify a Sub-GHz protocol.

### Choose alerts

Press Left four times from Scan. Alerts start off each session and are silent in Demo. LED colors map to 315 MHz (blue), 433.92 MHz (green), 868.35 MHz (red) and IR (magenta). A new event triggers at most one notification every 1.5 seconds across all sources. The test uses the IR color and shares the cooldown. System notification preferences still apply.

### Find the beat

Start Demo. Press Right four times to open Signal Dex, then Up once to select IR. Press Right for Rhythm. After about 33 seconds the fourth synthetic IR burst completes three 9000 ms intervals. Go left to see the filled BEAT cell. Live mode measures elapsed sampling time, so real intervals will vary.

### Try the difference between a spike and a shift

In Demo, go right twice to Timeline. Around the 32-second mark you should see activity on both the 315 MHz and IR rows. Press OK to freeze, then Right for Compare. The recent 315 MHz median has risen, while a brief earlier peak on 433.92 MHz left little trace in its median. Repeat the demo if you miss it. Demo never touches your live profile.

## Reading the display

- **Scan** shows peak RSSI in dBm, a short trace of recent readings, a calibration counter and IR status. Inverted values indicate an active change. A missing value appears as two dashes.
- **Ghost** wakes for a change and shows the strongest active RF rise. A simultaneous IR indication means the detectors overlapped in time. When the signal fades, the last event and its age remain visible. PARTIAL warns of unavailable readings.
- **Timeline** keeps the last 48 sweeps, about 13 seconds. A solid mark means at least one observation met the trigger in that lane, a dot means a valid observation below threshold and a gap means no comparable reading. The newest column on the right fills one lane at a time. RF lanes start after calibration. Each IR mark covers up to three edge-count windows.
- **Compare** subtracts each frozen reference from the median of the last 15 consecutive valid post-calibration visits to that band, about four seconds. Left means lower, right means higher. The bars saturate at 21 dB and the numbers retain the full change. A missing visit restarts that band's window.
- **Signal Dex** has 12 cells. Each source earns SEEN for a high reading, RUN for three consecutive high visits, and BEAT for four event onsets with regular spacing. Filled cells stay earned through relearning. Hold OK here to save progress before exiting. Demo has its own temporary collection.
- **Rhythm** shows the last three gaps in milliseconds, newest at the bottom. Bars scale to the longest gap. MEAN appears when all three gaps are 1–60 seconds and each is within 10% of their mean. A missed visit clears that source's pattern. Resuming sampling clears all interval windows. An event sequence expires after 60 seconds without a new onset. Different transmitters can contribute to one pattern, so regularity alone cannot identify a device or protocol.
- **Scope** shows the last 60 valid visits to the selected frequency. The dotted line marks the trigger level once calibrated.
- **DNA** gives the frozen median, session peak including calibration, current difference in dB and high visits divided by valid post-calibration visits.
- **IR Pulse** shows edge counts per window and a running burst count. The graph clips at 25 edges per window.
- **IR Wave** shows the demodulated IR envelope and the last protocol label for that burst.
- **Waterfall** scans 15 frequency bins with 28 rows of rolling history.
- **Alerts** sets local feedback for new events.
- **History** holds the latest 16 events in RAM, newest first. The right column shows elapsed sampling time since each onset in seconds, minutes or hours. Time freezes on pause and excludes incomplete visits discarded by a pause or save. Pause to read a busy log.
- **Places** compares the two three-band profiles and shows their storage status.
- **Memory** shows calibration progress or the saved reference levels in ascending frequency order.

## What the readings mean

The internal CC1101 rotates through 315.00, 433.92 and 868.35 MHz using the 270 kHz OOK preset. PHANTOM takes the maximum of six RSSI observations about 15 ms apart per visit. A full pass takes roughly 270 ms plus overhead. Each band is unattended for most of a pass. Short transmissions can be missed. The three rows therefore describe different moments.

The first 31 valid visits per band define a median. A rise of at least 12 dB opens an event. Two visits at or below 6 dB above the median rearm it. IR uses six or more edges per window and rearms after two windows with fewer than two edges each. These thresholds are experimental. A change can come from ambient noise or interference. A burst count cannot identify a device or establish distance.

Sub-GHz and IR are receive-only. NFC and LF RFID use active polling in Identify. PHANTOM displays the IR protocol name and ignores address and command fields. Earlier baseline and Dex files remain compatible. Under `apps_data/phantom_zero`, the RF profile uses `a.bin` and `b.bin`. The 12 Dex flags use `dex_a.bin` and `dex_b.bin`. Both Places columns are stored together, alternating between `places_a.bin` and `places_b.bin`. Each pair uses two 16-byte records with a sequence number and checksum. The app writes neither event history nor raw IR timings to disk.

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
make test-ir RM_ROOT=../rm  # exercise the RogueMaster IR codecs in memory
make demo       # interactive desktop demo with Python 3 and Tk
make preview    # regenerate the screen gallery with Python 3 and Pillow
```

In the desktop demo, use arrows, Enter, R for hold OK, Backspace for Back, and Escape to quit. The desktop app always uses synthetic data. See the [device test plan](docs/testing.md) before reporting hardware results.
