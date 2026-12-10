use crate::crc;
use crate::format::{GroupKind, Header, ListKind, CRC_OFFSET, GROUP_SIZE, HEADER_SIZE, PIECE_SIZE};
use crate::{Error, ReadAt};

/// One library entry. String fields are *offsets* into the string pool; resolve them with
/// [`Store::read_str`].
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Piece {
    /// File path on the SD card.
    pub path_off: u32,
    /// Title.
    pub title_off: u32,
    /// Performer.
    pub performer_off: u32,
    /// Instrumentation.
    pub instrumentation_off: u32,
    /// Composer group id.
    pub composer_id: u32,
    /// Era group id.
    pub era_id: u32,
    /// Duration in seconds.
    pub length_s: u32,
}

/// A composer or era: its name and the contiguous slice of the member index it owns.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Group {
    /// Name (offset into the string pool).
    pub name_off: u32,
    /// First position in the member index.
    pub first: u32,
    /// Number of members.
    pub count: u32,
}

/// Read-only view of an MRDB image behind a [`ReadAt`] source.
#[derive(Debug, Clone, Copy)]
pub struct Store<S> {
    src: S,
    hdr: Header,
}

fn le32(buf: &[u8], at: usize) -> Result<u32, Error> {
    let s = buf.get(at..at.checked_add(4).ok_or(Error::Corrupt)?).ok_or(Error::Corrupt)?;
    let a: [u8; 4] = s.try_into().map_err(|_| Error::Corrupt)?;
    Ok(u32::from_le_bytes(a))
}

impl<S: ReadAt> Store<S> {
    /// Open a source: parse and validate the header and make sure the last byte exists
    /// (cheap truncation check). Does not read the whole file; see [`Store::verify`].
    pub fn open(src: S) -> Result<Self, Error> {
        let mut raw = [0u8; HEADER_SIZE];
        src.read_at(0, &mut raw)?;
        let hdr = Header::parse(&raw)?;
        let mut last = [0u8; 1];
        src.read_at(hdr.file_len.checked_sub(1).ok_or(Error::Truncated)?, &mut last)
            .map_err(|_| Error::Truncated)?;
        Ok(Store { src, hdr })
    }

    /// Rebuild a store from a header that was already validated (the FFI keeps the header in C memory).
    pub fn from_parts(src: S, hdr: Header) -> Self {
        Store { src, hdr }
    }

    /// The validated header.
    pub fn header(&self) -> &Header {
        &self.hdr
    }

    /// Number of pieces.
    pub fn piece_count(&self) -> u32 {
        self.hdr.piece_count
    }

    /// Number of composers or eras.
    pub fn group_count(&self, kind: GroupKind) -> u32 {
        match kind {
            GroupKind::Composer => self.hdr.composer_count,
            GroupKind::Era => self.hdr.era_count,
        }
    }

    fn read_u32s<const N: usize>(&self, off: u64) -> Result<[u32; N], Error> {
        let off32 = u32::try_from(off).map_err(|_| Error::OutOfRange)?;
        // N is tiny (<= 8): stack buffer of N*4 bytes
        let mut raw = [0u8; 32];
        let bytes = raw.get_mut(..N * 4).ok_or(Error::OutOfRange)?;
        self.src.read_at(off32, bytes)?;
        let mut out = [0u32; N];
        for (i, slot) in out.iter_mut().enumerate() {
            *slot = le32(bytes, i * 4)?;
        }
        Ok(out)
    }

    /// Piece record `id`.
    pub fn piece(&self, id: u32) -> Result<Piece, Error> {
        if id >= self.hdr.piece_count {
            return Err(Error::OutOfRange);
        }
        let off = u64::from(self.hdr.off_pieces) + u64::from(id) * u64::from(PIECE_SIZE);
        let [path_off, title_off, performer_off, instrumentation_off, composer_id, era_id, length_s, _r] =
            self.read_u32s::<8>(off)?;
        if composer_id >= self.hdr.composer_count
            || era_id >= self.hdr.era_count
            || path_off >= self.hdr.strings_len
            || title_off >= self.hdr.strings_len
            || performer_off >= self.hdr.strings_len
            || instrumentation_off >= self.hdr.strings_len
        {
            return Err(Error::Corrupt);
        }
        Ok(Piece { path_off, title_off, performer_off, instrumentation_off, composer_id, era_id, length_s })
    }

    /// Composer or era `gid`.
    pub fn group(&self, kind: GroupKind, gid: u32) -> Result<Group, Error> {
        let (count, base) = match kind {
            GroupKind::Composer => (self.hdr.composer_count, self.hdr.off_composers),
            GroupKind::Era => (self.hdr.era_count, self.hdr.off_eras),
        };
        if gid >= count {
            return Err(Error::OutOfRange);
        }
        let off = u64::from(base) + u64::from(gid) * u64::from(GROUP_SIZE);
        let [name_off, first, cnt, _r] = self.read_u32s::<4>(off)?;
        let end = u64::from(first) + u64::from(cnt);
        if end > u64::from(self.hdr.piece_count) || name_off >= self.hdr.strings_len {
            return Err(Error::Corrupt);
        }
        Ok(Group { name_off, first, count: cnt })
    }

    /// Number of items in `list`.
    pub fn list_len(&self, list: ListKind) -> Result<u32, Error> {
        match list {
            ListKind::All => Ok(self.hdr.piece_count),
            ListKind::Composer(g) => Ok(self.group(GroupKind::Composer, g)?.count),
            ListKind::Era(g) => Ok(self.group(GroupKind::Era, g)?.count),
        }
    }

