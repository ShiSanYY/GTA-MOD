//! The game, as the compatibility layer mapped it: where its image is, its script commands (bound by
//! their own ids), its ped pool, its script thread table, and guarded calls.
//!
//! Finding the image, binding the script commands by the id each handler carries and walking the
//! ped pool follow ViceHook (MIT, Ethan Aldrich: github.com/0x000NULL/vicehook; the pools' layout
//! was seen in VISE, MIT). The script thread table is VIper's layout for the Xbox Series build
//! 1.0.2.1 (GPL-3.0-or-later, github.com/viper-community/viper). The image and command code comes
//! from VarIable Weather Everywhere (GPL-3.0-or-later). Anything that does not match is left alone.

use std::collections::HashMap;
use std::ffi::c_void;

use crate::log;

/// The build this was made for: `game_scarlett_master.exe` 1.0.2.1 (PE timestamp).
pub const KNOWN_BUILD: u32 = 1_794_606_036;

#[repr(C)]
pub struct NativeCtx {
    pub args: *mut u64,
    pub ret: *mut u64,
    pub argc: i32,
    pub retc: i32,
}

unsafe extern "C" {
    fn sl_call_native(handler: *mut c_void, ctx: *mut NativeCtx) -> i32;
    fn sl_read(dst: *mut c_void, src: *const c_void, n: usize) -> i32;
    fn sl_entity_handle(f: *mut c_void, entity: u64, out2: *mut u64) -> i32;
}

/// Reads a `T` from game memory; `None` if the read faulted.
pub fn read<T: Copy + Default>(addr: usize) -> Option<T> {
    if addr < 0x1_0000 {
        return None;
    }
    let mut v = T::default();
    // SAFETY: the copy is guarded; `v` is ours.
    let code = unsafe { sl_read(&mut v as *mut T as *mut c_void, addr as *const c_void, size_of::<T>()) };
    (code == 0).then_some(v)
}

pub fn read_bytes(addr: usize, n: usize) -> Option<Vec<u8>> {
    if addr < 0x1_0000 {
        return None;
    }
    let mut v = vec![0u8; n];
    // SAFETY: guarded copy into our buffer.
    let code = unsafe { sl_read(v.as_mut_ptr() as *mut c_void, addr as *const c_void, n) };
    (code == 0).then_some(v)
}

/// A pointer value that can point at heap memory.
pub fn plausible(p: usize) -> bool {
    (0x1_0000..0x7FFF_FFFF_0000).contains(&p) && p & 7 == 0
}

// ------------------------------------------------------------------------------------------------
// The image
// ------------------------------------------------------------------------------------------------

/// Module name prefixes the layers give the title's image.
const IMAGE_PREFIXES: [&str; 3] = ["larp-image-", "victory-image-", "darner-image-"];

#[derive(Clone, Debug)]
pub struct Image {
    pub base: usize,
    pub size: u32,
    pub name: String,
    pub build: u32,
    pub text: (u32, u32),
}

fn pe_header(base: usize) -> Option<usize> {
    let e_lfanew: i32 = read(base + 0x3C)?;
    let nt = base + e_lfanew as usize;
    (read::<u32>(nt)? == 0x0000_4550).then_some(nt) // "PE\0\0"
}

fn size_of_image(nt: usize) -> Option<u32> {
    read(nt + 24 + 56) // OptionalHeader.SizeOfImage
}

/// A data directory (rva, size) of the image.
fn directory(nt: usize, index: usize) -> Option<(u32, u32)> {
    let at = nt + 24 + 112 + index * 8; // PE32+ optional header: data directories at +112
    Some((read(at)?, read(at + 4)?))
}

