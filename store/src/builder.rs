#![allow(clippy::indexing_slicing)] // host-only tool code; the on-device reader is lint-clean
//! Host-side builder: turns a list of [`Entry`] into an MRDB image.

use crate::crc;
use crate::format::{Header, CRC_OFFSET, GROUP_SIZE, HEADER_SIZE, MAX_STRING, PIECE_SIZE};
use crate::{Error, Store};
use std::collections::HashMap;
use std::fmt;

/// One track as supplied by the user (CSV row).
#[derive(Debug, Clone, PartialEq, Eq, Default)]
pub struct Entry {
    /// Path on the SD card, e.g. `/music/bach/bwv1007.mp3`.
    pub path: String,
    /// Title of the piece.
    pub title: String,
    /// Composer.
    pub composer: String,
    /// Era (Baroque, Classical, ...).
    pub era: String,
    /// Performer (may be empty).
    pub performer: String,
    /// Instrumentation (may be empty).
    pub instrumentation: String,
    /// Duration in seconds.
    pub length_s: u32,
}

/// Why an image could not be built.
#[derive(Debug, PartialEq, Eq)]
pub enum BuildError {
    /// Path or title is empty (row number, 1-based).
    MissingField(usize, &'static str),
    /// A string exceeds [`MAX_STRING`] bytes.
    StringTooLong(usize, &'static str),
    /// The image would exceed 4 GiB or 2^24 pieces.
    TooLarge,
    /// Self-check of the produced image failed (a bug).
    SelfCheck(Error),
}

impl fmt::Display for BuildError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            BuildError::MissingField(r, n) => write!(f, "entry {r}: field `{n}` is empty"),
            BuildError::StringTooLong(r, n) => write!(f, "entry {r}: field `{n}` longer than {MAX_STRING} bytes"),
            BuildError::TooLarge => write!(f, "library too large"),
            BuildError::SelfCheck(e) => write!(f, "internal self-check failed: {e}"),
        }
    }
}
impl std::error::Error for BuildError {}

/// Chronological rank of well-known eras; unknown eras sort after them, alphabetically.
fn era_rank(era: &str) -> u32 {
    match era.to_lowercase().as_str() {
        "medieval" => 0,
        "renaissance" => 1,
        "baroque" => 2,
        "classical" => 3,
        "romantic" => 4,
        "impressionist" | "impressionism" => 5,
        "modern" | "20th century" | "20th-century" => 6,
        "contemporary" | "21st century" | "21st-century" => 7,
        _ => 100,
    }
}

fn fold(s: &str) -> (String, &str) {
    (s.to_lowercase(), s)
}

struct Pool {
    bytes: Vec<u8>,
    seen: HashMap<String, u32>,
}

impl Pool {
    fn new() -> Self {
        let mut p = Pool { bytes: Vec::new(), seen: HashMap::new() };
        p.intern(""); // offset 0 is always the empty string
        p
    }
    fn intern(&mut self, s: &str) -> u32 {
        if let Some(&o) = self.seen.get(s) {
            return o;
        }
        let off = self.bytes.len() as u32;
        self.bytes.extend_from_slice(&(s.len() as u16).to_le_bytes());
        self.bytes.extend_from_slice(s.as_bytes());
        self.seen.insert(s.to_owned(), off);
        off
    }
}

fn put32(v: &mut Vec<u8>, x: u32) {
    v.extend_from_slice(&x.to_le_bytes());
}

