//! C ABI of the MRDB reader. This is the *only* crate of the workspace that contains `unsafe`;
//! the unsafe surface is: dereferencing the caller's pointers (null-checked) and calling the
//! caller's `read_at` callback. All format logic stays in the safe `mrajg-store` crate.
//!
//! Conventions: functions return `0` / a count on success and a negative [`mrajg_store::Error`]
//! code on failure (`-8` for a null argument). Strings are copied into caller buffers and always
//! NUL-terminated (truncated on a UTF-8 boundary if the buffer is small).

#![cfg_attr(not(test), no_std)]
#![allow(clippy::missing_safety_doc)]

use core::ffi::c_void;
use core::slice;
use mrajg_store::{Error, GroupKind, Header, ListKind, ReadAt, Store};

const ERR_NULL: i32 = -8;

/// Caller-provided byte source: `read_at(ctx, off, buf, len)` returns 0 on success.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct MrajgSource {
    pub ctx: *mut c_void,
    pub read_at: Option<unsafe extern "C" fn(ctx: *mut c_void, off: u32, buf: *mut u8, len: u32) -> i32>,
}

/// Open database handle. Plain data: may be copied or placed in static memory. `hdr` mirrors
/// `mrajg_store::Header` as an array so the C side needs no knowledge of its layout.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct MrajgDb {
    pub src: MrajgSource,
    pub hdr: [u32; 13],
}

impl ReadAt for MrajgSource {
    fn read_at(&self, off: u32, buf: &mut [u8]) -> Result<(), Error> {
        let f = self.read_at.ok_or(Error::Io)?;
        let len = u32::try_from(buf.len()).map_err(|_| Error::Io)?;
        // SAFETY: `buf` is a valid mutable slice of `len` bytes; the callback contract is to fill it.
        let rc = unsafe { f(self.ctx, off, buf.as_mut_ptr(), len) };
        if rc == 0 {
            Ok(())
        } else {
            Err(Error::Io)
        }
    }
}

fn hdr_to_arr(h: &Header) -> [u32; 13] {
    [
        h.piece_count, h.composer_count, h.era_count, h.off_pieces, h.off_sorted, h.off_composers,
        h.off_composer_idx, h.off_eras, h.off_era_idx, h.off_strings, h.strings_len, h.file_len, h.crc32,
    ]
}

fn arr_to_hdr(a: &[u32; 13]) -> Header {
    Header {
        piece_count: a[0], composer_count: a[1], era_count: a[2], off_pieces: a[3], off_sorted: a[4],
        off_composers: a[5], off_composer_idx: a[6], off_eras: a[7], off_era_idx: a[8], off_strings: a[9],
        strings_len: a[10], file_len: a[11], crc32: a[12],
    }
}

fn store(db: *const MrajgDb) -> Result<Store<MrajgSource>, i32> {
    // SAFETY: null-checked; the caller guarantees `db` points to an initialised MrajgDb.
    let db = unsafe { db.as_ref() }.ok_or(ERR_NULL)?;
    Ok(Store::from_parts(db.src, arr_to_hdr(&db.hdr)))
}

fn kind(k: u32) -> Result<GroupKind, i32> {
    match k {
        0 => Ok(GroupKind::Composer),
        1 => Ok(GroupKind::Era),
        _ => Err(Error::OutOfRange.code()),
    }
}

/// list kinds: 0 = all pieces, 1 = pieces of composer `arg`, 2 = pieces of era `arg`.
fn list(k: u32, arg: u32) -> Result<ListKind, i32> {
    match k {
        0 => Ok(ListKind::All),
        1 => Ok(ListKind::Composer(arg)),
        2 => Ok(ListKind::Era(arg)),
        _ => Err(Error::OutOfRange.code()),
    }
}

fn code<T>(r: Result<T, Error>) -> Result<T, i32> {
    r.map_err(Error::code)
}

/// Open the database behind `src`; fills `*out`. Returns 0 or a negative error code.
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_open(src: *const MrajgSource, out: *mut MrajgDb) -> i32 {
    let (Some(src), Some(out)) = (src.as_ref(), out.as_mut()) else { return ERR_NULL };
    match Store::open(*src) {
        Ok(st) => {
            *out = MrajgDb { src: *src, hdr: hdr_to_arr(st.header()) };
            0
        }
        Err(e) => e.code(),
    }
}

/// Full CRC and structure check (reads the whole file). 0 = intact.
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_verify(db: *const MrajgDb) -> i32 {
    match store(db).and_then(|s| code(s.verify())) {
        Ok(()) => 0,
        Err(e) => e,
    }
}

/// Number of pieces (0 on a null handle).
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_piece_count(db: *const MrajgDb) -> u32 {
    store(db).map(|s| s.piece_count()).unwrap_or(0)
}

