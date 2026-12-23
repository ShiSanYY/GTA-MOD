#![allow(non_snake_case)]
//! StreetLaw, local VISE build. Same GPL terms and upstream decision engine.
//! Register only a VISE tick and never patch a second plugin's tick source.
//! The loading, binding and ticking are VarIable Weather Everywhere's (GPL-3.0-or-later), which
//! follows ViceHook (MIT).

pub mod brain;
pub mod config;
pub mod game;
pub mod hook;
pub mod ids;
pub mod log;
pub mod models;
pub mod runtime;

use std::ffi::c_void;
use std::path::PathBuf;
use std::sync::atomic::{AtomicUsize, Ordering};

use windows_sys::Win32::Foundation::HMODULE;
use windows_sys::Win32::System::LibraryLoader::GetModuleFileNameW;
pub const VERSION: &str = env!("CARGO_PKG_VERSION");
pub const NAME: &str = "StreetLaw";

static MODULE: AtomicUsize = AtomicUsize::new(0);

/// The folder this DLL is in.
fn own_dir() -> Option<PathBuf> {
    let m = MODULE.load(Ordering::Relaxed);
    let mut buf = [0u16; 1024];
    // SAFETY: our own module handle and a buffer of ours.
    let n = unsafe { GetModuleFileNameW(m as HMODULE, buf.as_mut_ptr(), buf.len() as u32) } as usize;
    if n == 0 || n >= buf.len() {
        return None;
    }
    PathBuf::from(String::from_utf16_lossy(&buf[..n])).parent().map(PathBuf::from)
}

fn load_config(dir: &std::path::Path) -> config::Config {
    let path = dir.join(format!("{NAME}.ini"));
    match std::fs::read_to_string(&path) {
        Ok(text) => {
            let mut problems = Vec::new();
            let c = config::parse(&text, &mut problems);
            for p in problems {
                log!("{NAME}.ini {p}");
            }
            c
        }
        Err(_) => {
            let _ = std::fs::write(&path, config::DEFAULT_INI);
            log!("{NAME}.ini was missing: written with the defaults");
            config::Config::default()
        }
    }
}

// Opt-in for one isolated launch. Never write these overrides to the ini.
fn quick_test(cfg: &mut config::Config, isolated: bool, requested: bool) -> bool {
    if !isolated || !requested || !cfg.enabled { return false; }
    cfg.in_missions = false;
    cfg.event_peds = false;
    cfg.dev_scripted = false;
    cfg.tuning.incidents = true;
    cfg.tuning.incident_gap_ms = 20_000;
    cfg.tuning.call_delay_ms = 1_000;
    cfg.tuning.dispatch_units = true;
    true
}
#[test]
fn quick_test_only_affects_an_explicit_test_run() {
    let mut cfg = config::Config::default();
    cfg.tuning.dispatch_units = false;
    let original = cfg.clone();
    assert!(!quick_test(&mut cfg, false, true));
    assert!(!quick_test(&mut cfg, true, false));
    assert_eq!(cfg, original);
    assert!(quick_test(&mut cfg, true, true));
    assert_eq!(cfg.tuning.incident_gap_ms,20_000);
    assert_eq!(cfg.tuning.call_delay_ms,1_000);
    assert!(cfg.tuning.dispatch_units && !cfg.in_missions && !cfg.event_peds);
    assert_eq!(cfg.tuning.protect_player,original.tuning.protect_player);
}
fn start() {
    let Some(dir) = own_dir() else { return };
    log::open(dir.join(format!("{NAME}.log")));
    log!("StreetLaw {VERSION} loaded from {}", dir.display());
    let mut cfg = load_config(&dir);
    if quick_test(&mut cfg,
        std::env::var("STORY_EXTENSIONS_TRIAL").as_deref() == Ok("isolated-0.1.0"),
        std::env::var("STORY_STREETLAW_TEST").as_deref() == Ok("1")) {
        log!("街头执法快速测试：首次约 10 秒尝试，允许增援。仅本次运行。");
    }
    log::set_verbose(cfg.dev);
    if !cfg.enabled {
        log!("enabled = 0 in {NAME}.ini: nothing to do");
        return;
    }
    if cfg.dev {
        log!("DEVELOPMENT MODE: detailed log. Set dev = 0 in {NAME}.ini for normal play.");
    }

    let Some(img) = game::find_image() else {
        log!("game image unavailable on the VISE script thread");
        return;
    };
    if img.build != game::KNOWN_BUILD {log!("unsupported build");return;}
    log!(
        "game image {} at {:#x}, {} MB, build {}{}",
        img.name,
        img.base,
        img.size >> 20,
        img.build,
        if img.build == game::KNOWN_BUILD { " (Xbox Series 1.0.2.1)" } else { " (NOT 1.0.2.1: commands bind by id, the script table will not match)" }
    );

    let Some(text) = game::text_of(&img) else {
        log!("the game's code can't be read: the mod stays off");
        return;
    };
    let natives = game::Natives::new(game::scan_natives(&img, &text));
    log!("script commands bound: {}", natives.len());
    let world = game::World::find(&img, &text);
    drop(text);
    if world.threads.is_none() && !cfg.in_missions { log!("No mission detection, inactive."); return; }
    log!(
        "ped pool global at game+{:#x}, handle lookup at game+{:#x}",
        world.ped_pool.map_or(0, |a| a - img.base),
        world.handle_fn.map_or(0, |a| a - img.base)
    );

    let mut rt = runtime::Runtime::new(cfg, natives, world, dir);
    if !rt.prepare() {
        log!("the game does not give the mod what it needs in this build: it stays off");
        return;
    }
    runtime::install(rt);
    log!("VISE tick ready; no native detour");
}

unsafe extern "C" {
    fn sl_init(host:*const c_void,info:*mut c_void)->i32;
    fn sl_release(host:*const c_void);
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vise_plugin_init(host:*const c_void,info:*mut c_void)->i32 {
    unsafe {sl_init(host, info)}
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn vise_plugin_shutdown(host:*const c_void) {
    hook::stop("VISE shutdown");
    unsafe {sl_release(host)}
}
#[unsafe(no_mangle)]
pub extern "C" fn sl_frame(module:*mut c_void,_seconds:f64) {
    static INIT:std::sync::Once = std::sync::Once::new();
    if std::panic::catch_unwind(|| {
        INIT.call_once(|| {
            MODULE.store(module as usize,Ordering::Relaxed);
            start();
        });
        hook::frame();
    }).is_err() {hook::stop("VISE tick panic");}
}
