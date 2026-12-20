# PocketLTE

**A cellular research laboratory in your pocket.**

An open-source handheld LTE research platform for the M5Stack Cardputer-Adv, featuring software-defined radio experiments, signal analysis, reproducible studies, and microSD data logging.

**PocketLTE OS** targets only the **K132-Adv**. Development source under [AGPL-3.0-or-later](LICENSE). No installable release yet. The features above describe the target. [Progress and evidence](PROGRESS.md) distinguish host software from physical validation.

## First experiment

Can a fixed synthetic experiment produce the same answer on the display and from an exported run? The test inputs contain no live signals or participant data. A passing detector fixture says nothing about antenna performance. Physical LTE output is unavailable. A phone echo test measures application messages only.

[Architecture](docs/decisions/001-platform.md) · [Test matrix](docs/verification.md) · [Credits](THIRD_PARTY.md)

## Run on a computer

Use a C++17 compiler and Make. Run `make test` offline. For the separate signal detector check, clone [NoModem](https://github.com/jonathanmuller/NoModem) at the commit below, then use a C11 compiler and Python 3.

```sh
git clone https://github.com/jonathanmuller/NoModem.git ../pocketlte-upstream
git -C ../pocketlte-upstream checkout --detach c47d28d62d4e1b0a96826e987c8fd857d81acecb
make detector
```

The host detector runs upstream PSS, SSS and synthetic burst code with a portable FFT. The [proposed CI job](docs/ci/checks.yml.example) builds the untouched scanner with its original link gate. Neither test uses an antenna.

## Try the development interface

Run `make test` with Python 3.13, C11 and C++17. The test drives the firmware controller with a synthetic clock, saves native frames to `build/*.ppm` and assembles [this preview](docs/preview.png) as `build/preview.png`. It also checks keyboard faults, simulated storage and the offline reader. No third-party Python packages are needed.

![Twelve simulated screens including stale data, two positions, replies, replay and unavailable lab](docs/preview.png)

* **Client → RX meter** shows synthetic readings only. Space freezes the view, L changes size, C opens A/B. Enter begins A, then begins B after the move. Each window excludes two settling seconds.
* **Host → Local Wi-Fi** opens a simulation. Enter starts the fixture, then toggles the last five exchanges. No network starts and no phone connects.
* **Studies** offers synthetic paired trials and a compiled-in replay of the SIM phone series. No external file can issue commands.
* **Tools → Adv check** shows keyboard and IMU identification status from the board interface. Battery and motion stay unknown. The application keeps data in RAM. R and E report storage unavailable.

Use W/S to move, Enter to select, H for help and Del to cancel. See [board integration](boards/cardputer_adv), [offline reproduction](host/analysis), [run format](protocol/v1.md) and [release gates](docs/release.md).

### Compile without flashing

Activate the pinned ESP-IDF environment for ESP32-S3, then run from this repository root.

```sh
idf.py -C firmware -DIDF_TARGET=esp32s3 build
idf.py -C firmware size
```

This development target combines the native display, input task and SIM controller. It does not start Wi-Fi, mount storage or link the NoModem receiver. The separate unmodified scanner benchmark remains outside the PocketLTE application.
