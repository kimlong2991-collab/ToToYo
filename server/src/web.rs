//! HTTP and WebSocket on plain threads. TLS is the work of Caddy or nginx in front.
use crate::crypt;
use std::io::{self, BufRead, BufReader, Read, Write};
use std::net::{IpAddr, TcpStream};
use std::time::Duration;

pub struct Request {
    pub method: String,
    pub path: String,
    pub query: String,
    pub headers: Vec<(String, String)>,
    pub ip: String,
    pub reader: BufReader<TcpStream>,
}

fn bad(text: &str) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidData, text)
}

fn line(reader: &mut BufReader<TcpStream>, room: &mut usize) -> io::Result<String> {
    let mut out = Vec::new();
    let n = reader.by_ref().take(*room as u64).read_until(b'\n', &mut out)?;
    *room -= n;
    if out.pop() != Some(b'\n') {
        return Err(bad("the head is too long or cut off"));
    }
    if out.last() == Some(&b'\r') {
        out.pop();
    }
    String::from_utf8(out).map_err(|_| bad("no text"))
}

impl Request {
    pub fn read(stream: TcpStream) -> io::Result<Request> {
        let peer = stream.peer_addr()?.ip();
        let mut reader = BufReader::with_capacity(4096, stream);
        let mut room = 16 * 1024;
        let first = line(&mut reader, &mut room)?;
        let mut parts = first.split(' ');
        let method = parts.next().unwrap_or("").to_string();
        let target = parts.next().ok_or_else(|| bad("no path"))?.to_string();
        let mut headers = Vec::new();
        loop {
            let l = line(&mut reader, &mut room)?;
            if l.is_empty() {
                break;
            }
            let (name, value) = l.split_once(':').ok_or_else(|| bad("strange header"))?;
            headers.push((name.trim().to_ascii_lowercase(), value.trim().to_string()));
        }
        let (path, query) = target.split_once('?').unwrap_or((&target, ""));
        let mut request = Request { method, path: path.to_string(), query: query.to_string(), headers, ip: String::new(), reader };
        // Only the web server on the same machine may say who it speaks for. Its own entry is the last one.
        let through = request.header("x-forwarded-for").rsplit(',').next().and_then(|t| t.trim().parse::<IpAddr>().ok());
        request.ip = match through {
            Some(ip) if peer.is_loopback() => ip.to_string(),
            _ => peer.to_string(),
        };
        Ok(request)
    }
    pub fn header(&self, name: &str) -> &str {
        self.headers.iter().find(|(n, _)| n == name).map_or("", |(_, v)| v)
    }
    pub fn cookie(&self, name: &str) -> &str {
        self.header("cookie").split(';').filter_map(|c| c.trim().split_once('=')).find(|(n, _)| *n == name).map_or("", |(_, v)| v)
    }
    pub fn param(&self, name: &str) -> String {
        self.query.split('&').filter_map(|p| p.split_once('=')).find(|(n, _)| *n == name).map_or(String::new(), |(_, v)| decode(v))
    }
    pub fn body(&mut self, most: usize) -> io::Result<Vec<u8>> {
        let length: usize = self.header("content-length").parse().map_err(|_| bad("no length"))?;
        if length > most {
            return Err(bad("too large"));
        }
        let mut out = Vec::new();
        self.reader.by_ref().take(length as u64).read_to_end(&mut out)?;
        if out.len() != length {
            return Err(bad("cut off"));
        }
        Ok(out)
    }
    pub fn answer(&mut self, code: u16, kind: &str, extra: &str, body: &[u8]) -> io::Result<()> {
        let text = match code {
            200 => "OK",
            206 => "Partial Content",
            302 => "Found",
            400 => "Bad Request",
            401 => "Unauthorized",
            403 => "Forbidden",
            404 => "Not Found",
            416 => "Range Not Satisfiable",
            429 => "Too Many Requests",
            _ => "Error",
        };
        let head = format!(
            "HTTP/1.1 {} {}\r\nContent-Type: {}\r\nContent-Length: {}\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n{}\r\n",
            code, text, kind, body.len(), extra
        );
        let out = self.reader.get_mut();
        out.write_all(head.as_bytes())?;
        if self.method != "HEAD" {
            out.write_all(body)?;
        }
        out.flush()
    }