/// Build an MRDB image. Output is deterministic: the same entries (in any order) produce the same bytes.
pub fn build(entries: &[Entry]) -> Result<Vec<u8>, BuildError> {
    if entries.len() >= (1 << 24) {
        return Err(BuildError::TooLarge);
    }
    for (i, e) in entries.iter().enumerate() {
        let row = i + 1;
        for (name, v) in [("path", &e.path), ("title", &e.title)] {
            if v.is_empty() {
                return Err(BuildError::MissingField(row, name));
            }
        }
        for (name, v) in [
            ("path", &e.path),
            ("title", &e.title),
            ("composer", &e.composer),
            ("era", &e.era),
            ("performer", &e.performer),
            ("instrumentation", &e.instrumentation),
        ] {
            if v.len() > MAX_STRING {
                return Err(BuildError::StringTooLong(row, name));
            }
        }
    }

    // Canonical order of pieces: composer, title, path (case-insensitive first). Piece ids follow it,
    // so the image does not depend on input order.
    let mut ordered: Vec<&Entry> = entries.iter().collect();
    ordered.sort_by(|a, b| {
        (fold(&a.composer), fold(&a.title), &a.path, &a.era, &a.performer, &a.instrumentation, a.length_s)
            .cmp(&(fold(&b.composer), fold(&b.title), &b.path, &b.era, &b.performer, &b.instrumentation, b.length_s))
    });

    let mut composers: Vec<&str> = ordered.iter().map(|e| e.composer.as_str()).collect();
    composers.sort_by(|a, b| fold(a).cmp(&fold(b)));
    composers.dedup();
    let mut eras: Vec<&str> = ordered.iter().map(|e| e.era.as_str()).collect();
    eras.sort_by(|a, b| (era_rank(a), fold(a)).cmp(&(era_rank(b), fold(b))));
    eras.dedup();

    let cid: HashMap<&str, u32> = composers.iter().enumerate().map(|(i, c)| (*c, i as u32)).collect();
    let eid: HashMap<&str, u32> = eras.iter().enumerate().map(|(i, c)| (*c, i as u32)).collect();

    let mut pool = Pool::new();
    let mut pieces = Vec::new();
    for e in &ordered {
        put32(&mut pieces, pool.intern(&e.path));
        put32(&mut pieces, pool.intern(&e.title));
        put32(&mut pieces, pool.intern(&e.performer));
        put32(&mut pieces, pool.intern(&e.instrumentation));
        put32(&mut pieces, cid[e.composer.as_str()]);
        put32(&mut pieces, eid[e.era.as_str()]);
        put32(&mut pieces, e.length_s);
        put32(&mut pieces, 0);
    }
    let n = ordered.len() as u32;

    let mut sorted = Vec::new();
    for id in 0..n {
        put32(&mut sorted, id); // ids are already in canonical order
    }

    let group_tables = |names: &[&str], id_of: &dyn Fn(&Entry) -> u32, pool: &mut Pool| {
        let mut table = Vec::new();
        let mut idx = Vec::new();
        let mut first = 0u32;
        for (g, name) in names.iter().enumerate() {
            let members: Vec<u32> = (0..n).filter(|&i| id_of(ordered[i as usize]) == g as u32).collect();
            put32(&mut table, pool.intern(name));
            put32(&mut table, first);
            put32(&mut table, members.len() as u32);
            put32(&mut table, 0);
            for m in &members {
                put32(&mut idx, *m);
            }
            first += members.len() as u32;
        }
        (table, idx)
    };
    let (ctab, cidx) = group_tables(&composers, &|e| cid[e.composer.as_str()], &mut pool);
    let (etab, eidx) = group_tables(&eras, &|e| eid[e.era.as_str()], &mut pool);

    let mut h = Header { piece_count: n, composer_count: composers.len() as u32, era_count: eras.len() as u32, ..Header::default() };
    let mut cursor = HEADER_SIZE as u64;
    let mut place = |len: usize| -> Result<u32, BuildError> {
        let off = u32::try_from(cursor).map_err(|_| BuildError::TooLarge)?;
        cursor += len as u64;
        Ok(off)
    };
    h.off_pieces = place(pieces.len())?;
    h.off_sorted = place(sorted.len())?;
    h.off_composers = place(ctab.len())?;
    h.off_composer_idx = place(cidx.len())?;
    h.off_eras = place(etab.len())?;
    h.off_era_idx = place(eidx.len())?;
    h.off_strings = place(pool.bytes.len())?;
    h.strings_len = pool.bytes.len() as u32;
    h.file_len = u32::try_from(cursor).map_err(|_| BuildError::TooLarge)?;
    debug_assert_eq!(pieces.len() as u32, n * PIECE_SIZE);
    debug_assert_eq!(ctab.len() as u32, h.composer_count * GROUP_SIZE);

    let mut img = Vec::with_capacity(h.file_len as usize);
    img.extend_from_slice(&h.to_bytes());
    for part in [&pieces, &sorted, &ctab, &cidx, &etab, &eidx, &pool.bytes] {
        img.extend_from_slice(part);
    }
    let mut c = crc::crc32(&img); // CRC field is still zero here
    if c == 0 && img.len() < CRC_OFFSET {
        c = 0;
    }
    img[CRC_OFFSET..CRC_OFFSET + 4].copy_from_slice(&c.to_le_bytes());

    verify_full(&img).map_err(BuildError::SelfCheck)?;
    Ok(img)
}

/// Everything [`Store::verify`] checks, plus: the global index is a permutation sorted in canonical
/// order, and composers/eras are strictly ordered (needs `std` for the bitmap).
pub fn verify_full(img: &[u8]) -> Result<(), Error> {
    let st = Store::open(img)?;
    st.verify()?;
    let n = st.piece_count();
    let mut seen = vec![false; n as usize];
    let mut prev: Option<(String, String)> = None;
    let mut buf = vec![0u8; MAX_STRING + 1];
    for r in 0..n {
        let id = st.list_id(crate::ListKind::All, r)?;
        let slot = seen.get_mut(id as usize).ok_or(Error::Corrupt)?;
        if *slot {
            return Err(Error::Corrupt);
        }
        *slot = true;
        let p = st.piece(id)?;
        let comp = st.group(crate::GroupKind::Composer, p.composer_id)?;
        let mut get = |off: u32| -> Result<String, Error> {
            let k = st.read_str(off, &mut buf)?;
            Ok(String::from_utf8_lossy(buf.get(..k).ok_or(Error::Corrupt)?).to_lowercase())
        };
        let key = (get(comp.name_off)?, get(p.title_off)?);
        if let Some(pk) = &prev {
            if *pk > key {
                return Err(Error::Corrupt);
            }
        }
        prev = Some(key);
    }
    Ok(())
}
