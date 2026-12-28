//! Hashes, random numbers and passwords. Checked with the official test values below.
use std::fs::File;
use std::io::Read;
use std::sync::{Condvar, Mutex};

pub fn random(buffer: &mut [u8]) {
    File::open("/dev/urandom").and_then(|mut f| f.read_exact(buffer)).expect("the system gives no random numbers");
}
pub fn random_hex(bytes: usize) -> String {
    let mut b = vec![0; bytes];
    random(&mut b);
    hex(&b)
}
/// Even chances for 0..below.
pub fn random_below(below: u32) -> u32 {
    let limit = u32::MAX - u32::MAX % below;
    loop {
        let mut b = [0; 4];
        random(&mut b);
        let n = u32::from_le_bytes(b);
        if n < limit {
            return n % below;
        }
    }
}
pub fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{:02x}", b)).collect()
}

/// The time does not tell how much of it was right.
pub fn same(a: &[u8], b: &[u8]) -> bool {
    a.len() == b.len() && a.iter().zip(b).fold(0, |all, (x, y)| all | (x ^ y)) == 0
}

const K: [u32; 64] = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

#[derive(Clone)]
pub struct Sha256 {
    h: [u32; 8],
    rest: Vec<u8>,
    length: u64,
}

fn round256(h: &mut [u32; 8], block: &[u8]) {
    let mut w = [0u32; 64];
    for (i, c) in block.chunks_exact(4).enumerate() {
        w[i] = u32::from_be_bytes([c[0], c[1], c[2], c[3]]);
    }
    for i in 16..64 {
        let a = w[i - 15].rotate_right(7) ^ w[i - 15].rotate_right(18) ^ (w[i - 15] >> 3);
        let b = w[i - 2].rotate_right(17) ^ w[i - 2].rotate_right(19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16].wrapping_add(a).wrapping_add(w[i - 7]).wrapping_add(b);
    }
    let mut v = *h;
    for i in 0..64 {
        let s1 = v[4].rotate_right(6) ^ v[4].rotate_right(11) ^ v[4].rotate_right(25);
        let ch = (v[4] & v[5]) ^ (!v[4] & v[6]);
        let t1 = v[7].wrapping_add(s1).wrapping_add(ch).wrapping_add(K[i]).wrapping_add(w[i]);
        let s0 = v[0].rotate_right(2) ^ v[0].rotate_right(13) ^ v[0].rotate_right(22);
        let t2 = s0.wrapping_add((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        v = [t1.wrapping_add(t2), v[0], v[1], v[2], v[3].wrapping_add(t1), v[4], v[5], v[6]];
    }
    for (a, b) in h.iter_mut().zip(v) {
        *a = a.wrapping_add(b);
    }
}

impl Sha256 {
    pub fn new() -> Self {
        Sha256 { h: [0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19], rest: Vec::new(), length: 0 }
    }
    pub fn add(&mut self, data: &[u8]) -> &mut Self {
        self.length += data.len() as u64;
        self.rest.extend_from_slice(data);
        let whole = self.rest.len() / 64 * 64;
        for block in self.rest[..whole].chunks_exact(64) {
            round256(&mut self.h, block);
        }
        self.rest.drain(..whole);
        self
    }
    pub fn end(mut self) -> [u8; 32] {
        let bits = self.length * 8;
        let mut tail = vec![0x80];
        while (self.rest.len() + tail.len()) % 64 != 56 {
            tail.push(0);
        }
        tail.extend_from_slice(&bits.to_be_bytes());
        self.add(&tail);
        let mut out = [0; 32];
        for (o, h) in out.chunks_exact_mut(4).zip(self.h) {
            o.copy_from_slice(&h.to_be_bytes());
        }
        out
    }
}
pub fn sha256(data: &[u8]) -> [u8; 32] {
    let mut s = Sha256::new();
    s.add(data);
    s.end()
}

/// Only for the greeting of a WebSocket, where the standard asks for it.
pub fn sha1(data: &[u8]) -> [u8; 20] {
    let mut h: [u32; 5] = [0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0];
    let mut all = data.to_vec();
    all.push(0x80);
    while all.len() % 64 != 56 {
        all.push(0);
    }
    all.extend_from_slice(&(data.len() as u64 * 8).to_be_bytes());
    for block in all.chunks_exact(64) {
        let mut w = [0u32; 80];
        for (i, c) in block.chunks_exact(4).enumerate() {
            w[i] = u32::from_be_bytes([c[0], c[1], c[2], c[3]]);
        }
        for i in 16..80 {
            w[i] = (w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]).rotate_left(1);
        }
        let mut v = h;
        for (i, word) in w.iter().enumerate() {
            let (f, k) = match i / 20 {
                0 => ((v[1] & v[2]) | (!v[1] & v[3]), 0x5A827999),
                1 => (v[1] ^ v[2] ^ v[3], 0x6ED9EBA1),
                2 => ((v[1] & v[2]) | (v[1] & v[3]) | (v[2] & v[3]), 0x8F1BBCDCu32),
                _ => (v[1] ^ v[2] ^ v[3], 0xCA62C1D6),
            };
            let t = v[0].rotate_left(5).wrapping_add(f).wrapping_add(v[4]).wrapping_add(k).wrapping_add(*word);
            v = [t, v[0], v[1].rotate_left(30), v[2], v[3]];
        }
        for (a, b) in h.iter_mut().zip(v) {
            *a = a.wrapping_add(b);
        }
    }
    let mut out = [0; 20];
    for (o, h) in out.chunks_exact_mut(4).zip(h) {
        o.copy_from_slice(&h.to_be_bytes());
    }
    out
}

pub fn base64(data: &[u8]) -> String {
    const A: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    let mut out = String::new();
    for c in data.chunks(3) {
        let n = (c[0] as u32) << 16 | (*c.get(1).unwrap_or(&0) as u32) << 8 | *c.get(2).unwrap_or(&0) as u32;
        for i in 0..4 {
            out.push(if i <= c.len() { A[(n >> (18 - 6 * i)) as usize & 63] as char } else { '=' });
        }
    }
    out
}

/// PBKDF2 with HMAC-SHA256, one block.
pub fn stretch(password: &[u8], salt: &[u8], rounds: u32) -> [u8; 32] {
    let mut key = [0u8; 64];
    if password.len() > 64 {
        key[..32].copy_from_slice(&sha256(password));
    } else {
        key[..password.len()].copy_from_slice(password);
    }
    let mut inner = Sha256::new().h;
    let mut outer = inner;
    round256(&mut inner, &key.map(|b| b ^ 0x36));
    round256(&mut outer, &key.map(|b| b ^ 0x5c));
    // Both hashes go on from there, which makes every round only two blocks.
    let finish = |start: &[u32; 8], data: &[u8; 32]| {
        let mut block = [0u8; 64];
        block[..32].copy_from_slice(data);
        block[32] = 0x80;
        block[62..].copy_from_slice(&(96u16 * 8).to_be_bytes());
        let mut h = *start;
        round256(&mut h, &block);
        let mut out = [0u8; 32];
        for (o, h) in out.chunks_exact_mut(4).zip(h) {
            o.copy_from_slice(&h.to_be_bytes());
        }
        out
    };
    let mut first = Sha256 { h: inner, rest: Vec::new(), length: 64 };
    first.add(salt).add(&1u32.to_be_bytes());
    let mut u = finish(&outer, &first.end());
    let mut out = u;
    for _ in 1..rounds {
        u = finish(&outer, &finish(&inner, &u));
        for (o, x) in out.iter_mut().zip(u) {
            *o ^= x;
        }
    }
    out
}

const ROUNDS: u32 = 600_000;

// Passwords cost time on purpose. Only a few at once, so that a flood of logins cannot stop the game.
static WORKING: Mutex<usize> = Mutex::new(0);
static READY: Condvar = Condvar::new();

fn costly(password: &str, salt: &str, rounds: u32) -> String {
    let most = std::thread::available_parallelism().map_or(1, |n| n.get()).max(2) - 1;
    let mut n = WORKING.lock().unwrap();
    while *n >= most {
        n = READY.wait(n).unwrap();
    }
    *n += 1;
    drop(n);
    let out = hex(&stretch(password.as_bytes(), salt.as_bytes(), rounds));
    *WORKING.lock().unwrap() -= 1;
    READY.notify_one();
    out
}

/// "rounds$salt$hash"
pub fn lock_password(password: &str) -> String {
    let salt = random_hex(16);
    let hash = costly(password, &salt, ROUNDS);
    format!("{}${}${}", ROUNDS, salt, hash)
}
pub fn check_password(password: &str, locked: &str) -> bool {
    let parts: Vec<&str> = locked.split('$').collect();
    if parts.len() != 3 {
        return false;
    }
    let rounds = parts[0].parse().unwrap_or(ROUNDS);
    same(costly(password, parts[1], rounds).as_bytes(), parts[2].as_bytes())
}
/// Takes as long as a real check, so that nobody can find out which names exist.
pub fn waste_time(password: &str) {
    costly(password, "0123456789abcdef", ROUNDS);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn known_values() {
        assert_eq!(hex(&sha256(b"abc")), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        assert_eq!(hex(&sha256(b"")), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        assert_eq!(hex(&sha256(&[b'a'; 1_000_000])), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
        assert_eq!(hex(&sha1(b"abc")), "a9993e364706816aba3e25717850c26c9cd0d89d");
        assert_eq!(base64(&sha1(b"dGhlIHNhbXBsZSBub25jZQ==258EAFA5-E914-47DA-95CA-C5AB0DC85B11")), "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");
        assert_eq!(base64(b"a"), "YQ==");
        assert_eq!(base64(b"ab"), "YWI=");
        // RFC 7914 and widely published values.
        assert_eq!(hex(&stretch(b"passwd", b"salt", 1)), "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc");
        assert_eq!(hex(&stretch(b"password", b"salt", 4096)), "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");
    }

    #[test]
    fn passwords() {
        let locked = lock_password("correct horse");
        assert!(check_password("correct horse", &locked));
        assert!(!check_password("Correct horse", &locked));
        assert!(!check_password("", "x"));
        assert_ne!(locked, lock_password("correct horse"));
        for _ in 0..1000 {
            assert!(random_below(7) < 7);
        }
    }
}