    /// Answers the greeting of a WebSocket.
    pub fn upgrade(&mut self) -> io::Result<()> {
        let key = self.header("sec-websocket-key").to_string();
        if !self.header("upgrade").eq_ignore_ascii_case("websocket") || key.len() != 24 || self.header("sec-websocket-version") != "13" {
            self.answer(400, "text/plain", "", b"This is a WebSocket")?;
            return Err(bad("no WebSocket"));
        }
        let accept = crypt::base64(&crypt::sha1(format!("{}258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key).as_bytes()));
        let out = self.reader.get_mut();
        write!(out, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: {}\r\n\r\n", accept)?;
        out.flush()
    }
}

fn decode(text: &str) -> String {
    let b = text.as_bytes();
    let mut out = Vec::new();
    let mut i = 0;
    while i < b.len() {
        let hex = b.get(i + 1..i + 3).and_then(|h| std::str::from_utf8(h).ok()).and_then(|h| u8::from_str_radix(h, 16).ok());
        match (b[i], hex) {
            (b'%', Some(c)) => {
                out.push(c);
                i += 2;
            }
            (b'+', _) => out.push(b' '),
            (c, _) => out.push(c),
        }
        i += 1;
    }
    String::from_utf8_lossy(&out).into_owned()
}

pub const LONGEST_MESSAGE: usize = 32 * 1024;

pub enum Incoming {
    Text(String),
    Data(Vec<u8>),
    Ping(Vec<u8>),
    Close,
}

/// The next whole message of a client.
pub fn read_message<R: Read>(from: &mut R) -> io::Result<Incoming> {
    let mut all = Vec::new();
    let mut open = 0;
    loop {
        let mut head = [0; 2];
        from.read_exact(&mut head)?;
        let last = head[0] & 0x80 != 0;
        let code = head[0] & 0x0f;
        if head[0] & 0x70 != 0 || head[1] & 0x80 == 0 {
            return Err(bad("clients must mask"));
        }
        let mut length = (head[1] & 0x7f) as usize;
        if length == 126 {
            let mut b = [0; 2];
            from.read_exact(&mut b)?;
            length = u16::from_be_bytes(b) as usize;
        } else if length == 127 {
            return Err(bad("too long"));
        }
        if all.len() + length > LONGEST_MESSAGE || (code >= 8 && (length > 125 || !last)) {
            return Err(bad("too long"));
        }
        let mut mask = [0; 4];
        from.read_exact(&mut mask)?;
        let mut data = vec![0; length];
        from.read_exact(&mut data)?;
        for (i, b) in data.iter_mut().enumerate() {
            *b ^= mask[i % 4];
        }
        match code {
            8 => return Ok(Incoming::Close),
            9 => return Ok(Incoming::Ping(data)),
            10 => continue,
            1 | 2 if open == 0 => open = code,
            0 if open != 0 => {}
            _ => return Err(bad("strange kind")),
        }
        all.extend_from_slice(&data);
        if last && open == 2 {
            return Ok(Incoming::Data(all));
        }
        if last {
            return String::from_utf8(all).map(Incoming::Text).map_err(|_| bad("no text"));
        }
    }
}

/// code: 1 text, 2 data, 8 close, 10 pong
pub fn frame(code: u8, data: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(data.len() + 10);
    out.push(0x80 | code);
    if data.len() < 126 {
        out.push(data.len() as u8);
    } else if data.len() < 65536 {
        out.push(126);
        out.extend_from_slice(&(data.len() as u16).to_be_bytes());
    } else {
        out.push(127);
        out.extend_from_slice(&(data.len() as u64).to_be_bytes());
    }
    out.extend_from_slice(data);
    out
}

pub fn prepare(stream: &TcpStream) -> io::Result<()> {
    stream.set_nodelay(true)?; // small messages go out at once
    stream.set_read_timeout(Some(Duration::from_secs(15)))?;
    stream.set_write_timeout(Some(Duration::from_secs(20)))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn masked(first: u8, data: &[u8]) -> Vec<u8> {
        let mut f = frame(0, data);
        f[0] = first;
        f[1] |= 0x80;
        let head = f.len() - data.len();
        let body: Vec<u8> = data.iter().enumerate().map(|(i, b)| b ^ [1, 2, 3, 4][i % 4]).collect();
        f.truncate(head);
        f.extend_from_slice(&[1, 2, 3, 4]);
        f.extend(body);
        f
    }

    #[test]
    fn messages() {
        let mut all = masked(0x01, b"Hel");
        all.extend(masked(0x80, b"lo"));
        all.extend(masked(0x81, &vec![b'x'; 300]));
        all.extend(masked(0x89, b"p"));
        all.extend(masked(0x88, b""));
        let mut r = &all[..];
        assert!(matches!(read_message(&mut r), Ok(Incoming::Text(t)) if t == "Hello"));
        assert!(matches!(read_message(&mut r), Ok(Incoming::Text(t)) if t.len() == 300));
        assert!(matches!(read_message(&mut r), Ok(Incoming::Ping(p)) if p == b"p"));
        assert!(matches!(read_message(&mut r), Ok(Incoming::Close)));
        for wrong in [frame(1, b"no mask"), masked(0x80, b"nothing before"), masked(0x81, &[0xff]), masked(0xC1, b"x"), masked(0x81, &vec![b'x'; 40000])] {
            assert!(read_message(&mut &wrong[..]).is_err());
        }
        assert_eq!(decode("a%20b+c%2"), "a b c%2");
    }
}