/// Whether the image's CodeView record names `game_scarlett_master.pdb`.
fn names_game_pdb(base: usize, nt: usize, size: u32) -> bool {
    let Some((rva, len)) = directory(nt, 6) else { return false };
    if rva == 0 || rva as u64 + len as u64 > size as u64 {
        return false;
    }
    for i in 0..(len as usize / 28).min(16) {
        let e = base + rva as usize + i * 28;
        let (ty, n, at): (u32, u32, u32) = match (read(e + 12), read(e + 16), read(e + 20)) {
            (Some(a), Some(b), Some(c)) => (a, b, c),
            _ => continue,
        };
        if ty != 2 || at == 0 || n <= 24 || at as u64 + n as u64 > size as u64 {
            continue;
        }
        let Some(rec) = read_bytes(base + at as usize, n as usize) else { continue };
        if &rec[..4] != b"RSDS" {
            continue;
        }
        let path = &rec[24..];
        let end = path.iter().position(|&b| b == 0).unwrap_or(path.len());
        let p = String::from_utf8_lossy(&path[..end]).to_ascii_lowercase();
        if p.ends_with("game_scarlett_master.pdb") {
            return true;
        }
    }
    false
}

fn text_section(nt: usize) -> Option<(u32, u32)> {
    let count: u16 = read(nt + 6)?;
    let opt_size: u16 = read(nt + 20)?;
    let first = nt + 24 + opt_size as usize;
    for i in 0..count as usize {
        let s = first + i * 40;
        let name: [u8; 8] = read(s)?;
        if &name[..6] == b".text\0" {
            let vsize: u32 = read(s + 8)?;
            let va: u32 = read(s + 12)?;
            return Some((va, va + vsize));
        }
    }
    None
}

/// The title's image, once the layer mapped it (the largest module that is it, 64 MB or more).
#[cfg(windows)]
pub fn find_image() -> Option<Image> {
    use windows_sys::Win32::Foundation::HMODULE;
    use windows_sys::Win32::System::ProcessStatus::{EnumProcessModules, GetModuleBaseNameW};
    use windows_sys::Win32::System::Threading::GetCurrentProcess;
    let mut mods = vec![0 as HMODULE; 2048];
    let mut need = 0u32;
    // SAFETY: the buffer is ours and its size is passed.
    let ok = unsafe {
        EnumProcessModules(GetCurrentProcess(), mods.as_mut_ptr(), (mods.len() * size_of::<HMODULE>()) as u32, &mut need)
    };
    if ok == 0 {
        return None;
    }
    let n = (need as usize / size_of::<HMODULE>()).min(mods.len());
    let mut best: Option<Image> = None;
    for &m in &mods[..n] {
        let base = m as usize;
        let mut name = [0u16; 260];
        // SAFETY: as above.
        let len = unsafe { GetModuleBaseNameW(GetCurrentProcess(), m, name.as_mut_ptr(), name.len() as u32) };
        let name = String::from_utf16_lossy(&name[..len as usize]);
        let Some(nt) = pe_header(base) else { continue };
        let Some(size) = size_of_image(nt) else { continue };
        if size < (64 << 20) {
            continue;
        }
        let lower = name.to_ascii_lowercase();
        let known = IMAGE_PREFIXES.iter().any(|p| lower.starts_with(p)) || names_game_pdb(base, nt, size);
        if !known || best.as_ref().is_some_and(|b| b.size >= size) {
            continue;
        }
        let Some(text) = text_section(nt) else { continue };
        let build: u32 = read(nt + 8).unwrap_or(0);
        best = Some(Image { base, size, name, build, text });
    }
    best
}

/// A copy of the image's code, for the scans below.
pub fn text_of(img: &Image) -> Option<Vec<u8>> {
    read_bytes(img.base + img.text.0 as usize, (img.text.1 - img.text.0) as usize)
}

// ------------------------------------------------------------------------------------------------
// Script commands
// ------------------------------------------------------------------------------------------------

