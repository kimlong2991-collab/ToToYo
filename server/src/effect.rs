//! Effects that the admin writes as code (GLSL). They run on the graphics chip of every phone, so before one is kept it is
//! read here: it must end for sure, it may use nothing but its own numbers, and it may not be too heavy.
//! The game has the other half: render/live_effects.cpp.
use std::collections::HashMap;

const MOST_TEXT: usize = 12_000;
const MOST_TURNS: u64 = 64;
/// Work for one point of a picture of 256 x 256, and for all lights together, that a weak phone can do 30 times a second.
const PAINT: u64 = 1500;
const SPARKS: u64 = 60_000;

/// How heavy it is, in percent of what is allowed.
#[derive(Debug, PartialEq)]
pub struct Weight {
    pub paint: Option<u64>,
    pub spark: Option<u64>,
}

const REFUSED: [&str; 30] = [
    "while", "do", "goto", "discard", "main", "uniform", "layout", "precision", "attribute", "varying", "buffer", "shared", "sampler2D", "sampler3D", "samplerCube", "sampler2DShadow", "sampler2DArray",
    "texture", "textureLod", "textureProj", "textureGrad", "textureSize", "texelFetch", "textureOffset", "invariant", "flat", "fragColor", "vPlace", "vColor", "vForm",
];
/// Work of the helpers and of what the chip has built in. Everything else that is called counts 2.
const WORK: [(&str, u64); 28] = [
    ("noise", 30), ("cloud", 130), ("hash", 7), ("hash2", 8), ("turn", 10), ("rainbow", 8), ("line", 14), ("glowing", 7), ("around", 14), ("sin", 4), ("cos", 4), ("tan", 6), ("asin", 6), ("acos", 6), ("atan", 8), ("pow", 6), ("exp", 4),
    ("exp2", 3), ("log", 4), ("log2", 3), ("sqrt", 3), ("inversesqrt", 3), ("length", 4), ("distance", 5), ("normalize", 5), ("smoothstep", 5), ("inverse", 60), ("reflect", 6),
];
const LONG: [&str; 20] = ["<<=", ">>=", "++", "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "==", "!=", "<=", ">=", "&&", "||", "^^", "<<"];
const WRITES: [&str; 11] = ["=", "++", "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^="];

fn is_name(t: &str) -> bool {
    t.starts_with(|c: char| c.is_ascii_alphabetic() || c == '_')
}

/// Words, numbers and signs, without the comments.
fn cut(code: &str) -> Result<Vec<&str>, String> {
    if let Some(c) = code.chars().find(|c| !(*c == '\n' || *c == '\r' || *c == '\t' || (' '..='~').contains(c))) {
        return Err(format!("This sign does not work in code: {}", c));
    }
    let mut out = Vec::new();
    let mut rest = code;
    loop {
        rest = rest.trim_start();
        if rest.is_empty() {
            return Ok(out);
        }
        if rest.starts_with("//") {
            rest = rest.find('\n').map_or("", |i| &rest[i..]);
            continue;
        }
        if rest.starts_with("/*") {
            rest = &rest[rest.find("*/").ok_or("A comment with /* has no end")? + 2..];
            continue;
        }
        let first = rest.as_bytes()[0];
        let length = if first.is_ascii_alphabetic() || first == b'_' {
            rest.bytes().take_while(|c| c.is_ascii_alphanumeric() || *c == b'_').count()
        } else if first.is_ascii_digit() || (first == b'.' && rest.as_bytes().get(1).map_or(false, |c| c.is_ascii_digit())) {
            let mut n = 0;
            let b = rest.as_bytes();
            while n < b.len() && (b[n].is_ascii_alphanumeric() || b[n] == b'.' || ((b[n] == b'+' || b[n] == b'-') && n > 0 && (b[n - 1] == b'e' || b[n - 1] == b'E'))) {
                n += 1;
            }
            n
        } else if let Some(l) = LONG.iter().find(|l| rest.starts_with(**l)) {
            l.len()
        } else if b"+-*/%=<>!?:;,.(){}[]&|^~".contains(&first) {
            1
        } else {
            return Err(format!("The sign {} is not allowed in an effect", first as char));
        };
        out.push(&rest[..length]);
        rest = &rest[length..];
    }
}

fn whole(t: &str) -> Option<u64> {
    t.parse::<u64>().ok()
}

/// The work of one function. Loops must have a fixed end.
fn work(name: &str, body: &[&str], known: &HashMap<&str, u64>) -> Result<u64, String> {
    let mut sum = 0u64;
    let mut open: Vec<u64> = vec![1]; // how often each open block runs
    let mut counters: Vec<(usize, &str)> = Vec::new();
    let mut i = 0;
    while i < body.len() {
        let t = body[i];
        let times = *open.last().unwrap_or(&1);
        match t {
            "for" => {
                let h = body.get(i + 1..i + 15).ok_or("A loop is not complete")?;
                let (count, long) = match h {
                    ["(", "int", n, "=", from, ";", m, sign @ ("<" | "<="), to, ";", a, b, ")", "{"] if n == m && ((a == n && *b == "++") || (*a == "++" && b == n)) => {
                        let (from, to) = (whole(from).ok_or("A loop must begin with a number")?, whole(to).ok_or("A loop must end at a number, like i < 8")?);
                        counters.push((open.len() + 1, *n));
                        ((to + (*sign == "<=") as u64).saturating_sub(from), 14)
                    }
                    _ => return Err("Loops must look like this:  for (int i = 0; i < 8; i++) { ... }".into()),
                };
                if count > MOST_TURNS {
                    return Err(format!("A loop may run {} times at most", MOST_TURNS));
                }
                let count = count.max(1);
                open.push(times.saturating_mul(count));
                sum = sum.saturating_add(times.saturating_mul(count * 2));
                i += long + 1;
                continue;
            }
            "{" => open.push(times),
            "}" => {
                open.pop();
                counters.retain(|c| c.0 <= open.len());
            }
            _ if is_name(t) => {
                let after = body.get(i + 1).copied().unwrap_or("");
                let before = if i > 0 { body[i - 1] } else { "" };
                if before != "." && counters.iter().any(|c| c.1 == t) && (WRITES.contains(&after) || before == "++" || before == "--") {
                    return Err(format!("{} counts a loop, so it must not be changed inside", t));
                }
                if after == "(" {
                    if t == name {
                        return Err(format!("{} calls itself", name));
                    }
                    let cost = known.get(t).copied().or_else(|| WORK.iter().find(|w| w.0 == t).map(|w| w.1)).unwrap_or(2);
                    sum = sum.saturating_add(times.saturating_mul(cost));
                }
            }
            "[" => {
                if body.get(i + 2) == Some(&"]") && body.get(i + 1).and_then(|n| whole(n)).map_or(false, |n| n > 64) {
                    return Err("A list may have 64 places at most".into());
                }
                sum = sum.saturating_add(times);
            }
            "+" | "-" | "*" | "/" | "%" | "?" | "=" | "<" | ">" | "+=" | "-=" | "*=" | "/=" => sum = sum.saturating_add(times),
            _ => {}
        }
        i += 1;
    }
    Ok(sum.max(1))
}

/// The work of the function that the game calls.
fn read(code: &str, wanted: &str) -> Result<u64, String> {
    let t = cut(code)?;
    if let Some(bad) = t.iter().find(|w| REFUSED.contains(*w) || w.starts_with("gl_") || w.contains("__")) {
        return Err(format!("{} is not allowed in an effect", bad));
    }
    for w in t.windows(2) {
        if (w[0] == "out" || w[0] == "inout") && (w[1] == "int" || w[1] == "uint" || w[1].starts_with("ivec")) {
            return Err("Give whole numbers back with return, not with out".into());
        }
    }
    let mut known: HashMap<&str, u64> = HashMap::new();
    let mut i = 0;
    let mut before = "";
    while i < t.len() {
        match t[i] {
            "(" if is_name(before) => {
                let name = before;
                let end = i + t[i..].iter().position(|w| *w == ")").ok_or("A ) is missing")?;
                if t.get(end + 1) != Some(&"{") {
                    // vec3(...) of a constant is fine. A function that comes later could call in a circle.
                    if !t[..i].iter().rev().take_while(|w| **w != ";" && **w != "}").any(|w| *w == "=") {
                        return Err(format!("{}: write the whole function here, with {{ }}", name));
                    }
                    i = end + 1;
                    before = "";
                    continue;
                }
                let mut depth = 0i32;
                let mut stop = end + 1;
                loop {
                    match t.get(stop) {
                        Some(&"{") => depth += 1,
                        Some(&"}") => depth -= 1,
                        None => return Err("A } is missing".into()),
                        _ => {}
                    }
                    if depth == 0 {
                        break;
                    }
                    stop += 1;
                }
                if known.contains_key(name) || WORK.iter().any(|w| w.0 == name) {
                    return Err(format!("The name {} is used already", name));
                }
                if known.len() >= 24 {
                    return Err("24 functions at most".into());
                }
                let cost = work(name, &t[end + 2..stop], &known)?;
                known.insert(name, cost);
                i = stop + 1;
                before = "";
                continue;
            }
            "for" => return Err("A loop must be inside a function".into()),
            w => before = w,
        }
        i += 1;
    }
    known.get(wanted).copied().ok_or_else(|| format!("The function {} is missing", wanted))
}

/// Checks a whole file effects/NAME.txt.
pub fn check(text: &str) -> Result<Weight, String> {
    if text.len() > MOST_TEXT {
        return Err(format!("The code is too long: {} letters at most", MOST_TEXT));
    }
    let (mut paint, mut spark, mut size, mut count) = (None::<String>, None::<String>, 256u64, 60u64);
    let mut part = 0;
    for l in text.lines() {
        if l.starts_with("---") {
            part = if l.contains("paint") { 1 } else if l.contains("spark") { 2 } else { 3 };
            let place = if part == 1 { &mut paint } else { &mut spark };
            if part < 3 && place.replace(String::new()).is_some() {
                return Err("Each part may be there only once".into());
            }
            continue;
        }
        match part {
            0 => {
                let l = l.trim();
                if let Some(n) = l.strip_prefix("size=") {
                    size = whole(n).filter(|n| [64, 128, 256, 512].contains(n)).ok_or("size must be 64, 128, 256 or 512")?;
                } else if let Some(n) = l.strip_prefix("count=") {
                    count = whole(n).filter(|n| (1..=160).contains(n)).ok_or("count must be 1 to 160")?;
                } else if !(l.is_empty() || l.starts_with('#') || l.starts_with("name=")) {
                    return Err(format!("The first lines can only be name=, size= and count=, not: {}", l.chars().take(30).collect::<String>()));
                }
            }
            1 | 2 => {
                let place = if part == 1 { &mut paint } else { &mut spark };
                if let Some(p) = place {
                    p.push_str(l);
                    p.push('\n');
                }
            }
            _ => {}
        }
    }
    let has = |c: &Option<String>| c.as_deref().map_or(false, |c| !c.trim().is_empty());
    if !has(&paint) && !has(&spark) {
        return Err("It needs a picture (paint) or lights (spark)".into());
    }
    let mut w = Weight { paint: None, spark: None };
    if has(&paint) {
        let cost = read(paint.as_deref().unwrap_or(""), "paint").map_err(|e| format!("Picture: {}", e))?;
        w.paint = Some((cost.saturating_mul(size * size) / (256 * 256) * 100 / PAINT).max(1));
    }
    if has(&spark) {
        let cost = read(spark.as_deref().unwrap_or(""), "spark").map_err(|e| format!("Lights: {}", e))?;
        w.spark = Some((cost.saturating_mul(count) * 100 / SPARKS).max(1));
    }
    for (what, n) in [("picture", w.paint), ("lights", w.spark)] {
        if n.map_or(false, |n| n > 100) {
            return Err(format!("The {} are too heavy for phones: {} % of what is allowed. Use shorter loops, less cloud(), a smaller size or fewer lights.", what, n.unwrap_or(0)).replace("The picture are", "The picture is"));
        }
    }
    Ok(w)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn paint(body: &str) -> Result<Weight, String> {
        check(&format!("size=256\n--- paint\n{}\n", body))
    }

    #[test]
    fn good_ones() {
        let w = paint("// waves\nconst vec3 A = vec3(1.0, .5, 0.0);\nfloat f(vec2 p) { return sin(p.x * 9.0); }\nvec4 paint(vec2 p, float t, float k) { float s = 0.0; for (int i = 0; i < 6; i++) { s += f(p * float(i)); } return vec4(A * s, 1.0); }").unwrap();
        assert!(w.paint.unwrap() < 20 && w.spark.is_none());
        assert!(check("count=80\n--- spark\nvoid spark(float n, float t, float k, inout Spark s) { s.at = around(n, fract(t), 0.1); }").unwrap().spark.unwrap() < 10);
    }

    /// Those that come with the server.
    #[test]
    fn shipped() {
        for f in std::fs::read_dir("content/effects").or_else(|_| std::fs::read_dir("../content/effects")).into_iter().flatten().flatten() {
            let w = check(&std::fs::read_to_string(f.path()).unwrap());
            println!("{:?} {:?}", f.file_name(), w);
            assert!(w.is_ok());
        }
    }

    #[test]
    fn bad_ones() {
        let in_paint = |code: &str| paint(&format!("vec4 paint(vec2 p, float t, float k) {{ {} return vec4(1.0); }}", code));
        for bad in [
            "while (true) { }", "for (;;) { }", "for (int i = 0; i < 9999; i++) { }", "for (int i = 0; i < 9; i++) { i = 0; }", "for (int i = 0; i < 9; i++) { --i; }", "for (int i = 0; i < 9; i--) { }", "for (int i = 0; i < 9; i++) p.x += 1.0;",
            "for (int i = 0; i < int(t); i++) { }", "float a[5000];", "gl_FragDepth = 1.0;", "discard;", "p = texture(uNoise, p).xy;", "\\", "#define X", "do { } while (p.x < 1.0);", "paint(p, t, k);",
            "for (int i = 0; i < 60; i++) { for (int j = 0; j < 60; j++) { p += sin(p); } }",
        ] {
            assert!(in_paint(bad).is_err(), "{}", bad);
        }
        // Calls in calls in calls get heavy quickly.
        let mut code = "float f0(float x) { return sin(x) + sin(x * 2.0); }\n".to_string();
        for i in 1..12 {
            code += &format!("float f{}(float x) {{ return f{}(x) + f{}(x + 1.0) + f{}(x + 2.0); }}\n", i, i - 1, i - 1, i - 1);
        }
        assert!(paint(&(code + "vec4 paint(vec2 p, float t, float k) { return vec4(f11(p.x)); }")).unwrap_err().contains("too heavy"));
        assert!(paint("float g(float x);\nvec4 paint(vec2 p, float t, float k) { return vec4(g(1.0)); }\nfloat g(float x) { return paint(vec2(x), x, x).x; }").is_err());
        assert!(paint("void h(inout int i) { i = 0; } vec4 paint(vec2 p, float t, float k) { for (int i = 0; i < 9; i++) { h(i); } return vec4(1.0); }").is_err());
        assert!(paint("vec4 other() { return vec4(1.0); }").is_err() && check("").is_err() && check("size=9999\n--- paint\nx").is_err());
        assert!(paint("vec4 paint(vec2 p, float t, float k) { return vec4(1.0);").is_err());
    }
}
