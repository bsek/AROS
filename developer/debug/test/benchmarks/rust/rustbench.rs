//! Micro-benchmarks for Rust std on AROS: the places where std meets
//! posixc, stdc, pthread and exec.
//!
//! rustbench [filter ...] [dir=PATH] [time=MS] [rounds=N]
//!
//! A filter selects the benchmarks whose name contains it. Each prints the
//! median, min and max of `rounds` rounds as ns/op, or MB/s for the file
//! throughput ones. Files are made in `dir` (default T:).

use std::cell::Cell;
use std::fs::{self, File};
use std::hint::black_box;
use std::io::{self, BufReader, BufWriter, Read, Write};
use std::net::{TcpListener, TcpStream};
use std::os::unix::fs::FileExt;
use std::path::PathBuf;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{mpsc, Condvar, Mutex, RwLock};
use std::thread;
use std::time::{Duration, Instant};

struct Cfg {
    filters: Vec<String>,
    dir: PathBuf,
    target: Duration,
    rounds: usize,
}

impl Cfg {
    fn selected(&self, name: &str) -> bool {
        self.filters.is_empty() || self.filters.iter().any(|f| name.contains(f.as_str()))
    }
}

fn stats(v: &mut [f64]) -> (f64, f64, f64) {
    v.sort_by(|a, b| a.partial_cmp(b).unwrap());
    (v[v.len() / 2], v[0], v[v.len() - 1])
}

/// `f(n)` does n operations and returns the time they took. n is grown
/// until one round takes about `cfg.target`.
fn bench(cfg: &Cfg, name: &str, mut f: impl FnMut(u64) -> Duration) {
    if !cfg.selected(name) {
        return;
    }
    let mut n = 1u64;
    let mut t = f(n);
    while t < cfg.target / 8 && n < 1 << 32 {
        n *= 2;
        t = f(n);
    }
    let scale = cfg.target.as_secs_f64() / t.as_secs_f64().max(1e-6);
    n = ((n as f64 * scale) as u64).max(1);

    let mut v: Vec<f64> = (0..cfg.rounds)
        .map(|_| f(n).as_nanos() as f64 / n as f64)
        .collect();
    let (med, min, max) = stats(&mut v);
    println!("{:<28} {:>10} {:>12.1} {:>12.1} {:>12.1} ns/op", name, n, med, min, max);
}

/// `f()` moves `bytes` bytes and returns the time it took.
fn bench_bytes(cfg: &Cfg, name: &str, bytes: u64, mut f: impl FnMut() -> io::Result<Duration>) {
    if !cfg.selected(name) {
        return;
    }
    let mut v = Vec::new();
    for _ in 0..cfg.rounds {
        match f() {
            Ok(t) => v.push(bytes as f64 / t.as_secs_f64().max(1e-6) / 1e6),
            Err(e) => {
                println!("{:<28} failed: {}", name, e);
                return;
            }
        }
    }
    let (med, min, max) = stats(&mut v);
    println!("{:<28} {:>10} {:>12.2} {:>12.2} {:>12.2} MB/s", name, bytes, med, min, max);
}

fn timed(n: u64, mut op: impl FnMut()) -> Duration {
    let t = Instant::now();
    for _ in 0..n {
        op();
    }
    t.elapsed()
}

fn threads() -> usize {
    thread::available_parallelism().map_or(1, |n| n.get()).clamp(2, 4)
}