/// Every handler opens with `cmp dword [rcx+10h], 0` (the argument count) and a `js` to a cold
/// block that, for a negative count, stores the handler's 64-bit id with `mov r64, imm64`.
/// Reading that id back binds each command to its handler (ViceHook's method: on 1.0.2.1 it finds
/// 6,820 of 6,829, each id unique). Ids seen twice are dropped.
pub fn scan_natives(img: &Image, text: &[u8]) -> HashMap<u64, usize> {
    let base = img.base;
    let mut out = HashMap::new();
    let mut seen: HashMap<u64, u32> = HashMap::new();
    let Some(nt) = pe_header(base) else { return out };
    let Some((pd, pd_len)) = directory(nt, 3) else { return out };
    let (t0, t1) = img.text;
    let Some(funcs) = read_bytes(base + pd as usize, pd_len as usize) else { return out };
    let at = |rva: u32| -> Option<&[u8]> {
        if rva < t0 || rva >= t1 {
            return None;
        }
        Some(&text[(rva - t0) as usize..])
    };
    for f in funcs.chunks_exact(12) {
        let begin = u32::from_le_bytes([f[0], f[1], f[2], f[3]]);
        let end = u32::from_le_bytes([f[4], f[5], f[6], f[7]]);
        if begin < t0 || end > t1 || end.saturating_sub(begin) < 0x10 {
            continue;
        }
        let Some(code) = at(begin) else { continue };
        let len = (end - begin).min(0x50) as usize;
        let code = &code[..len.min(code.len())];
        for o in 0..code.len().saturating_sub(3) {
            if code[o..o + 4] != [0x83, 0x79, 0x10, 0x00] {
                continue;
            }
            let mut target: Option<u32> = None;
            let fn_len = (end - begin) as usize;
            for k in o + 4..(o + 16).min(fn_len.saturating_sub(5)) {
                let Some(c) = at(begin + k as u32) else { break };
                if c.len() < 6 {
                    break;
                }
                if c[0] == 0x78 {
                    target = Some((begin as i64 + k as i64 + 2 + c[1] as i8 as i64) as u32);
                    break;
                }
                if c[0] == 0x0F && c[1] == 0x88 {
                    let d = i32::from_le_bytes([c[2], c[3], c[4], c[5]]);
                    target = Some((begin as i64 + k as i64 + 6 + d as i64) as u32);
                    break;
                }
            }
            let Some(tgt) = target else { break };
            let Some(cold) = at(tgt) else { break };
            if cold.len() < 24 {
                break;
            }
            for k in 0..14 {
                if (cold[k] == 0x48 || cold[k] == 0x49) && (0xB8..=0xBF).contains(&cold[k + 1]) {
                    let id = u64::from_le_bytes(cold[k + 2..k + 10].try_into().unwrap());
                    let n = seen.entry(id).or_insert(0);
                    *n += 1;
                    if *n == 1 {
                        out.insert(id, base + begin as usize);
                    } else {
                        out.remove(&id);
                    }
                    break;
                }
            }
            break;
        }
    }
    out
}

/// An entity as the script commands take it: two cells.
#[derive(Clone, Copy, PartialEq, Eq, Hash, Debug, Default)]
pub struct Ent {
    pub a: u64,
    pub b: u64,
}

impl Ent {
    pub const NONE: Ent = Ent { a: 0, b: 0 };
    pub fn is_none(&self) -> bool {
        self.a == 0 && self.b == 0
    }
}

/// The argument cells of one call. An entity or a vector takes two cells.
#[derive(Clone, Copy, Default)]
pub struct Args {
    cells: [u64; 16],
    n: usize,
}

impl Args {
    pub fn new() -> Self {
        Args::default()
    }
    fn push(mut self, v: u64) -> Self {
        if self.n < self.cells.len() {
            self.cells[self.n] = v;
            self.n += 1;
        }
        self
    }
    pub fn ent(self, e: Ent) -> Self {
        self.push(e.a).push(e.b)
    }
    pub fn int(self, v: i32) -> Self {
        self.push(v as i64 as u64)
    }
    pub fn uint(self, v: u32) -> Self {
        self.push(v as u64)
    }
    pub fn float(self, v: f32) -> Self {
        self.push(v.to_bits() as u64)
    }
    pub fn flag(self, v: bool) -> Self {
        self.push(v as u64)
    }
    pub fn vec(self, v: [f32; 3]) -> Self {
        let lo = v[0].to_bits() as u64 | (v[1].to_bits() as u64) << 32;
        let hi = v[2].to_bits() as u64;
        self.push(lo).push(hi)
    }
    pub fn cells(&self) -> &[u64] {
        &self.cells[..self.n]
    }
}

/// The result cells of one call.
#[derive(Clone, Copy, Default)]
pub struct Ret(pub [u64; 4]);

