# MRDB: the library file (`store/`)

## Why not SQLite

The original firmware ran SQLite on the ESP32 and queried it with `?`-parameterised SQL (`SELECT piecename FROM library WHERE composer = ?`, …).
For a read-only, small, sorted library that costs RAM (SQLite heap), start-up time, code size, and correctness risk (the shipped
`queries[6]` contained the typo `piecname`; titles were used as identifiers so duplicates collided; every call could return a
`NULL` text column that was dereferenced). MRDB stores exactly what the UI asks for, already sorted.

| | SQLite (before) | MRDB (now) |
|---|---|---|
| Page *p* of a list | `ORDER BY … LIMIT 10 OFFSET p*10` scan | 1 seek + ≤ 10 × 4-byte index reads |
| Pieces of composer *c* | `WHERE composer = ?` full scan | slice `[first, first+count)` of a pre-sorted index |
| Identity of a piece | title (ambiguous) | `u32` id |
| RAM | SQLite heap | none (reads through a callback) |
| Integrity | none | CRC-32 + bounds-checked structure |
| Failure mode | `NULL` deref / garbage | `Error` value |

Trade-off: MRDB is **built offline** (`mrajg-lib build`) and is read-only on the device. Adding tracks means rebuilding
the file on a computer (as `mezzopiano.sh` already required), which takes milliseconds.

## Layout (little-endian)

```
0     header (64 B)
64    pieces        piece_count    × 32 B
      sorted        piece_count    ×  4 B   piece ids ordered by (composer, title, path), case-insensitive
      composers     composer_count × 16 B
      composer_idx  piece_count    ×  4 B   ids grouped by composer, title order inside a group
      eras          era_count      × 16 B   ordered chronologically (Medieval … Contemporary), unknown eras last
      era_idx       piece_count    ×  4 B
      strings       strings_len bytes       [u16 length][UTF-8 bytes] …, offset 0 is the empty string, deduplicated
```
Header: `"MRDB"`, `u16 version = 1`, `u16 header_size = 64`, `u32 piece_count, composer_count, era_count, reserved`,
then `u32` offsets of the 7 sections, `strings_len`, `file_len`, and `crc32` (CRC-32/ISO-HDLC of the whole file with this field zero).
Sections are contiguous in the order above; the reader rejects any header where they are not, or where the sum is not `file_len`.

Piece record (32 B): `path_off, title_off, performer_off, instrumentation_off, composer_id, era_id, length_s, reserved`.
Group record (16 B): `name_off, first, count, reserved`; `first` is an index into the matching `*_idx` array.

## Guarantees

*Builder* (`mrajg_store::build`): deterministic (same entries in any order → identical bytes), rejects empty path/title and strings > 1023 B,
and self-checks the result with `verify_full` (CRC, structure, the global index is a permutation sorted in canonical order).

*Reader* (`Store<S: ReadAt>`): `open` validates the header and that the last byte exists; every accessor range-checks its
arguments **and** every value it reads from the file (offsets, ids, group extents) and returns `Err` instead of panicking:
`#![forbid(unsafe_code)]` plus `deny(clippy::indexing_slicing, unwrap_used, expect_used, panic)`. The test
`every_single_byte_corruption_is_detected_and_harmless` flips each byte of an image (3 patterns) and asserts that `verify()`
fails and that all accessors survive; the C test `test_app` repeats this through the C ABI with the nav/app on top.

Strings are copied with truncation on a UTF-8 character boundary (`utf8_truncation_never_splits_a_character`).

## Workflow

```sh
sqlite3 -csv -header playerdb.db3 \
  "SELECT filepath, piecename AS title, composer, era, performer, instrumentation, length FROM library" > library.csv   # one-time migration
mrajg-lib build library.csv library.mrdb       # → copy to /player/library.mrdb on the SD card
mrajg-lib info library.mrdb ; mrajg-lib ls library.mrdb --composer 0 ; mrajg-lib verify library.mrdb
```
Write composers as `"Bach, Johann Sebastian"` to sort by surname: the name is the sort key, verbatim.
