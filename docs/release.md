# Release worksheet · HOLD

**Draft listing** for PocketLTE OS · M5Stack Cardputer-Adv K132-Adv · version unassigned.

A cellular research laboratory in your pocket. Explore repeatable synthetic signal comparisons, paired trials and phone-message statistics. Development preview only. No physical cellular capability is certified.

Source project https://github.com/mohith-das/PocketLTE · AGPL-3.0-or-later. No M5Burner upload, cover approval, public version or verified Device Type entry. Do not use original Cardputer or V1.1 entries.

## Candidate evidence

1. Start from a clean tagged commit. Record the board revision, pinned commits, SDK configuration, component inventory, build log, size, partition CSV and generated flash arguments. Run the host suite and the separate receive-only benchmark with its original symbol gate. Compare [acceptance results](verification.md) with the exact candidate.
2. Audit each linked library, source archive, license, installation instructions and binary for redistribution and secrets. Build from source. Never export a working developer device. Require free matching source next to every binary and test the local phone source download with cellular disabled.
3. Generate pocketlte-cardputer-adv.bin from verified offsets. Check chip, 8 MB layout, bootloader, partitions, app bytes and SHA-256 against build inputs and an independent rebuild. Reject deviations. Publish checksums for both source and image.
4. With explicit installation permission, verify Adv recovery first. Use two clean Adv units, record ten cold boots and a 60-minute soak per power source. Retain external radio-off and cutoff evidence. Verify the exact image by Share Burn on the second unit. Check the phone metrics and independent offline reproduction on macOS.
5. Only with owner authorization and all gates passed, use M5Burner community login, USER CUSTOM, Publish. Verify the device selector, version, cover, description and exact source link. Check upload and public visibility independently.
6. On a regression, withdraw the listing and mark affected hashes, preserve matching source and findings, and revert only to a previously verified image with permission. No last-known-good PocketLTE image exists yet. See [factory recovery](https://docs.m5stack.com/en/guide/cardputer_adv/restore_factory).
