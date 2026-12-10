//! Constants and the header of the MRDB layout (little-endian throughout).
//!
//! ```text
//! 0   +--------------------+ header, 64 bytes
//! 64  | pieces             | piece_count * 32 B   (Piece records, in input order)
//!     | sorted             | piece_count * 4  B   (piece ids ordered composer, title)
//!     | composers          | composer_count * 16 B (name_off, first, count, 0)
//!     | composer_idx       | piece_count * 4  B   (ids grouped by composer)
//!     | eras               | era_count * 16 B
//!     | era_idx            | piece_count * 4  B
//!     | strings            | strings_len B        ([u16 len][utf-8 bytes] ...; offset 0 = "")
//!     +--------------------+
//! ```

use crate::Error;

/// File magic.
pub const MAGIC: [u8; 4] = *b"MRDB";
/// The only version this crate reads and writes.
pub const FORMAT_VERSION: u16 = 1;
/// Size of the header in bytes.
pub const HEADER_SIZE: usize = 64;
/// Size of a piece record.
pub const PIECE_SIZE: u32 = 32;
/// Size of a group (composer/era) record.
pub const GROUP_SIZE: u32 = 16;
/// Byte offset of the CRC field inside the header.
pub const CRC_OFFSET: usize = 60;
/// Longest string the builder accepts.
pub const MAX_STRING: usize = 1023;

/// Which grouping a group id refers to.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum GroupKind {
    /// Composer groups.
    Composer,
    /// Era groups.
    Era,
}

/// A list the UI can page through.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ListKind {
    /// Every piece ordered by composer, then title.
    All,
    /// Pieces of one composer (group id).
    Composer(u32),
    /// Pieces of one era (group id).
    Era(u32),
}

/// Parsed, validated header.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Header {
    /// Number of pieces.
    pub piece_count: u32,
    /// Number of distinct composers.
    pub composer_count: u32,
    /// Number of distinct eras.
    pub era_count: u32,
    /// Offset of the piece records.
    pub off_pieces: u32,
    /// Offset of the global sorted index.
    pub off_sorted: u32,
    /// Offset of the composer group table.
    pub off_composers: u32,
    /// Offset of the composer member index.
    pub off_composer_idx: u32,
    /// Offset of the era group table.
    pub off_eras: u32,
    /// Offset of the era member index.
    pub off_era_idx: u32,
    /// Offset of the string pool.
    pub off_strings: u32,
    /// Length of the string pool.
    pub strings_len: u32,
    /// Total file length.
    pub file_len: u32,
    /// Stored CRC-32 (computed with this field zeroed).
    pub crc32: u32,
}

fn rd32(b: &[u8; HEADER_SIZE], at: usize) -> Result<u32, Error> {
    let s = b.get(at..at + 4).ok_or(Error::Truncated)?;
    let a: [u8; 4] = s.try_into().map_err(|_| Error::Truncated)?;
    Ok(u32::from_le_bytes(a))
}

fn section_ok(off: u32, size: u64, file_len: u32) -> bool {
    u64::from(off) >= HEADER_SIZE as u64 && u64::from(off) + size <= u64::from(file_len)
}

impl Header {
    /// Parse and validate 64 header bytes. Every section must lie inside the
    /// file and the sections must follow each other in layout order without overlap.
    pub fn parse(b: &[u8; HEADER_SIZE]) -> Result<Header, Error> {
        if b.get(0..4) != Some(&MAGIC[..]) {
            return Err(Error::BadMagic);
        }
        let ver = u16::from_le_bytes([*b.get(4).unwrap_or(&0), *b.get(5).unwrap_or(&0)]);
        let hsz = u16::from_le_bytes([*b.get(6).unwrap_or(&0), *b.get(7).unwrap_or(&0)]);
        if ver != FORMAT_VERSION || usize::from(hsz) != HEADER_SIZE {
            return Err(Error::BadVersion);
        }
        let h = Header {
            piece_count: rd32(b, 8)?,
            composer_count: rd32(b, 12)?,
            era_count: rd32(b, 16)?,
            off_pieces: rd32(b, 24)?,
            off_sorted: rd32(b, 28)?,
            off_composers: rd32(b, 32)?,
            off_composer_idx: rd32(b, 36)?,
            off_eras: rd32(b, 40)?,
            off_era_idx: rd32(b, 44)?,
            off_strings: rd32(b, 48)?,
            strings_len: rd32(b, 52)?,
            file_len: rd32(b, 56)?,
            crc32: rd32(b, CRC_OFFSET)?,
        };
        h.validate()?;
        Ok(h)
    }

    fn validate(&self) -> Result<(), Error> {
        let n = u64::from(self.piece_count);
        let sections: [(u32, u64); 7] = [
            (self.off_pieces, n * u64::from(PIECE_SIZE)),
            (self.off_sorted, n * 4),
            (self.off_composers, u64::from(self.composer_count) * u64::from(GROUP_SIZE)),
            (self.off_composer_idx, n * 4),
            (self.off_eras, u64::from(self.era_count) * u64::from(GROUP_SIZE)),
            (self.off_era_idx, n * 4),
            (self.off_strings, u64::from(self.strings_len)),
        ];
        let mut cursor = HEADER_SIZE as u64;
        for (off, size) in sections {
            if !section_ok(off, size, self.file_len) || u64::from(off) != cursor {
                return Err(Error::Truncated);
            }
            cursor = u64::from(off) + size;
        }
        if cursor != u64::from(self.file_len) {
            return Err(Error::Truncated);
        }
        // groups can never outnumber pieces; an empty library has no groups
        if self.composer_count > self.piece_count || self.era_count > self.piece_count {
            return Err(Error::Corrupt);
        }
        Ok(())
    }

    /// Serialise (used by the builder; `crc32` is written as stored in `self`).
    pub fn to_bytes(&self) -> [u8; HEADER_SIZE] {
        let mut b = [0u8; HEADER_SIZE];
        let mut put = |at: usize, bytes: &[u8]| {
            if let Some(dst) = b.get_mut(at..at + bytes.len()) {
                dst.copy_from_slice(bytes);
            }
        };
        put(0, &MAGIC);
        put(4, &FORMAT_VERSION.to_le_bytes());
        put(6, &(HEADER_SIZE as u16).to_le_bytes());
        put(8, &self.piece_count.to_le_bytes());
        put(12, &self.composer_count.to_le_bytes());
        put(16, &self.era_count.to_le_bytes());
        put(24, &self.off_pieces.to_le_bytes());
        put(28, &self.off_sorted.to_le_bytes());
        put(32, &self.off_composers.to_le_bytes());
        put(36, &self.off_composer_idx.to_le_bytes());
        put(40, &self.off_eras.to_le_bytes());
        put(44, &self.off_era_idx.to_le_bytes());
        put(48, &self.off_strings.to_le_bytes());
        put(52, &self.strings_len.to_le_bytes());
        put(56, &self.file_len.to_le_bytes());
        put(CRC_OFFSET, &self.crc32.to_le_bytes());
        b
    }
}
