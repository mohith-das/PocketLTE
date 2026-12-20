# PocketLTE for Raspberry Pi

Native Linux terminal application and a separately launched local web page. Tested on Raspberry Pi 4 Model B Rev 1.4, Debian 13 ARM64. This is a user application. It needs no board flashing, root access, desktop, GPIO or radio configuration.

## Terminal and headless runs

From the repository root use Make, a C++17 compiler and Python 3.13. Node 20+ enables the optional page logic test.

```sh
make pi
make pi-test
./build/pocketlte-pi
```

W/S to move, Enter to select, Backspace to go back, H for help, Q to quit. The interactive clock advances once per second. During a meter run, Space holds the view, L toggles the graph and C opens A/B. All terminal readings are simulated. Q or Ctrl+C returns to the shell.

For noninteractive use try these from a clean checkout. The frame is a binary PPM image using the same 240 × 135 renderer as the handheld. The phone file is the synthetic Cardputer fixture, with its original observer. The web page's real local timing results stay in the browser and are separate.

```sh
./build/pocketlte-pi --demo compare
./build/pocketlte-pi --demo study
./build/pocketlte-pi --frame meter > build/pi-meter.ppm
./build/pocketlte-pi --phone-jsonl > build/pi-phone.jsonl
python3 host/analysis/plab.py summarize build/pi-phone.jsonl
```

## Local web UI

Use one command at a time. By default the server accepts only local connections on port 8080. A phone on the same trusted private subnet can use the printed HTTP address when a network interface is explicitly selected. Stop with Ctrl+C. The server never starts an access point, joins a network or changes a route.

| Command | Listener |
|---|---|
| `make pi-web` | Loopback only at http://127.0.0.1:8080/ |
| `make pi-web INTERFACE=wlan0` | Current private IPv4 address on Wi-Fi |
| `make pi-web INTERFACE=eth0` | Current private IPv4 address on Ethernet |

If Ethernet has no address, starting on eth0 fails without changing networks. Select an interface that is already connected. Use one browser at a time. The local development server uses plain HTTP without accounts. Anyone on that subnet who can reach the port can open the page, run synthetic echo requests and download the project source. Do not forward the port, use a public network or enter private data.

The page sends 18 fixed-format requests when Start is pressed. Each carries 32 application bytes and expects a matching 16-byte reply. The browser reports elapsed time including HTTP and scheduling delays. Stop cancels the current run. No application logs, payload archives, internet services or remote radio controls are required. No SDR driver or connection to a Cardputer is included.