fn sync_benches(cfg: &Cfg) {
    let m = Mutex::new(0u64);
    bench(cfg, "mutex.lock", |n| timed(n, || *m.lock().unwrap() += 1));

    let rw = RwLock::new(0u64);
    bench(cfg, "rwlock.read", |n| timed(n, || {
        black_box(*rw.read().unwrap());
    }));

    let nt = threads();
    bench(cfg, &format!("mutex.contended{}", nt), |n| {
        let m = Mutex::new(0u64);
        let per = n / nt as u64 + 1;
        let t = Instant::now();
        thread::scope(|s| {
            for _ in 0..nt {
                s.spawn(|| {
                    for _ in 0..per {
                        *m.lock().unwrap() += 1;
                    }
                });
            }
        });
        t.elapsed()
    });

    // one round trip = two park/unpark hand-overs
    bench(cfg, "park.pingpong", |n| {
        let turn = AtomicU64::new(0);
        let main = thread::current();
        let t = Instant::now();
        thread::scope(|s| {
            let peer = s.spawn(|| {
                for i in 0..n {
                    while turn.load(Ordering::Acquire) != 2 * i + 1 {
                        thread::park();
                    }
                    turn.store(2 * i + 2, Ordering::Release);
                    main.unpark();
                }
            });
            let peer = peer.thread().clone();
            for i in 0..n {
                turn.store(2 * i + 1, Ordering::Release);
                peer.unpark();
                while turn.load(Ordering::Acquire) != 2 * i + 2 {
                    thread::park();
                }
            }
        });
        t.elapsed()
    });

    bench(cfg, "channel.pingpong", |n| {
        let (to_peer, peer_rx) = mpsc::channel::<u64>();
        let (to_main, main_rx) = mpsc::channel::<u64>();
        let t = Instant::now();
        thread::scope(|s| {
            s.spawn(move || {
                for v in peer_rx.iter() {
                    to_main.send(v + 1).unwrap();
                }
            });
            for i in 0..n {
                to_peer.send(i).unwrap();
                black_box(main_rx.recv().unwrap());
            }
            drop(to_peer);
        });
        t.elapsed()
    });

    bench(cfg, "condvar.pingpong", |n| {
        let state = (Mutex::new(0u64), Condvar::new());
        let t = Instant::now();
        thread::scope(|s| {
            s.spawn(|| {
                let (m, c) = &state;
                let mut g = m.lock().unwrap();
                for i in 0..n {
                    while *g != 2 * i + 1 {
                        g = c.wait(g).unwrap();
                    }
                    *g += 1;
                    c.notify_one();
                }
            });
            let (m, c) = &state;
            let mut g = m.lock().unwrap();
            for i in 0..n {
                *g = 2 * i + 1;
                c.notify_one();
                while *g != 2 * i + 2 {
                    g = c.wait(g).unwrap();
                }
            }
        });
        t.elapsed()
    });

    bench(cfg, "thread.spawn_join", |n| timed(n, || thread::spawn(|| {}).join().unwrap()));
}

fn time_benches(cfg: &Cfg) {
    bench(cfg, "instant.now", |n| timed(n, || {
        black_box(Instant::now());
    }));
    // the wait itself plus what setting up a timer costs
    bench(cfg, "sleep.1us", |n| timed(n, || thread::sleep(Duration::from_micros(1))));
    bench(cfg, "sleep.1ms", |n| timed(n, || thread::sleep(Duration::from_millis(1))));
    bench(cfg, "park_timeout.10us", |n| timed(n, || thread::park_timeout(Duration::from_micros(10))));

    let state = (Mutex::new(()), Condvar::new());
    bench(cfg, "condvar.wait_timeout.10us", |n| timed(n, || {
        let g = state.0.lock().unwrap();
        drop(state.1.wait_timeout(g, Duration::from_micros(10)).unwrap());
    }));

    let (_tx, rx) = mpsc::channel::<u64>();
    bench(cfg, "channel.recv_timeout.10us", |n| timed(n, || {
        black_box(rx.recv_timeout(Duration::from_micros(10)).ok());
    }));
}

thread_local! {
    static COUNTER: Cell<u64> = const { Cell::new(0) };
}

fn tls_benches(cfg: &Cfg) {
    bench(cfg, "tls.access", |n| timed(n, || COUNTER.with(|c| c.set(black_box(c.get() + 1)))));
    bench(cfg, "thread.current_id", |n| timed(n, || {
        black_box(thread::current().id());
    }));
    // ReentrantLock: takes the current thread's id each time
    bench(cfg, "stdout.lock", |n| timed(n, || drop(black_box(io::stdout().lock()))));
}

