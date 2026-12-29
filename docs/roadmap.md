# PHANTOM roadmap

## Available in 0.6

The launcher groups Scan, Identify, Dex, Lab and Config. Identify supports three 433.92 MHz weather formats and uses the firmware's NFC and LF RFID readers to display tag protocol names on demand. The 15 monitoring tools include Ghost, Timeline, IR Wave, Waterfall, saved A/B comparisons and calibration. The [test log](testing.md) separates hardware observations from synthetic runs.

## Proposed next steps

1. **Reliability.** Verify Dex persistence on physical SD, run longer memory and peripheral handoff tests on RogueMaster and measure missed bursts and false alarms with known sources.
2. **Environmental profiles.** Explore named profiles and variability across repeated visits.
3. **Signal detail.** Validate IR labels, weather sensors and tag families with physical samples. Extend Dex with verified categories and revisit InstaFob after the upstream memory issue is resolved.
4. **Visualization and feedback.** Measure effective sweep times under load and evaluate configurable alert thresholds.
5. **Additional inputs.** Check whether the stock device can reliably sense external NFC and LF RFID fields passively. Evaluate optional external receivers separately.
6. **Distribution.** Choose a license, refresh compatibility checks on other firmware builds and prepare catalog packaging.
