//! VISE invokes this on the game script thread. Keep StreetLaw's 30 ms throttle.
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};

use windows_sys::Win32::System::SystemInformation::GetTickCount64;


use crate::log;


static TICKING: AtomicBool = AtomicBool::new(false);
static LAST_TICK: AtomicU64 = AtomicU64::new(0);
static STOPPED: AtomicBool = AtomicBool::new(false);

/// Real ms between ticks.
const TICK_MS: u64 = 30;

/// Stops ticking for good (after a panic, say); the detour then only passes calls on.
pub fn stop(why: &str) {
    if !STOPPED.swap(true, Ordering::SeqCst) {
        log!("stopped: {why}. The game carries on without the mod.");
    }
}

pub fn frame() {
    if !STOPPED.load(Ordering::Relaxed) {
        // SAFETY: no arguments.
        let now = unsafe { GetTickCount64() };
        if now.wrapping_sub(LAST_TICK.load(Ordering::Relaxed)) >= TICK_MS
            && TICKING.compare_exchange(false, true, Ordering::Acquire, Ordering::Relaxed).is_ok()
        {
            LAST_TICK.store(now, Ordering::Relaxed);
            if catch_unwind(AssertUnwindSafe(crate::runtime::tick)).is_err() {
                stop("a panic in the tick");
            }
            TICKING.store(false, Ordering::Release);
        }
    }
}
