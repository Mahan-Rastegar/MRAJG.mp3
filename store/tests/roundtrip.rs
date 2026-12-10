#![allow(missing_docs, clippy::unwrap_used, clippy::expect_used, clippy::indexing_slicing, clippy::panic)]
use mrajg_store::*;

fn e(path: &str, title: &str, composer: &str, era: &str, len: u32) -> Entry {
    Entry {
        path: path.into(),
        title: title.into(),
        composer: composer.into(),
        era: era.into(),
        performer: "Perf".into(),
        instrumentation: "Piano".into(),
        length_s: len,
    }
}

fn sample() -> Vec<Entry> {
    vec![
        e("/m/c.mp3", "Nocturne Op. 9 No. 2", "Chopin", "Romantic", 270),
        e("/m/a.mp3", "Goldberg Variations", "Bach", "Baroque", 4500),
        e("/m/b.mp3", "Cello Suite No. 1", "Bach", "Baroque", 1080),
        e("/m/d.mp3", "Piano Sonata No. 14", "Beethoven", "Classical", 900),
        e("/m/e.mp3", "Gymnopédie No. 1", "Satie", "Modern", 190),
        e("/m/f.mp3", "Cello Suite No. 1", "Bach", "Baroque", 1090), // duplicate title, different file
        e("/m/g.mp3", "Clair de lune", "Debussy", "Impressionist", 300),
    ]
}

fn text(st: &Store<&[u8]>, off: u32) -> String {
    let mut b = [0u8; 128];
    let n = st.read_str(off, &mut b).unwrap();
    String::from_utf8(b[..n].to_vec()).unwrap()
}

#[test]
fn crc_check_value() {
    assert_eq!(crc32(b"123456789"), 0xCBF4_3926);
    assert_eq!(crc32(b""), 0);
}

#[test]
fn roundtrip_paging_and_groups() {
    let img = build(&sample()).unwrap();
    let st = Store::open(&img[..]).unwrap();
    st.verify().unwrap();
    assert_eq!(st.piece_count(), 7);
    // canonical order: Bach (3, by title then path), Beethoven, Chopin, Debussy, Satie
    let titles: Vec<String> =
        (0..7).map(|r| text(&st, st.piece(st.list_id(ListKind::All, r).unwrap()).unwrap().title_off)).collect();
    assert_eq!(
        titles,
        ["Cello Suite No. 1", "Cello Suite No. 1", "Goldberg Variations", "Piano Sonata No. 14", "Nocturne Op. 9 No. 2", "Clair de lune", "Gymnopédie No. 1"]
    );
    // composers alphabetical
    let comps: Vec<String> = (0..st.group_count(GroupKind::Composer))
        .map(|g| text(&st, st.group(GroupKind::Composer, g).unwrap().name_off))
        .collect();
    assert_eq!(comps, ["Bach", "Beethoven", "Chopin", "Debussy", "Satie"]);
    // eras chronological, not alphabetical
    let eras: Vec<String> = (0..st.group_count(GroupKind::Era))
        .map(|g| text(&st, st.group(GroupKind::Era, g).unwrap().name_off))
        .collect();
    assert_eq!(eras, ["Baroque", "Classical", "Romantic", "Impressionist", "Modern"]);
    // Bach has 3 pieces, all Bach
    assert_eq!(st.list_len(ListKind::Composer(0)).unwrap(), 3);
    for r in 0..3 {
        let p = st.piece(st.list_id(ListKind::Composer(0), r).unwrap()).unwrap();
        assert_eq!(text(&st, st.group(GroupKind::Composer, p.composer_id).unwrap().name_off), "Bach");
    }
    // duplicate titles stay distinguishable by id/path
    let p0 = st.piece(st.list_id(ListKind::All, 0).unwrap()).unwrap();
    let p1 = st.piece(st.list_id(ListKind::All, 1).unwrap()).unwrap();
    assert_ne!(text(&st, p0.path_off), text(&st, p1.path_off));
    // out of range
    assert_eq!(st.list_id(ListKind::All, 7), Err(Error::OutOfRange));
    assert_eq!(st.list_id(ListKind::Composer(9), 0), Err(Error::OutOfRange));
    assert_eq!(st.piece(7), Err(Error::OutOfRange));
}

#[test]
fn build_is_order_independent_and_deterministic() {
    let mut s = sample();
    let a = build(&s).unwrap();
    s.reverse();
    assert_eq!(a, build(&s).unwrap());
}

