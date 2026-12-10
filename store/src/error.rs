/// Everything that can go wrong while reading an MRDB image.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(i32)]
pub enum Error {
    /// The underlying byte source failed.
    Io = -1,
    /// The first four bytes are not `MRDB`.
    BadMagic = -2,
    /// Unsupported format version or header size.
    BadVersion = -3,
    /// A section lies (partly) outside the file, or the file is shorter than its header claims.
    Truncated = -4,
    /// Internal cross-references are inconsistent.
    Corrupt = -5,
    /// An index argument (piece id, group id, rank) is out of range.
    OutOfRange = -6,
    /// The CRC-32 does not match.
    Crc = -7,
}

impl Error {
    /// Stable numeric code used by the C ABI (0 is success, errors are negative).
    pub const fn code(self) -> i32 {
        self as i32
    }
}

impl core::fmt::Display for Error {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str(match self {
            Error::Io => "i/o error",
            Error::BadMagic => "not an MRDB file",
            Error::BadVersion => "unsupported MRDB version",
            Error::Truncated => "file truncated or section out of bounds",
            Error::Corrupt => "inconsistent structure",
            Error::OutOfRange => "index out of range",
            Error::Crc => "checksum mismatch",
        })
    }
}

#[cfg(feature = "std")]
impl std::error::Error for Error {}