fn alloc_benches(cfg: &Cfg) {
    for size in [16usize, 256, 4096, 65536] {
        bench(cfg, &format!("alloc.{}", size), |n| timed(n, || {
            drop(black_box(Vec::<u8>::with_capacity(size)));
        }));
    }

    // the same vector built with and without reallocation
    const ELEMS: u32 = 16384;
    bench(cfg, "vec.grow64k", |n| timed(n, || {
        let mut v = Vec::new();
        for i in 0..ELEMS {
            v.push(black_box(i));
        }
        black_box(v);
    }));
    bench(cfg, "vec.prealloc64k", |n| timed(n, || {
        let mut v = Vec::with_capacity(ELEMS as usize);
        for i in 0..ELEMS {
            v.push(black_box(i));
        }
        black_box(v);
    }));

    let nt = threads();
    bench(cfg, &format!("alloc.64.threads{}", nt), |n| {
        let per = n / nt as u64 + 1;
        let t = Instant::now();
        thread::scope(|s| {
            for _ in 0..nt {
                s.spawn(move || {
                    for _ in 0..per {
                        drop(black_box(Vec::<u8>::with_capacity(64)));
                    }
                });
            }
        });
        t.elapsed()
    });
}

const FILE_SIZE: usize = 8 << 20;
const DIR_ENTRIES: usize = 256;

fn write_file(path: &PathBuf, cap: usize) -> io::Result<Duration> {
    let chunk = [0x5au8; 512];
    let t = Instant::now();
    let mut w = BufWriter::with_capacity(cap, File::create(path)?);
    for _ in 0..FILE_SIZE / chunk.len() {
        w.write_all(&chunk)?;
    }
    w.flush()?;
    drop(w);
    Ok(t.elapsed())
}

/// Reads in 512-byte pieces, so each refill is one read() of `cap` bytes.
fn read_file(path: &PathBuf, cap: usize) -> io::Result<Duration> {
    let mut chunk = [0u8; 512];
    let t = Instant::now();
    let mut r = BufReader::with_capacity(cap, File::open(path)?);
    let mut total = 0;
    loop {
        let got = r.read(&mut chunk)?;
        if got == 0 {
            break;
        }
        total += got;
    }
    black_box(total);
    Ok(t.elapsed())
}

