# ADR 003 · Bind the same view to host and board

Accepted 2026-12-19. The first firmware entry point accepts physical input and draws synthetic observations. The host feeds the same controller keyboard edges and exact one-second steps. One RGB565 strip is reused after display completion. Host snapshots compose the strips without resizing. This catches overflow and navigation regressions before risking a flash. Only the hardware can resolve offsets, inversion, timing and backlight behavior.

The phone series is bounded and compiled into the simulator. Its replay path advances observations only. A host C++ producer serializes the SIM sequence independently of Python. Tests compare every decoded object with the reference JSONL before the host writer rotates segments. The Python reader must reconstruct the same summary and recover a partial prefix after interruption. This does not qualify FAT persistence or an on-device recorder.

The radio is unavailable. The application has no activation or automatic resume path. Any future source change must introduce explicit ownership and shutdown evidence first. The phone demo has no fabricated pairing QR or credentials. Unknown statuses remain visible and no card operation claims success.