    /// Piece id at position `rank` of `list` (O(1): one 4-byte read).
    pub fn list_id(&self, list: ListKind, rank: u32) -> Result<u32, Error> {
        let (idx_base, pos) = match list {
            ListKind::All => {
                if rank >= self.hdr.piece_count {
                    return Err(Error::OutOfRange);
                }
                (self.hdr.off_sorted, rank)
            }
            ListKind::Composer(g) => {
                let grp = self.group(GroupKind::Composer, g)?;
                if rank >= grp.count {
                    return Err(Error::OutOfRange);
                }
                (self.hdr.off_composer_idx, grp.first + rank) // first+count <= piece_count (checked)
            }
            ListKind::Era(g) => {
                let grp = self.group(GroupKind::Era, g)?;
                if rank >= grp.count {
                    return Err(Error::OutOfRange);
                }
                (self.hdr.off_era_idx, grp.first + rank)
            }
        };
        let off = u64::from(idx_base) + u64::from(pos) * 4;
        let [id] = self.read_u32s::<1>(off)?;
        if id >= self.hdr.piece_count {
            return Err(Error::Corrupt);
        }
        Ok(id)
    }

    /// Byte length of the string at `off`.
    pub fn str_len(&self, off: u32) -> Result<usize, Error> {
        if u64::from(off) + 2 > u64::from(self.hdr.strings_len) {
            return Err(Error::OutOfRange);
        }
        let mut l = [0u8; 2];
        self.src.read_at(self.hdr.off_strings + off, &mut l)?;
        let len = usize::from(u16::from_le_bytes(l));
        if u64::from(off) + 2 + len as u64 > u64::from(self.hdr.strings_len) {
            return Err(Error::Corrupt);
        }
        Ok(len)
    }

    /// Copy the string at `off` into `out`, truncating on a UTF-8 character boundary if `out`
    /// is too small. Returns the number of bytes written (no terminator is added).
    pub fn read_str(&self, off: u32, out: &mut [u8]) -> Result<usize, Error> {
        let len = self.str_len(off)?;
        let start = self.hdr.off_strings + off + 2;
        let mut n = len.min(out.len());
        if let Some(dst) = out.get_mut(..n) {
            self.src.read_at(start, dst)?;
        }
        if n < len {
            // the first dropped byte; if it is a continuation byte we cut inside a character
            let mut next = [0u8; 1];
            self.src.read_at(start + n as u32, &mut next)?;
            let mut b = next.first().copied().unwrap_or(0);
            while n > 0 && (b & 0xC0) == 0x80 {
                n -= 1;
                b = out.get(n).copied().unwrap_or(0);
            }
        }
        Ok(n)
    }

    /// Verify the CRC-32 of the whole image. Reads it in 256-byte chunks, no allocation.
    pub fn verify_crc(&self) -> Result<(), Error> {
        let mut crc = 0xFFFF_FFFFu32;
        let mut off = 0u32;
        let mut buf = [0u8; 256];
        while off < self.hdr.file_len {
            let n = ((self.hdr.file_len - off) as usize).min(buf.len());
            let chunk = buf.get_mut(..n).ok_or(Error::Io)?;
            self.src.read_at(off, chunk)?;
            // zero the stored CRC field wherever it falls inside this chunk
            for i in 0..4u32 {
                let pos = (CRC_OFFSET as u32) + i;
                if pos >= off && pos < off + n as u32 {
                    if let Some(b) = chunk.get_mut((pos - off) as usize) {
                        *b = 0;
                    }
                }
            }
            crc = crc::update(crc, chunk);
            off += n as u32;
        }
        if !crc != self.hdr.crc32 {
            return Err(Error::Crc);
        }
        Ok(())
    }

    /// CRC plus a structural walk: every piece record, group record and index entry is
    /// range-checked, groups tile the member indices exactly, and every string is in bounds.
    /// O(n) reads, no allocation. (The builder additionally checks ordering and permutation.)
    pub fn verify(&self) -> Result<(), Error> {
        self.verify_crc()?;
        for id in 0..self.hdr.piece_count {
            let p = self.piece(id)?;
            for off in [p.path_off, p.title_off, p.performer_off, p.instrumentation_off] {
                self.str_len(off)?;
            }
            self.list_id(ListKind::All, id)?;
        }
        for kind in [GroupKind::Composer, GroupKind::Era] {
            let mut next = 0u32;
            for g in 0..self.group_count(kind) {
                let grp = self.group(kind, g)?;
                self.str_len(grp.name_off)?;
                if grp.first != next || grp.count == 0 {
                    return Err(Error::Corrupt);
                }
                next = next.checked_add(grp.count).ok_or(Error::Corrupt)?;
                for r in 0..grp.count {
                    let list = if kind == GroupKind::Composer { ListKind::Composer(g) } else { ListKind::Era(g) };
                    let id = self.list_id(list, r)?;
                    let p = self.piece(id)?;
                    let owner = if kind == GroupKind::Composer { p.composer_id } else { p.era_id };
                    if owner != g {
                        return Err(Error::Corrupt);
                    }
                }
            }
            if next != self.hdr.piece_count {
                return Err(Error::Corrupt);
            }
        }
        Ok(())
    }
}