impl Ret {
    pub fn flag(&self) -> bool {
        self.0[0] & 0xFF != 0
    }
    pub fn int(&self) -> i32 {
        self.0[0] as u32 as i32
    }
    pub fn uint(&self) -> u32 {
        self.0[0] as u32
    }
    pub fn float(&self) -> f32 {
        f32::from_bits(self.0[0] as u32)
    }
    pub fn ent(&self) -> Ent {
        Ent { a: self.0[0], b: self.0[1] }
    }
    pub fn vec(&self) -> [f32; 3] {
        [f32::from_bits(self.0[0] as u32), f32::from_bits((self.0[0] >> 32) as u32), f32::from_bits(self.0[1] as u32)]
    }
}

/// The bound commands, and the faults seen.
pub struct Natives {
    map: HashMap<u64, usize>,
    pub faults: u32,
    pub calls: u64,
}

impl Natives {
    pub fn new(map: HashMap<u64, usize>) -> Self {
        Natives { map, faults: 0, calls: 0 }
    }

    pub fn has(&self, id: u64) -> bool {
        self.map.contains_key(&id)
    }

    pub fn handler(&self, id: u64) -> Option<usize> {
        self.map.get(&id).copied()
    }

    pub fn len(&self) -> usize {
        self.map.len()
    }

    pub fn is_empty(&self) -> bool {
        self.map.is_empty()
    }

    /// Calls a command; its result cells, or `None` (unbound, or it faulted).
    ///
    /// # Safety
    /// On a game script thread (inside a command handler), with the arguments the command takes.
    pub unsafe fn call(&mut self, id: u64, args: Args) -> Option<Ret> {
        let h = self.handler(id)?;
        let mut a = args.cells;
        let mut r = [0u64; 4];
        let mut ctx = NativeCtx { args: a.as_mut_ptr(), ret: r.as_mut_ptr(), argc: args.n as i32, retc: 4 };
        self.calls += 1;
        // SAFETY: guarded; the caller vouches for the thread and the arguments.
        let code = unsafe { sl_call_native(h as *mut c_void, &mut ctx) };
        if code != 0 {
            self.faults += 1;
            log!("command {id:#018x} faulted ({:#010x})", code as u32);
            return None;
        }
        Some(Ret(r))
    }
}

// ------------------------------------------------------------------------------------------------
// Patterns and sites
// ------------------------------------------------------------------------------------------------

/// "48 8B ? 0D": bytes, `?` for any.
fn parse_pattern(p: &str) -> Vec<Option<u8>> {
    p.split_whitespace().map(|t| if t.starts_with('?') { None } else { u8::from_str_radix(t, 16).ok() }).collect()
}

/// The RVA of the one place in the code the pattern matches (`None`: no match, or more than one).
pub fn find_pattern(img: &Image, text: &[u8], pattern: &str) -> Option<u32> {
    let pat = parse_pattern(pattern);
    let first = pat.first().copied().flatten()?;
    if text.len() < pat.len() {
        return None;
    }
    let mut found: Option<usize> = None;
    let last = text.len() - pat.len();
    let mut i = 0;
    while i <= last {
        match text[i..=last].iter().position(|&b| b == first) {
            None => break,
            Some(k) => i += k,
        }
        if pat.iter().enumerate().all(|(k, p)| p.is_none_or(|b| text[i + k] == b)) {
            if found.is_some() {
                return None;
            }
            found = Some(i);
        }
        i += 1;
    }
    found.map(|o| img.text.0 + o as u32)
}

/// A place in the image whose bytes must match before it is used.
pub struct Site {
    pub name: &'static str,
    pub rva: u32,
    pub bytes: &'static [u8],
}

pub const SCRIPT_THREADS_READ: Site = Site {
    name: "script thread table read",
    rva: 0x029D_5EB0,
    bytes: &[0x0f, 0xb7, 0x05, 0xa9, 0x19, 0x42, 0x07, 0x48, 0x85, 0xc0, 0x74, 0x27, 0x48, 0x8b, 0x0d, 0x95, 0x19, 0x42, 0x07, 0x31, 0xd2, 0x4c, 0x8b, 0x04],
};

