//! `mrajg-lib` — manage the MRDB music library of an MRAJG.mp3 SD card.
//!
//! ```text
//! mrajg-lib build  <library.csv> <out.mrdb>   build a database from a CSV
//! mrajg-lib info   <db.mrdb>                  header, counts, size
//! mrajg-lib ls     <db.mrdb> [--composer N | --era N]   list pieces (N = group number from `info`)
//! mrajg-lib verify <db.mrdb>                  CRC + structure + ordering
//! mrajg-lib export <db.mrdb>                  write the library back out as CSV on stdout
//! ```
//! CSV columns (header row required, any order): `filepath,title,composer,era,performer,instrumentation,length`.
//! `composer` is used verbatim as the sort key, so write "Bach, Johann Sebastian" to sort by surname.
//! The legacy column name `piecename` (= title) is accepted so a `sqlite3 -csv` export of the old
//! `playerdb.db3` `library` table can be fed in unchanged.

mod csv;

use mrajg_store::{build, verify_full, Entry, GroupKind, ListKind, Store};
use std::process::ExitCode;

fn text(st: &Store<&[u8]>, off: u32) -> Result<String, String> {
    let n = st.str_len(off).map_err(|e| e.to_string())?;
    let mut b = vec![0u8; n];
    st.read_str(off, &mut b).map_err(|e| e.to_string())?;
    Ok(String::from_utf8_lossy(&b).into_owned())
}

fn entries_from_csv(src: &str) -> Result<Vec<Entry>, String> {
    let rows = csv::parse(src)?;
    let (head, body) = rows.split_first().ok_or("empty CSV")?;
    let col = |names: &[&str]| head.iter().position(|h| names.iter().any(|n| h.trim().eq_ignore_ascii_case(n)));
    let c_path = col(&["filepath", "path"]).ok_or("missing column `filepath`")?;
    let c_title = col(&["title", "piecename"]).ok_or("missing column `title` (or `piecename`)")?;
    let c_comp = col(&["composer"]);
    let c_era = col(&["era"]);
    let c_perf = col(&["performer"]);
    let c_inst = col(&["instrumentation"]);
    let c_len = col(&["length", "length_s"]);
    let mut out = Vec::new();
    for (i, r) in body.iter().enumerate() {
        let get = |c: Option<usize>| c.and_then(|c| r.get(c)).map(|s| s.trim().to_owned()).unwrap_or_default();
        let length_s = match get(c_len).as_str() {
            "" => 0,
            s => s.parse::<u32>().map_err(|_| format!("row {}: length `{s}` is not a whole number of seconds", i + 2))?,
        };
        let unk = |s: String, d: &str| if s.is_empty() { d.to_owned() } else { s };
        out.push(Entry {
            path: get(Some(c_path)),
            title: get(Some(c_title)),
            composer: unk(get(c_comp), "Unknown"),
            era: unk(get(c_era), "Unknown"),
            performer: get(c_perf),
            instrumentation: get(c_inst),
            length_s,
        });
    }
    Ok(out)
}

fn run(args: &[String]) -> Result<(), String> {
    let a: Vec<&str> = args.iter().map(String::as_str).collect();
    match a.as_slice() {
        ["build", input, output] => {
            let src = std::fs::read_to_string(input).map_err(|e| format!("{input}: {e}"))?;
            let entries = entries_from_csv(&src)?;
            let img = build(&entries).map_err(|e| e.to_string())?;
            std::fs::write(output, &img).map_err(|e| format!("{output}: {e}"))?;
            let crc = Store::open(&img[..]).map_err(|e| e.to_string())?.header().crc32;
            println!("{output}: {} pieces, {} bytes, crc {crc:08x}", entries.len(), img.len());
            Ok(())
        }
        ["info", db] => {
            let img = std::fs::read(db).map_err(|e| format!("{db}: {e}"))?;
            let st = Store::open(&img[..]).map_err(|e| e.to_string())?;
            let h = st.header();
            println!("{db}: MRDB v{}  {} bytes  crc {:08x}", mrajg_store::FORMAT_VERSION, h.file_len, h.crc32);
            println!("pieces: {}", h.piece_count);
            for (kind, label) in [(GroupKind::Composer, "composers"), (GroupKind::Era, "eras")] {
                println!("{label}: {}", st.group_count(kind));
                for g in 0..st.group_count(kind) {
                    let grp = st.group(kind, g).map_err(|e| e.to_string())?;
                    println!("  {g:>3}  {:<32} {} pieces", text(&st, grp.name_off)?, grp.count);
                }
            }
            Ok(())
        }
        ["ls", db, rest @ ..] => {
            let img = std::fs::read(db).map_err(|e| format!("{db}: {e}"))?;
            let st = Store::open(&img[..]).map_err(|e| e.to_string())?;
            let list = match rest {
                [] => ListKind::All,
                ["--composer", n] => ListKind::Composer(n.parse().map_err(|_| "bad group number")?),
                ["--era", n] => ListKind::Era(n.parse().map_err(|_| "bad group number")?),
                _ => return Err("usage: ls <db> [--composer N | --era N]".into()),
            };
            for r in 0..st.list_len(list).map_err(|e| e.to_string())? {
                let id = st.list_id(list, r).map_err(|e| e.to_string())?;
                let p = st.piece(id).map_err(|e| e.to_string())?;
                let comp = st.group(GroupKind::Composer, p.composer_id).map_err(|e| e.to_string())?;
                println!("{r:>5}  #{id:<5} {:<20} {}  [{}s]", text(&st, comp.name_off)?, text(&st, p.title_off)?, p.length_s);
            }
            Ok(())
        }
        ["verify", db] => {
            let img = std::fs::read(db).map_err(|e| format!("{db}: {e}"))?;
            verify_full(&img).map_err(|e| e.to_string())?;
            println!("{db}: OK (crc, structure, ordering)");
            Ok(())
        }
        ["export", db] => {
            let img = std::fs::read(db).map_err(|e| format!("{db}: {e}"))?;
            let st = Store::open(&img[..]).map_err(|e| e.to_string())?;
            println!("filepath,title,composer,era,performer,instrumentation,length");
            for r in 0..st.piece_count() {
                let id = st.list_id(ListKind::All, r).map_err(|e| e.to_string())?;
                let p = st.piece(id).map_err(|e| e.to_string())?;
                let comp = st.group(GroupKind::Composer, p.composer_id).map_err(|e| e.to_string())?;
                let era = st.group(GroupKind::Era, p.era_id).map_err(|e| e.to_string())?;
                let f = [text(&st, p.path_off)?, text(&st, p.title_off)?, text(&st, comp.name_off)?, text(&st, era.name_off)?, text(&st, p.performer_off)?, text(&st, p.instrumentation_off)?];
                let q: Vec<String> = f.iter().map(|s| csv::quote(s)).collect();
                println!("{},{}", q.join(","), p.length_s);
            }
            Ok(())
        }
        _ => Err(include_str!("usage.txt").trim_end().to_owned()),
    }
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("{e}");
            ExitCode::from(2)
        }
    }
}
