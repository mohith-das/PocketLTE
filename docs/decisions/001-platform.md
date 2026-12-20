# ADR 001 · One native application, independent evidence paths

Accepted 2026-12-19. The operator chose K132-Adv and the final names PocketLTE and PocketLTE OS.

Use C++17 value types and native ESP-IDF v6.1.1. Build the same reducers, input controller and 240 × 135 view on the host. A board task drains TCA8418 edges before trying optional I²C peripherals. A single RGB565 strip takes 240 × 12 × 2 = 5,760 bytes. Assume no PSRAM. Keep the display and SD on separate SPI hosts. No expansion devices. Validate orientation, panel offsets and latency on a physical unit.

Observations flow one way into reducers and a bounded single-writer recorder. Controls travel separately. A replay cannot change hardware state. Keep the original data source distinct from its transport. Compute phone RTT at the sender. Never infer RF loss from application deadlines.

Keep NoModem's unchanged cell_scan as a separate build benchmark with its post-link check. Its console, scan_print, raw cell type and persisted crystal updates are unsuitable application interfaces. Only sanitized, typed measurements may cross the receiver boundary. No network identifiers, raw samples, secrets, profiles or private configuration in exports. Use a single exclusive radio owner. Refuse mode handover without verified shutdown, prefer a clean reboot, and never resume a test automatically. Default to OFF. A supervisor model has no physical output bindings. A hardware cutoff must act independently of UI, SD and firmware.

The first physical milestone is a consenting iPhone on a local one-client Wi-Fi network, explicit Start, a test, stop, eject and an identical offline summary. That does not qualify hardware for LTE.