/// The RVA a `rip`-relative operand points at: its 32-bit displacement sits at `disp_at` (from the
/// site's start) and the instruction ends at `end`.
pub fn rip_target(site_rva: u32, bytes: &[u8], disp_at: usize, end: usize) -> u32 {
    let d = i32::from_le_bytes(bytes[disp_at..disp_at + 4].try_into().unwrap());
    (site_rva as i64 + end as i64 + d as i64) as u32
}

/// Whether the site's bytes are there.
pub fn verify(img: &Image, s: &Site) -> bool {
    match read_bytes(img.base + s.rva as usize, s.bytes.len()) {
        Some(b) if b == s.bytes => true,
        Some(b) => {
            log!("site {} at rva {:#010x} does not match this build ({:02x?}): left alone", s.name, s.rva, &b[..8.min(b.len())]);
            false
        }
        None => {
            log!("site {} at rva {:#010x} could not be read: left alone", s.name, s.rva);
            false
        }
    }
}

/// The ped pool: `sub rsp, 28h; call (capacity); mov rcx, [pool]; sub eax, [rcx+10h]`, what the
/// free-slot count of the ped pool reads (ViceHook's pattern; the global is at game+0xABB6918 on 1.0.2.1).
pub const PED_POOL_PATTERN: &str = "48 83 EC 28 E8 ? ? ? ? 48 8B 0D ? ? ? ? 2B 41 10 89 C1 C1 F9 1F";
/// The script handle of an entity, `void(entity, out16, mode)` (ViceHook's pattern; game+0x2A6520 on 1.0.2.1).
pub const ENTITY_HANDLE_PATTERN: &str =
    "41 56 56 57 53 48 83 EC 38 C5 F8 57 C0 48 89 D6 48 89 CF C5 F8 29 44 24 20 41 83 F8 02 74 20 41 83 F8 01 75 1E";

/// A pool's header (layout seen in VISE, as ViceHook reads it).
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
struct PoolHeader {
    storage: u64,
    stride: u32,
    capacity: u32,
    used: u32,
    reserved: u32,
    pages: u64,
    free_head: u64,
    slots: u64,
    mask: u32,
    pad: u32,
}

/// What a walk of the ped pool saw.
#[derive(Clone, Copy, Default, Debug, PartialEq)]
pub struct PoolStats {
    pub capacity: u32,
    pub used: u32,
    pub peds: u32,
    pub handles: u32,
}

/// The engine's own tables: the ped pool, the handle lookup, the script threads.
pub struct World {
    /// The global holding the ped pool's header pointer.
    pub ped_pool: Option<usize>,
    /// `void(entity, out16, mode)`.
    pub handle_fn: Option<usize>,
    /// `u16` count and `*const *const thread`.
    pub threads: Option<(usize, usize)>,
}

impl World {
    pub fn find(img: &Image, text: &[u8]) -> World {
        let b = img.base;
        let ped_pool = find_pattern(img, text, PED_POOL_PATTERN).map(|rva| {
            let o = (rva - img.text.0) as usize;
            b + rip_target(rva, &text[o..o + 16], 12, 16) as usize
        });
        let handle_fn = find_pattern(img, text, ENTITY_HANDLE_PATTERN).map(|rva| b + rva as usize);
        let threads = verify(img, &SCRIPT_THREADS_READ).then(|| {
            let s = &SCRIPT_THREADS_READ;
            (b + rip_target(s.rva, s.bytes, 3, 7) as usize, b + rip_target(s.rva, s.bytes, 15, 19) as usize)
        });
        World { ped_pool, handle_fn, threads }
    }

