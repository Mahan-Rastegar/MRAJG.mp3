use std::process::Command;

fn bin() -> Command {
    Command::new(env!("CARGO_BIN_EXE_mrajg-lib"))
}

fn tmp(name: &str) -> std::path::PathBuf {
    let d = std::env::temp_dir().join(format!("mrajg-cli-{}", std::process::id()));
    std::fs::create_dir_all(&d).unwrap();
    d.join(name)
}

#[test]
fn build_info_ls_verify_export_roundtrip() {
    let csv = concat!(env!("CARGO_MANIFEST_DIR"), "/../../examples/library.csv");
    let db = tmp("lib.mrdb");
    let out = bin().args(["build", csv, db.to_str().unwrap()]).output().unwrap();
    assert!(out.status.success(), "{}", String::from_utf8_lossy(&out.stderr));
    assert!(String::from_utf8_lossy(&out.stdout).contains("12 pieces"));

    let info = bin().args(["info", db.to_str().unwrap()]).output().unwrap();
    let s = String::from_utf8_lossy(&info.stdout).into_owned();
    assert!(s.contains("pieces: 12") && s.contains("composers: 8") && s.contains("eras: 5"), "{s}");
    // eras chronological
    let baroque = s.find("Baroque").unwrap();
    assert!(baroque < s.find("Classical").unwrap() && s.find("Classical").unwrap() < s.find("Romantic").unwrap());

    assert!(bin().args(["verify", db.to_str().unwrap()]).status().unwrap().success());

    let ls = bin().args(["ls", db.to_str().unwrap(), "--composer", "0"]).output().unwrap();
    assert!(ls.status.success());
    assert_eq!(String::from_utf8_lossy(&ls.stdout).lines().count(), 3); // "Bach, Johann Sebastian" sorts first

    // export -> build -> identical image (the CSV is a faithful, canonical representation)
    let exp = bin().args(["export", db.to_str().unwrap()]).output().unwrap();
    let csv2 = tmp("exported.csv");
    std::fs::write(&csv2, &exp.stdout).unwrap();
    let db2 = tmp("lib2.mrdb");
    assert!(bin().args(["build", csv2.to_str().unwrap(), db2.to_str().unwrap()]).status().unwrap().success());
    assert_eq!(std::fs::read(&db).unwrap(), std::fs::read(&db2).unwrap());
}

#[test]
fn legacy_sqlite_export_header_is_accepted_and_errors_are_reported() {
    let csv = tmp("legacy.csv");
    std::fs::write(&csv, "composer,piecename,era,filepath,length\nBach,Air,Baroque,/a.mp3,300\n").unwrap();
    let db = tmp("legacy.mrdb");
    assert!(bin().args(["build", csv.to_str().unwrap(), db.to_str().unwrap()]).status().unwrap().success());

    std::fs::write(&csv, "filepath,title,length\n/a.mp3,T,abc\n").unwrap();
    let out = bin().args(["build", csv.to_str().unwrap(), db.to_str().unwrap()]).output().unwrap();
    assert_eq!(out.status.code(), Some(2));
    assert!(String::from_utf8_lossy(&out.stderr).contains("row 2"));

    // a damaged database must fail verification
    std::fs::write(&csv, "filepath,title\n/a.mp3,T\n").unwrap();
    assert!(bin().args(["build", csv.to_str().unwrap(), db.to_str().unwrap()]).status().unwrap().success());
    let mut img = std::fs::read(&db).unwrap();
    let last = img.len() - 1;
    img[last] ^= 0xFF;
    std::fs::write(&db, img).unwrap();
    assert!(!bin().args(["verify", db.to_str().unwrap()]).status().unwrap().success());
}
