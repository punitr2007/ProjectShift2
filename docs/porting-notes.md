# Porting notes

- **Title update:** codegen applies `default.xexp` when it sits next to `default.xex`.
- **Fibers:** codegen left `0x82B2E8A0` unresolved (the tail of `SwitchToFiber` after a `KeBugCheck`). [functions.toml](../project/config/functions.toml) sizes it and binds the five XDK fiber routines to host shims.
- **Intro movies:** `BinkOpen` (`sub_832A1ED8`) is hooked to fail for files under `Movies/`, which the game treats as a finished video. `FEMovies/` menu loops still play.
