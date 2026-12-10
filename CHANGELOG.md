# Changelog

## 0.2.0 — rewrite as MRAJG.mp3
* New architecture: pure C core + app glue + Rust MRDB library + ESP32 HAL; see `docs/architecture.md`.
* New database (MRDB) replacing SQLite; `mrajg-lib` replaces `mezzopiano.sh`.
* x86-64 ASM kernels with exhaustive differential tests.
* Lean 4 models and machine-checked proofs; C↔Lean trace cross-check.
* Terminal simulator, CI, documentation set.
* Product name JPL → MRAJG throughout.

## 0.1.x
Upstream JPL.mp3 firmware (monolithic Arduino/SQLite), see NOTICE.md.
