//! Small JSON reader and writer.
use std::fmt::Write;

#[derive(Clone, Debug, PartialEq)]
pub enum J {
    Null,
    Bool(bool),
    Num(f64),
    Str(String),
    Arr(Vec<J>),
    Obj(Vec<(String, J)>),
}

static NOTHING: J = J::Null;

impl J {
    pub fn obj() -> J {
        J::Obj(Vec::new())
    }
    /// Adds a value, for building objects in one expression.
    pub fn with<V: Into<J>>(mut self, key: &str, value: V) -> J {
        self.set(key, value);
        self
    }
    pub fn set<V: Into<J>>(&mut self, key: &str, value: V) {
        if let J::Obj(list) = self {
            let value = value.into();
            match list.iter_mut().find(|(k, _)| k == key) {
                Some(found) => found.1 = value,
                None => list.push((key.to_string(), value)),
            }
        }
    }
    pub fn get(&self, key: &str) -> &J {
        match self {
            J::Obj(list) => list.iter().find(|(k, _)| k == key).map_or(&NOTHING, |(_, v)| v),
            _ => &NOTHING,
        }
    }
    pub fn has(&self, key: &str) -> bool {
        *self.get(key) != J::Null
    }
    pub fn str(&self, key: &str) -> &str {
        match self.get(key) {
            J::Str(s) => s,
            _ => "",
        }
    }
    pub fn int(&self, key: &str) -> i64 {
        self.get(key).as_int()
    }
    pub fn int_or(&self, key: &str, usual: i64) -> i64 {
        match self.get(key) {
            J::Num(_) => self.int(key),
            _ => usual,
        }
    }
    pub fn as_int(&self) -> i64 {
        match self {
            J::Num(n) if n.is_finite() => *n as i64,
            _ => 0,
        }
    }
    pub fn as_str(&self) -> &str {
        match self {
            J::Str(s) => s,
            _ => "",
        }
    }
    pub fn on(&self, key: &str) -> bool {
        *self.get(key) == J::Bool(true)
    }
    pub fn list(&self, key: &str) -> &[J] {
        match self.get(key) {
            J::Arr(list) => list,
            _ => &[],
        }
    }

    pub fn text(&self) -> String {
        let mut out = String::new();
        self.write(&mut out);
        out
    }
    fn write(&self, out: &mut String) {
        match self {
            J::Null => out.push_str("null"),
            J::Bool(b) => out.push_str(if *b { "true" } else { "false" }),
            J::Num(n) if !n.is_finite() => out.push('0'),
            J::Num(n) if n.fract() == 0.0 && n.abs() < 9e15 => {
                let _ = write!(out, "{}", *n as i64);
            }
            J::Num(n) => {
                let _ = write!(out, "{}", n);
            }
            J::Str(s) => quote(s, out),
            J::Arr(list) => {
                out.push('[');
                for (i, v) in list.iter().enumerate() {
                    if i > 0 {
                        out.push(',');
                    }
                    v.write(out);
                }
                out.push(']');
            }
            J::Obj(list) => {
                out.push('{');
                for (i, (k, v)) in list.iter().enumerate() {
                    if i > 0 {
                        out.push(',');
                    }
                    quote(k, out);
                    out.push(':');
                    v.write(out);
                }
                out.push('}');
            }
        }
    }

    pub fn parse(text: &str) -> Option<J> {
        let mut p = Parser { s: text.as_bytes(), at: 0 };
        let value = p.value(0)?;
        p.space();
        if p.at == p.s.len() {
            Some(value)
        } else {
            None
        }
    }
}

fn quote(s: &str, out: &mut String) {
    out.push('"');
    for c in s.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            c if (c as u32) < 0x20 => {
                let _ = write!(out, "\\u{:04x}", c as u32);
            }
            c => out.push(c),
        }
    }
    out.push('"');
}

struct Parser<'a> {
    s: &'a [u8],
    at: usize,
}

