# PHANTOM Zero

**See the invisible.** A pocket activity monitor for Flipper Zero. Watch changes in radio energy across three bands while the built-in infrared receiver counts bursts. No add-on board, SDR or phone required.

![Nine PHANTOM screens rendered by the C engine with demo data](docs/screens.png)

**0.2 · Experimental.** These are simulator frames. The application builds against the SDKs below. Physical device testing is pending.

## Try it

1. Copy the matching `phantom_zero.fap` to `SD Card/apps/Tools/` with qFlipper, or [build it](#build).
2. Open **Apps → Tools → PHANTOM**. Select **Demo** with Down and press OK for a deterministic session with no hardware access or SD profile writes.
3. For real readings, exit with Back, reopen and choose **Live Watch**. Allow about 9 seconds in a representative environment for the first calibration.
4. Press Right once to open **Ghost**. Try a button on your own IR remote. Press Right again to find the burst on **Timeline**. Press OK to freeze the display, then OK to resume.
5. From Watch, go left once to **Memory** and press OK to save the three reference levels. The newest valid profile loads on the next live launch.

| Control | Action |
| --- | --- |
| Left / Right | Cycle through nine pages |
| Up / Down | Select a band, or scroll through History |
| OK | Pause or resume sampling. In Memory, save a complete live profile |
| Hold OK in Memory | Clear this session and relearn. The previous SD profile remains until you save |
| Back | Exit from any page, including pause and calibration |

### Try the difference between a spike and a shift

In Demo, go right twice to Timeline. Around the 32-second mark you should see activity on both the 315 MHz and IR rows. Press OK to freeze, then Right for Compare. The recent 315 MHz median has risen, while a brief earlier peak on 433.92 MHz left little trace in its median. Repeat the demo if you miss it. Demo never touches your live profile.

## Reading the display

- **Watch** shows the most recent peak RSSI in dBm for each band. Bars show learning progress, then change above the reference. An inverted row indicates an active change. A missing value appears as two dashes. The ghost wakes for a new event.
- **Ghost** wakes for a change and shows the strongest active RF rise. A simultaneous IR indication means the detectors overlapped in time. When the signal fades, the last event and its age remain visible. PARTIAL warns of unavailable readings.
- **Timeline** keeps the last 48 sweeps, about 13 seconds. A solid mark means at least one observation met the trigger in that lane, a dot means a valid observation below threshold and a gap means no comparable reading. The newest column on the right fills one lane at a time. RF lanes start after calibration. Each IR mark covers up to three edge-count windows.
- **Compare** subtracts each frozen reference from the median of the last 15 consecutive valid post-calibration visits to that band, about four seconds. Left means lower, right means higher. The bars saturate at 21 dB and the numbers retain the full change. A missing visit restarts that band's window.
- **Scope** shows the last 60 valid visits to the selected frequency. The dotted line marks the trigger level once calibrated.
- **DNA** gives the frozen median, session peak including calibration, current difference in dB and high visits divided by valid post-calibration visits.
- **IR Pulse** shows edge counts per window and a running burst count. The graph clips at 25 edges per window.
- **History** holds the latest 16 events in RAM, newest first. The right column shows elapsed sampling time since each onset in seconds, minutes or hours. Time freezes on pause and excludes incomplete visits discarded by a pause or save. Pause to read a busy log.
- **Memory** shows calibration progress or the saved reference levels in ascending frequency order.

## What the readings mean

The internal CC1101 rotates through 315.00, 433.92 and 868.35 MHz using the 270 kHz OOK preset. PHANTOM takes the maximum of six RSSI observations about 15 ms apart per visit. A full pass takes roughly 270 ms plus overhead. Each band is unattended for most of a pass. Short transmissions can be missed. The three rows therefore describe different moments.

The first 31 valid visits per band define a median. A rise of at least 12 dB opens an event. Two visits at or below 6 dB above the median rearm it. IR uses six or more edges per window and rearms after two windows with fewer than two edges each. These thresholds are experimental. A change can come from ambient noise or interference. A burst count cannot identify a device or establish distance.

The app only measures received energy and IR activity. There is no transmission, payload decoding, replay, NFC or RFID polling. Profiles saved by version 0.1 still work. Only aggregate RF references are persisted in two alternating 16-byte records under `apps_data/phantom_zero`. No raw IR timings, payloads, identifiers or history are written. To remove the profile, delete both `a.bin` and `b.bin` while the app is closed.

## Build

Use Python 3 and [uFBT](https://github.com/flipperdevices/flipperzero-ufbt) in a virtual environment. Install the SDK matching your firmware. The example uses Momentum 012.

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

RogueMaster is unverified. For a different firmware, rebuild with its SDK. Avoid running another radio task alongside PHANTOM.

## Run locally

On Linux, use a C11 compiler and Make. The simulator shares the device's C detection logic and 128 × 64 framebuffer.

```sh
make test       # calibration, hysteresis, storage, navigation and demo
make sanitize   # AddressSanitizer and UndefinedBehaviorSanitizer
make demo       # interactive desktop demo with Python 3 and Tk
make preview    # regenerate the screen gallery with Python 3 and Pillow
```

In the desktop demo, use arrows, Enter, R for hold OK, and Escape to quit. The desktop app always uses synthetic data. See the [device test plan](docs/testing.md) before reporting hardware results.