#[test]
fn empty_library_is_valid() {
    let img = build(&[]).unwrap();
    let st = Store::open(&img[..]).unwrap();
    st.verify().unwrap();
    assert_eq!(st.piece_count(), 0);
    assert_eq!(st.list_id(ListKind::All, 0), Err(Error::OutOfRange));
}

#[test]
fn utf8_truncation_never_splits_a_character() {
    let img = build(&[e("/a.mp3", "Dvořák – Rusalka", "Dvořák", "Romantic", 1)]).unwrap();
    let st = Store::open(&img[..]).unwrap();
    let p = st.piece(0).unwrap();
    let full = text(&st, p.title_off);
    assert_eq!(full, "Dvořák – Rusalka");
    for cap in 0..=full.len() + 2 {
        let mut b = vec![0u8; cap];
        let n = st.read_str(p.title_off, &mut b).unwrap();
        assert!(n <= cap);
        assert!(std::str::from_utf8(&b[..n]).is_ok(), "cap {cap} split a char");
        assert!(full.as_bytes().starts_with(&b[..n]));
    }
}

#[test]
fn builder_rejects_bad_input() {
    assert!(matches!(build(&[e("", "t", "c", "e", 1)]), Err(BuildError::MissingField(1, "path"))));
    assert!(matches!(build(&[e("p", "", "c", "e", 1)]), Err(BuildError::MissingField(1, "title"))));
    let long = "x".repeat(2000);
    assert!(matches!(build(&[e("p", &long, "c", "e", 1)]), Err(BuildError::StringTooLong(1, "title"))));
}

#[test]
fn truncated_files_are_rejected() {
    let img = build(&sample()).unwrap();
    for cut in [0, 3, 10, 63, 64, img.len() / 2, img.len() - 1] {
        assert!(Store::open(&img[..cut]).is_err(), "cut at {cut}");
    }
    let mut bad = img.clone();
    bad[0] = b'X';
    assert_eq!(Store::open(&bad[..]).unwrap_err(), Error::BadMagic);
    let mut bad = img.clone();
    bad[4] = 9;
    assert_eq!(Store::open(&bad[..]).unwrap_err(), Error::BadVersion);
}

/// Flip every single byte of the image: opening/verifying/querying must never panic, and `verify`
/// must always report an error (CRC-32 detects every single-byte change).
#[test]
fn every_single_byte_corruption_is_detected_and_harmless() {
    let img = build(&sample()).unwrap();
    for i in 0..img.len() {
        for flip in [0x01u8, 0x80, 0xFF] {
            let mut bad = img.clone();
            bad[i] ^= flip;
            if let Ok(st) = Store::open(&bad[..]) {
                assert!(st.verify().is_err(), "byte {i} ^ {flip:#x} went undetected");
                // exercise every accessor on the corrupt image: Result or Ok, never a panic
                let mut buf = [0u8; 16];
                for id in 0..st.piece_count().min(64) {
                    if let Ok(p) = st.piece(id) {
                        let _ = st.read_str(p.title_off, &mut buf);
                        let _ = st.read_str(p.path_off, &mut buf);
                    }
                }
                for r in 0..st.piece_count().min(64) {
                    let _ = st.list_id(ListKind::All, r);
                    let _ = st.list_id(ListKind::Composer(0), r);
                    let _ = st.list_id(ListKind::Era(0), r);
                }
                for g in 0..st.group_count(GroupKind::Composer).min(16) {
                    let _ = st.group(GroupKind::Composer, g);
                }
            }
        }
    }
}

#[test]
fn large_library_pages_consistently() {
    let mut v = Vec::new();
    for i in 0..3000u32 {
        v.push(e(&format!("/m/{i}.mp3"), &format!("Piece {i:05}"), &format!("Composer {}", i % 37), ["Baroque", "Classical", "Romantic"][(i % 3) as usize], 60 + i));
    }
    let img = build(&v).unwrap();
    let st = Store::open(&img[..]).unwrap();
    st.verify().unwrap();
    let mut total = 0;
    for g in 0..st.group_count(GroupKind::Composer) {
        total += st.list_len(ListKind::Composer(g)).unwrap();
    }
    assert_eq!(total, 3000);
    println!("3000 pieces -> {} bytes", img.len());
}
