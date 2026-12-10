//! # mrajg-store
//!
//! **MRDB** is the on-card music library of MRAJG.mp3. It replaces the SQLite
//! database of the original firmware with a format designed for a
//! microcontroller that plays classical-music libraries:
//!
//! * **O(1) paging.** Every list the UI shows ("all pieces", "pieces of
//!   composer *c*", "pieces of era *e*") is a pre-sorted `u32` index array, so
//!   page *p* is one seek plus one 40-byte read. No SQL parsing, no query
//!   planner, no 100 kB SQLite heap.
//! * **Zero heap.** The reader is `no_std`, allocates nothing and reads through
//!   the [`ReadAt`] trait, so the firmware can serve it straight from an SD file
//!   without loading the library into RAM.
//! * **Stable identities.** Pieces are addressed by id, not by title. (The
//!   original queried `WHERE piecename = ?`, which is ambiguous for
//!   duplicate titles.)
//! * **Integrity.** A CRC-32 over the whole file plus bounds-checked structure
//!   means a corrupt or truncated card yields an [`Error`], never a panic or an
//!   out-of-bounds read. The crate forbids `unsafe` and denies indexing,
//!   `unwrap`, `expect` and `panic!` through lints.
//!
//! The byte layout is specified in `docs/database-format.md`.

#![cfg_attr(not(feature = "std"), no_std)]

mod crc;
mod error;
pub mod format;
mod reader;
mod source;

#[cfg(feature = "std")]
mod builder;

pub use crc::crc32;
pub use error::Error;
pub use format::{GroupKind, Header, ListKind, FORMAT_VERSION};
pub use reader::{Group, Piece, Store};
pub use source::ReadAt;

#[cfg(feature = "std")]
pub use builder::{build, verify_full, BuildError, Entry};