/// Number of groups: `kind` 0 = composers, 1 = eras.
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_group_count(db: *const MrajgDb, kind_: u32) -> u32 {
    match (store(db), kind(kind_)) {
        (Ok(s), Ok(k)) => s.group_count(k),
        _ => 0,
    }
}

/// Copy the NUL-terminated name of a group into `buf`. Returns the byte length (without NUL) or an error.
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_group_name(db: *const MrajgDb, kind_: u32, gid: u32, buf: *mut u8, cap: u32) -> i32 {
    let r = (|| {
        let s = store(db)?;
        let g = code(s.group(kind(kind_)?, gid))?;
        copy_str(&s, g.name_off, buf, cap)
    })();
    r.unwrap_or_else(|e| e)
}

/// Length of list (`kind` 0 all, 1 composer `arg`, 2 era `arg`). Negative on error.
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_list_len(db: *const MrajgDb, kind_: u32, arg: u32) -> i64 {
    let r = (|| code(store(db)?.list_len(list(kind_, arg)?)))();
    match r {
        Ok(n) => i64::from(n),
        Err(e) => i64::from(e),
    }
}

/// Piece id at `rank` of the list; stores it in `*out_id`. 0 or negative error.
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_list_id(db: *const MrajgDb, kind_: u32, arg: u32, rank: u32, out_id: *mut u32) -> i32 {
    let Some(out) = out_id.as_mut() else { return ERR_NULL };
    match (|| code(store(db)?.list_id(list(kind_, arg)?, rank)))() {
        Ok(id) => {
            *out = id;
            0
        }
        Err(e) => e,
    }
}

/// Piece text fields.
pub const FIELD_TITLE: u32 = 0;
pub const FIELD_PATH: u32 = 1;
pub const FIELD_COMPOSER: u32 = 2;
pub const FIELD_ERA: u32 = 3;
pub const FIELD_PERFORMER: u32 = 4;
pub const FIELD_INSTRUMENTATION: u32 = 5;

/// Copy a text field of piece `id` (NUL-terminated). Returns its byte length or a negative error.
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_piece_field(db: *const MrajgDb, id: u32, field: u32, buf: *mut u8, cap: u32) -> i32 {
    let r = (|| {
        let s = store(db)?;
        let p = code(s.piece(id))?;
        let off = match field {
            FIELD_TITLE => p.title_off,
            FIELD_PATH => p.path_off,
            FIELD_PERFORMER => p.performer_off,
            FIELD_INSTRUMENTATION => p.instrumentation_off,
            FIELD_COMPOSER => code(s.group(GroupKind::Composer, p.composer_id))?.name_off,
            FIELD_ERA => code(s.group(GroupKind::Era, p.era_id))?.name_off,
            _ => return Err(Error::OutOfRange.code()),
        };
        copy_str(&s, off, buf, cap)
    })();
    r.unwrap_or_else(|e| e)
}

/// Duration of piece `id` in seconds; stores it in `*out`.
#[no_mangle]
pub unsafe extern "C" fn mrajg_db_piece_length(db: *const MrajgDb, id: u32, out: *mut u32) -> i32 {
    let Some(out) = out.as_mut() else { return ERR_NULL };
    match (|| code(store(db)?.piece(id)))() {
        Ok(p) => {
            *out = p.length_s;
            0
        }
        Err(e) => e,
    }
}

unsafe fn copy_str(s: &Store<MrajgSource>, off: u32, buf: *mut u8, cap: u32) -> Result<i32, i32> {
    if buf.is_null() || cap == 0 {
        return Err(ERR_NULL);
    }
    // SAFETY: caller guarantees `buf` points to `cap` writable bytes.
    let out = slice::from_raw_parts_mut(buf, cap as usize);
    let (body, _) = out.split_at_mut(out.len() - 1);
    let n = code(s.read_str(off, body))?;
    if let Some(t) = out.get_mut(n) {
        *t = 0;
    }
    Ok(n as i32)
}

/// `sizeof(MrajgDb)` as Rust sees it; the C test suite compares it with the C struct to catch ABI drift.
#[no_mangle]
pub extern "C" fn mrajg_abi_db_size() -> u32 {
    core::mem::size_of::<MrajgDb>() as u32
}

/// Only for freestanding builds (`--features panic-handler`): the code never panics (the store
/// crate denies panicking constructs), this just satisfies the linker.
#[cfg(all(not(test), feature = "panic-handler"))]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {}
}

/// Unwinding is never used (`panic = "abort"`), but the precompiled `core` references this symbol;
/// an empty definition satisfies the linker on hosted targets. (Not needed on bare-metal Xtensa/RISC-V builds.)
#[cfg(all(not(test), feature = "panic-handler"))]
#[no_mangle]
pub extern "C" fn rust_eh_personality() {}
