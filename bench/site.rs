// Benchmark website generator in Rust (stdlib only)
use std::fmt::Write;
use std::fs;

const CARDS: i64 = 200;
const REPS: i64 = 2000;

fn score(i: i64) -> i64 {
    let mut x = i.wrapping_mul(2654435761);
    x ^= x >> 13;
    if x < 0 {
        x = -x;
    }
    x % 10000
}

fn render(buf: &mut String) {
    buf.clear();
    buf.push_str("<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>Pin Site</title><style>body{font-family:system-ui,sans-serif;background:#0d1117;color:#e6edf3;margin:0;padding:32px}header{max-width:960px;margin:0 auto 24px}h1{margin:0 0 8px;font-size:2rem}p{color:#8b949e;margin:0}.grid{max-width:960px;margin:0 auto;display:grid;grid-template-columns:repeat(auto-fill,minmax(170px,1fr));gap:12px}.card{background:#161b22;border:1px solid #30363d;border-radius:10px;padding:14px}.n{color:#58a6ff;font-weight:700}.s{font-size:1.3rem;margin-top:4px}</style></head><body><header><h1>Pin Fast Site</h1><p>200 generated cards rendered natively.</p></header><main class='grid'>");
    for i in 0..CARDS {
        let sc = score(i + 1);
        let _ = write!(
            buf,
            "<div class='card'><div class='n'>Card #{}</div><div class='s'>{}</div></div>",
            i + 1,
            sc
        );
    }
    buf.push_str("</main></body></html>\n");
}

fn main() {
    let mut buf = String::with_capacity(65536);
    let mut total_len: u64 = 0;
    let mut last_len: u64 = 0;
    let mut checksum: u64 = 0;
    for r in 0..REPS {
        render(&mut buf);
        last_len = buf.len() as u64;
        total_len += last_len;
        checksum += buf.as_bytes()[(r as usize) % (last_len as usize)] as u64;
    }
    println!("{last_len}");
    println!("{total_len}");
    println!("{checksum}");
    let _ = fs::write("bench/rust_index.html", buf.as_bytes());
}