fn file_benches(cfg: &Cfg) {
    let data = cfg.dir.join("rustbench.dat");
    let copy = cfg.dir.join("rustbench.cpy");
    let bytes = FILE_SIZE as u64;

    // BufWriter/BufReader::new use std's DEFAULT_BUF_SIZE (8 KiB)
    bench_bytes(cfg, "file.write.buf8k", bytes, || write_file(&data, 8 << 10));
    bench_bytes(cfg, "file.write.buf64k", bytes, || write_file(&data, 64 << 10));
    if !data.exists() {
        write_file(&data, 64 << 10).ok();
    }
    bench_bytes(cfg, "file.read.buf8k", bytes, || read_file(&data, 8 << 10));
    bench_bytes(cfg, "file.read.buf64k", bytes, || read_file(&data, 64 << 10));
    bench_bytes(cfg, "fs.read", bytes, || {
        let t = Instant::now();
        black_box(fs::read(&data)?);
        Ok(t.elapsed())
    });
    bench_bytes(cfg, "fs.copy", bytes, || {
        let t = Instant::now();
        fs::copy(&data, &copy)?;
        Ok(t.elapsed())
    });
    let _ = fs::remove_file(&copy);

    // pread over lseek; offsets from a fixed LCG
    if let Ok(f) = File::open(&data) {
        let mut buf = [0u8; 4096];
        let mut x = 12345u64;
        bench(cfg, "file.read_at.4k", |n| timed(n, || {
            x = x.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
            let off = (x >> 33) % (FILE_SIZE - buf.len()) as u64;
            black_box(f.read_at(&mut buf, off).unwrap());
        }));
    }

    bench(cfg, "fs.metadata", |n| timed(n, || {
        black_box(fs::metadata(&data).unwrap());
    }));
    bench(cfg, "file.open_close", |n| timed(n, || drop(black_box(File::open(&data).unwrap()))));
    let _ = fs::remove_file(&data);

    let dir = cfg.dir.join("rustbench.dir");
    if !cfg.selected("dir.") {
        return;
    }
    let _ = fs::remove_dir_all(&dir);
    if let Err(e) = fs::create_dir(&dir) {
        println!("dir.*: cannot create {}: {}", dir.display(), e);
        return;
    }
    for i in 0..DIR_ENTRIES {
        File::create(dir.join(format!("f{:04}", i))).and_then(|mut f| f.write_all(b"x")).ok();
    }
    // per directory entry
    let per_entry = |n: u64, meta: bool| {
        let t = Instant::now();
        for _ in 0..n {
            for e in fs::read_dir(&dir).unwrap() {
                let e = e.unwrap();
                black_box(e.file_type().unwrap());
                if meta {
                    black_box(e.metadata().unwrap());
                }
            }
        }
        t.elapsed() / DIR_ENTRIES as u32
    };
    bench(cfg, "dir.list", |n| per_entry(n, false));
    bench(cfg, "dir.list.metadata", |n| per_entry(n, true));
    let _ = fs::remove_dir_all(&dir);
}

fn net_benches(cfg: &Cfg) {
    if !cfg.selected("tcp.") {
        return;
    }
    // sockets work only on the thread that made them
    let listener = match TcpListener::bind("127.0.0.1:0") {
        Ok(l) => l,
        Err(e) => {
            println!("tcp.*: skipped, no TCP/IP stack: {}", e);
            return;
        }
    };
    let addr = listener.local_addr().unwrap();
    let echo = thread::spawn(move || {
        let mut s = TcpStream::connect(addr)?;
        s.set_nodelay(true)?;
        let mut b = [0u8; 1];
        while s.read(&mut b)? == 1 {
            s.write_all(&b)?;
        }
        Ok::<(), io::Error>(())
    });
    let (mut s, _) = listener.accept().unwrap();
    s.set_nodelay(true).unwrap();
    let mut b = [0u8; 1];
    bench(cfg, "tcp.pingpong", |n| timed(n, || {
        s.write_all(&b).unwrap();
        s.read_exact(&mut b).unwrap();
    }));
    drop(s);
    let _ = echo.join();
}

fn main() {
    let mut cfg = Cfg {
        filters: Vec::new(),
        dir: PathBuf::from("T:"),
        target: Duration::from_millis(300),
        rounds: 5,
    };
    for arg in std::env::args().skip(1) {
        if let Some(v) = arg.strip_prefix("dir=") {
            cfg.dir = PathBuf::from(v);
        } else if let Some(v) = arg.strip_prefix("time=") {
            cfg.target = Duration::from_millis(v.parse().expect("time=MS"));
        } else if let Some(v) = arg.strip_prefix("rounds=") {
            cfg.rounds = v.parse::<usize>().expect("rounds=N").max(1);
        } else {
            cfg.filters.push(arg);
        }
    }

    println!(
        "# rustbench: cpus={} dir={} time={}ms rounds={}",
        thread::available_parallelism().map_or(0, |n| n.get()),
        cfg.dir.display(),
        cfg.target.as_millis(),
        cfg.rounds
    );
    println!("{:<28} {:>10} {:>12} {:>12} {:>12}", "# name", "n", "median", "min", "max");
    sync_benches(&cfg);
    time_benches(&cfg);
    tls_benches(&cfg);
    alloc_benches(&cfg);
    file_benches(&cfg);
    net_benches(&cfg);
}
