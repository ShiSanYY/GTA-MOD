//! Offline check against a game executable on disk: lays its sections out as the loader would and
//! runs the mod's own binding and pattern checks on it (no game is started).
//!
//! `cargo run --release --example offline_check -- "G:\path\game_scarlett_master.exe"`

use std::collections::HashMap;

use StreetLaw::game::{self, Image};
use StreetLaw::ids;

fn u16_at(d: &[u8], o: usize) -> u16 {
    u16::from_le_bytes([d[o], d[o + 1]])
}
fn u32_at(d: &[u8], o: usize) -> u32 {
    u32::from_le_bytes(d[o..o + 4].try_into().unwrap())
}

fn main() {
    let path = std::env::args().nth(1).expect("path to game_scarlett_master.exe");
    let file = std::fs::read(&path).expect("read the exe");
    let e = u32_at(&file, 0x3C) as usize;
    let size = u32_at(&file, e + 24 + 56) as usize;
    let headers = u32_at(&file, e + 24 + 60) as usize;
    let nsec = u16_at(&file, e + 6) as usize;
    let opt = u16_at(&file, e + 20) as usize;
    // 64 KB aligned like a mapped module, so pointer checks behave.
    let mut mem = vec![0u8; size + 0x10000];
    let off = (0x10000 - (mem.as_ptr() as usize & 0xFFFF)) & 0xFFFF;
    let base = mem.as_ptr() as usize + off;
    mem[off..off + headers].copy_from_slice(&file[..headers]);
    let mut text = (0, 0);
    for i in 0..nsec {
        let s = e + 24 + opt + i * 40;
        let va = u32_at(&file, s + 12) as usize;
        let vsize = u32_at(&file, s + 8) as usize;
        let raw = u32_at(&file, s + 20) as usize;
        let rsize = u32_at(&file, s + 16) as usize;
        let n = rsize.min(vsize.max(rsize)).min(file.len() - raw);
        mem[off + va..off + va + n].copy_from_slice(&file[raw..raw + n]);
        if &file[s..s + 6] == b".text\0" {
            text = (va as u32, (va + vsize) as u32);
        }
    }
    let build = u32_at(&file, e + 8);
    let img = Image { base, size: size as u32, name: "offline".into(), build, text };
    println!("build {build} ({})", if build == game::KNOWN_BUILD { "1.0.2.1" } else { "other" });

    let code = game::text_of(&img).expect("the code");
    let map: HashMap<u64, usize> = game::scan_natives(&img, &code);
    println!("script commands bound: {}", map.len());
    let mut all = true;
    for (id, name, cells, checked) in ids::ALL {
        match map.get(&id) {
            Some(h) => println!("  {name:40} rva {:#010x}  {cells} cells  {checked}", h - base),
            None => {
                all = false;
                println!("  {name:40} MISSING")
            }
        }
    }

    let world = game::World::find(&img, &code);
    let rel = |a: Option<usize>| a.map(|a| format!("{:#010x}", a - base)).unwrap_or("-".into());
    let (tc, tt) = world.threads.map_or((None, None), |(a, b)| (Some(a), Some(b)));
    println!("engine (the values ViceHook and VIper give for 1.0.2.1 in brackets):");
    println!("  ped pool global  {} [0x0abb6918]", rel(world.ped_pool));
    println!("  handle lookup    {} [0x002a6520]", rel(world.handle_fn));
    println!("  thread count     {} [0x09df7860]", rel(tc));
    println!("  thread table     {} [0x09df7858]", rel(tt));
    for (got, want) in [(world.ped_pool, 0x0ABB_6918), (world.handle_fn, 0x002A_6520), (tc, 0x09DF_7860), (tt, 0x09DF_7858)] {
        all &= got.map(|a| a - base) == Some(want);
    }
    println!("{}", if all { "ALL CHECKS PASSED" } else { "SOME CHECKS FAILED" });
    std::process::exit(if all { 0 } else { 1 });
}