impl<'a> Parser<'a> {
    fn space(&mut self) {
        while self.at < self.s.len() && matches!(self.s[self.at], b' ' | b'\t' | b'\n' | b'\r') {
            self.at += 1;
        }
    }
    fn take(&mut self, word: &str) -> bool {
        if self.s[self.at..].starts_with(word.as_bytes()) {
            self.at += word.len();
            true
        } else {
            false
        }
    }
    fn value(&mut self, depth: usize) -> Option<J> {
        if depth > 24 {
            return None;
        }
        self.space();
        match *self.s.get(self.at)? {
            b'{' => {
                self.at += 1;
                let mut list = Vec::new();
                self.space();
                if self.take("}") {
                    return Some(J::Obj(list));
                }
                loop {
                    self.space();
                    let key = self.string()?;
                    self.space();
                    if !self.take(":") {
                        return None;
                    }
                    list.push((key, self.value(depth + 1)?));
                    self.space();
                    if self.take("}") {
                        return Some(J::Obj(list));
                    }
                    if !self.take(",") {
                        return None;
                    }
                }
            }
            b'[' => {
                self.at += 1;
                let mut list = Vec::new();
                self.space();
                if self.take("]") {
                    return Some(J::Arr(list));
                }
                loop {
                    list.push(self.value(depth + 1)?);
                    self.space();
                    if self.take("]") {
                        return Some(J::Arr(list));
                    }
                    if !self.take(",") {
                        return None;
                    }
                }
            }
            b'"' => self.string().map(J::Str),
            b't' if self.take("true") => Some(J::Bool(true)),
            b'f' if self.take("false") => Some(J::Bool(false)),
            b'n' if self.take("null") => Some(J::Null),
            b'-' | b'0'..=b'9' => {
                let from = self.at;
                while self.at < self.s.len() && matches!(self.s[self.at], b'-' | b'+' | b'.' | b'e' | b'E' | b'0'..=b'9') {
                    self.at += 1;
                }
                let n: f64 = std::str::from_utf8(&self.s[from..self.at]).ok()?.parse().ok()?;
                if n.is_finite() {
                    Some(J::Num(n))
                } else {
                    None
                }
            }
            _ => None,
        }
    }
    fn hex(&mut self) -> Option<u32> {
        let part = std::str::from_utf8(self.s.get(self.at..self.at + 4)?).ok()?;
        self.at += 4;
        u32::from_str_radix(part, 16).ok()
    }
    fn string(&mut self) -> Option<String> {
        if *self.s.get(self.at)? != b'"' {
            return None;
        }
        self.at += 1;
        let mut out = Vec::new();
        loop {
            let c = *self.s.get(self.at)?;
            self.at += 1;
            match c {
                b'"' => return String::from_utf8(out).ok(),
                b'\\' => {
                    let e = *self.s.get(self.at)?;
                    self.at += 1;
                    let c = match e {
                        b'n' => '\n',
                        b'r' => '\r',
                        b't' => '\t',
                        b'b' => '\u{8}',
                        b'f' => '\u{c}',
                        b'u' => {
                            let first = self.hex()?;
                            if (0xD800..0xDC00).contains(&first) {
                                if !self.take("\\u") {
                                    return None;
                                }
                                let second = self.hex()?;
                                if !(0xDC00..0xE000).contains(&second) {
                                    return None;
                                }
                                char::from_u32(0x10000 + ((first - 0xD800) << 10) + (second - 0xDC00))?
                            } else {
                                char::from_u32(first)?
                            }
                        }
                        b'"' | b'\\' | b'/' => e as char,
                        _ => return None,
                    };
                    let mut buffer = [0; 4];
                    out.extend_from_slice(c.encode_utf8(&mut buffer).as_bytes());
                }
                c if c < 0x20 => return None,
                c => out.push(c),
            }
        }
    }
}

macro_rules! number {
    ($($t:ty),*) => { $(impl From<$t> for J { fn from(n: $t) -> J { J::Num(n as f64) } })* };
}
number!(i64, i32, u32, u64, usize, f64);
impl From<bool> for J {
    fn from(b: bool) -> J {
        J::Bool(b)
    }
}
impl From<&str> for J {
    fn from(s: &str) -> J {
        J::Str(s.to_string())
    }
}
impl From<String> for J {
    fn from(s: String) -> J {
        J::Str(s)
    }
}
impl From<Vec<J>> for J {
    fn from(list: Vec<J>) -> J {
        J::Arr(list)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_and_writes() {
        let text = r#"{"a":1,"b":[true,null,-2.5],"c":"x\"\n\u1780\ud83d\ude00","d":{}}"#;
        let j = J::parse(text).unwrap();
        assert_eq!(j.int("a"), 1);
        assert_eq!(j.str("c"), "x\"\n\u{1780}\u{1F600}");
        assert_eq!(J::parse(&j.text()).unwrap(), j);
        for bad in ["", "{", "[1,]", "{\"a\"}", "nul", "\"\\ud800\"", "1 2", "\"\u{1}\"", "{\"a\":1e999}"] {
            assert!(J::parse(bad).is_none(), "{}", bad);
        }
        assert!(J::parse(&"[".repeat(100000)).is_none());
    }
}
