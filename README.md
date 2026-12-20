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
