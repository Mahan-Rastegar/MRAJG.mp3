//! Minimal RFC-4180 CSV reader/writer (quotes, doubled quotes, embedded commas/newlines, CRLF, BOM).

/// Parse `text` into rows of fields. Blank lines are skipped.
pub fn parse(text: &str) -> Result<Vec<Vec<String>>, String> {
    let text = text.strip_prefix('\u{feff}').unwrap_or(text);
    let mut rows = Vec::new();
    let mut row: Vec<String> = Vec::new();
    let mut field = String::new();
    let mut in_quotes = false;
    let mut field_started = false;
    let mut chars = text.chars().peekable();
    let mut line = 1usize;
    while let Some(c) = chars.next() {
        if in_quotes {
            match c {
                '"' if chars.peek() == Some(&'"') => {
                    field.push('"');
                    chars.next();
                }
                '"' => in_quotes = false,
                '\n' => {
                    line += 1;
                    field.push(c);
                }
                _ => field.push(c),
            }
            continue;
        }
        match c {
            '"' if !field_started => {
                in_quotes = true;
                field_started = true;
            }
            ',' => {
                row.push(std::mem::take(&mut field));
                field_started = false;
            }
            '\r' => {}
            '\n' => {
                line += 1;
                row.push(std::mem::take(&mut field));
                field_started = false;
                if !(row.len() == 1 && row[0].is_empty()) {
                    rows.push(std::mem::take(&mut row));
                } else {
                    row.clear();
                }
            }
            _ => {
                field.push(c);
                field_started = true;
            }
        }
    }
    if in_quotes {
        return Err(format!("unterminated quoted field (started before line {line})"));
    }
    if field_started || !field.is_empty() || !row.is_empty() {
        row.push(field);
        if !(row.len() == 1 && row[0].is_empty()) {
            rows.push(row);
        }
    }
    Ok(rows)
}

/// Quote a field if needed.
pub fn quote(s: &str) -> String {
    if s.contains([',', '"', '\n', '\r']) || s.starts_with(' ') || s.ends_with(' ') {
        format!("\"{}\"", s.replace('"', "\"\""))
    } else {
        s.to_owned()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn plain_quoted_and_crlf() {
        let r = parse("a,b,c\r\n1,\"x,y\",\"he said \"\"hi\"\"\"\r\n\r\n3,,\n").unwrap();
        assert_eq!(r, vec![vec!["a", "b", "c"], vec!["1", "x,y", "he said \"hi\""], vec!["3", "", ""]]);
    }
    #[test]
    fn embedded_newline_and_bom_and_no_trailing_newline() {
        let r = parse("\u{feff}a,\"l1\nl2\"\nz,y").unwrap();
        assert_eq!(r, vec![vec!["a", "l1\nl2"], vec!["z", "y"]]);
    }
    #[test]
    fn unterminated_quote_is_an_error() {
        assert!(parse("a,\"oops\n").is_err());
    }
    #[test]
    fn quote_roundtrip() {
        for s in ["plain", "a,b", "q\"uote", " lead", "nl\nx", ""] {
            assert_eq!(parse(&format!("{}\n", quote(s))).unwrap_or_default().first().map(|r| r[0].clone()).unwrap_or_default(), s, "{s:?}");
        }
    }
}