    /// Every ped the game has, as script handles, into `out`. `None`: the pool can't be read.
    pub fn peds(&self, out: &mut Vec<Ent>) -> Option<PoolStats> {
        out.clear();
        let (global, f) = (self.ped_pool?, self.handle_fn?);
        let at = read::<usize>(global)?;
        let h: PoolHeader = read(at)?;
        if h.storage < 0x1_0000 || h.slots < 0x1_0000 || !(0x40..=0x4000).contains(&h.stride) || h.capacity == 0 || h.capacity > 65536 || h.mask == 0 {
            return None;
        }
        let flags = read_bytes(h.slots as usize, h.capacity as usize * 4)?;
        let mut st = PoolStats { capacity: h.capacity, used: h.used, peds: 0, handles: 0 };
        for i in 0..h.capacity as usize {
            let fl = u32::from_le_bytes(flags[i * 4..i * 4 + 4].try_into().unwrap());
            if fl & h.mask != h.mask {
                continue;
            }
            let e = h.storage as usize + i * h.stride as usize;
            // The entity's type: 3 is a ped.
            if read::<u8>(e + 0x30) != Some(3) {
                continue;
            }
            st.peds += 1;
            let mut cells = [0u64; 2];
            // SAFETY: guarded call of the game's own lookup, mode 0 (read only).
            let code = unsafe { sl_entity_handle(f as *mut c_void, e as u64, cells.as_mut_ptr()) };
            if code != 0 || cells.iter().any(|&c| c == 0 || c == u64::MAX || c as u32 == u32::MAX || (c >> 32) as u32 == u32::MAX) {
                continue;
            }
            st.handles += 1;
            out.push(Ent { a: cells[0], b: cells[1] });
        }
        Some(st)
    }

    /// The name hashes of the running script threads (`None`: the table can't be read).
    pub fn running_scripts(&self) -> Option<Vec<u32>> {
        // GtaThread fields (VIper's layout): name hash, state (1 to 3 while running), id.
        const NAME_HASH: usize = 0x2B8;
        const STATE: usize = 836;
        const ID: usize = 840;
        let (count_at, table_at) = self.threads?;
        let n = read::<u16>(count_at)? as usize;
        let table = read::<usize>(table_at)?;
        if !plausible(table) || n > 4096 {
            return None;
        }
        let mut out = Vec::with_capacity(n);
        for i in 0..n.min(1024) {
            let Some(p) = read::<usize>(table + 8 * i) else { continue };
            if !plausible(p) {
                continue;
            }
            let id = read::<u32>(p + ID).unwrap_or(0);
            let state = read::<u8>(p + STATE).unwrap_or(0);
            if id == 0 || !(1..=3).contains(&state) {
                continue;
            }
            if let Some(h) = read::<u32>(p + NAME_HASH) {
                out.push(h);
            }
        }
        Some(out)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cells_of_arguments() {
        let e = Ent { a: 0xE710_E08C_71E2_6769, b: 0x0002_0003_6B24_F047 };
        let a = Args::new().ent(e).int(-1).float(2.0).flag(true).vec([1.0, 2.0, 3.0]);
        let c = a.cells();
        assert_eq!(c.len(), 7);
        assert_eq!((c[0], c[1]), (e.a, e.b));
        assert_eq!(c[2], u64::MAX);
        assert_eq!(c[3], 2.0f32.to_bits() as u64);
        assert_eq!(c[4], 1);
        assert_eq!(c[5], 1.0f32.to_bits() as u64 | (2.0f32.to_bits() as u64) << 32);
        assert_eq!(c[6], 3.0f32.to_bits() as u64);
    }

    #[test]
    fn results() {
        let r = Ret([1.5f32.to_bits() as u64 | (2.5f32.to_bits() as u64) << 32, 3.5f32.to_bits() as u64, 0, 0]);
        assert_eq!(r.vec(), [1.5, 2.5, 3.5]);
        assert_eq!(Ret([0x100, 0, 0, 0]).flag(), false);
        assert_eq!(Ret([0xFFFF_FFFF, 0, 0, 0]).int(), -1);
    }

    #[test]
    fn a_pattern_must_match_once() {
        let img = Image { base: 0, size: 0, name: String::new(), build: 0, text: (0x1000, 0x1010) };
        let text = [0x90, 0x48, 0x8B, 0x0D, 0x11, 0x22, 0x33, 0x44, 0x2B, 0x41, 0x10, 0x90, 0x90, 0x90, 0x90, 0x90];
        assert_eq!(find_pattern(&img, &text, "48 8B 0D ? ? ? ? 2B 41 10"), Some(0x1001));
        assert_eq!(find_pattern(&img, &text, "90 90"), None, "several matches are no match");
        assert_eq!(find_pattern(&img, &text, "48 8B 0E"), None);
        assert_eq!(rip_target(0x1001, &text[1..], 3, 7), (0x1001 + 7 + 0x4433_2211u32 as i64) as u32);
    }
}
