# Provenance and distribution gates

PocketLTE OS contributions from 2026-12-19 use AGPL-3.0-or-later. Preserve copyright and file-level notices. The root license also applies to the independent reader unless a separate reviewed grant is made. Synthetic output has no separate dataset grant at this stage. Keep private observations out of the source tree.

* [NoModem](https://github.com/jonathanmuller/NoModem/tree/c47d28d62d4e1b0a96826e987c8fd857d81acecb) by Jonathan Muller and contributors. See its [notices and component licenses](https://github.com/jonathanmuller/NoModem/tree/c47d28d62d4e1b0a96826e987c8fd857d81acecb/third_party). The separately built reference uses vendored components. Its tree includes srsRAN 4G (AGPL-3.0), esp-dsp (Apache-2.0), ESPARGOS esp-sdr (GPL-3.0 family) and Onomondo UICC (GPL-3.0 with BSD-3-Clause portions). An inventory entry does not mean a component was linked.
* [M5Stack keyboard reference](https://github.com/m5stack/M5Cardputer/blob/3723771759bd9f329b12aa5a889cba6d36917683/src/utility/Keyboard/KeyboardReader/TCA8418.cpp), MIT. Study only. The Adv matrix is 7 × 8 with an interrupt on GPIO11. No Arduino build dependency.
* [ESP-IDF](https://github.com/espressif/esp-idf/tree/051e4c4eb20346e043cdd47bc388fde75ff8af63) and components retain individual terms. Before distribution verify the actual link map, binary libraries, QR encoder, fonts, installation information and corresponding source. Preserve all licenses. Block distribution until this audit and free exact-version source access beside each download and over the local phone network pass.

Exact source pins are in [the manifest](dependencies.lock.json).
