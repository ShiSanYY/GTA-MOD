//! The mod at work, on a game script thread: a few times a second it reads the peds near the
//! player, lets [`brain`](crate::brain) decide, and gives the game the tasks that follow.
//!
//! What it never does: touch a mission's peds, task a ped that is in the air, on the ground or in
//! a vehicle (a task given to a falling ped took the game down in testing), or keep hold of
//! anyone while a story mission, a loading screen or a character switch runs.

use std::collections::{HashMap, HashSet};
use std::path::PathBuf;
use std::sync::Mutex;

use windows_sys::Win32::System::Performance::{QueryPerformanceCounter, QueryPerformanceFrequency};
use windows_sys::Win32::System::SystemInformation::GetTickCount64;

use crate::brain::{self, Action, Brain, PLAYER, Ped, Scene};
use crate::config::Config;
use crate::game::{Args, Ent, Natives, PoolStats, Ret, World};
use crate::ids;
use crate::{dlog, log};

/// The script that runs a story mission (as VarIable Weather Everywhere tells one: VIper's name hash).
const MISSION_CONTROLLER: u32 = 0xB63F_E7D7;
/// The police's relationship group (seen in game on `s_m_x_vc_policedispatch_00`).
pub const COP_GROUP: u32 = 0xA49E_591C;
/// The hands-up task, as `GET_SCRIPT_TASK_STATUS` names it (seen in game: 1 while it runs, 7 without).
const TASK_HANDS_UP: u32 = 97;
/// Population types of the game's own street peds (seen: an ambient civilian is 6, the player 7,
/// a ped a script made 8).
const AMBIENT_POP: std::ops::RangeInclusive<i32> = 1..=6;
const SCRIPT_POP: i32 = 8;
/// The officers' pistol (ViceHook's name for it: WEAPONSPEC_PISTOL_SERVICE_DEFAULT) and what one of the
/// mod's shots takes (seen in game: 30 asked took 25 to 31 off a ped's 150).
const SERVICE_PISTOL: u32 = 0x6370_1876;
/// An officer gets out of its car under this speed (m/s).
const LEAVE_SPEED: f32 = 1.5;
const SHOT_DAMAGE: i32 = 30;

/// A ped the mod changed, to put back.
#[derive(Clone, Copy, Default)]
struct Held {
    ent: Ent,
    blocked: bool,
    cuffed: bool,
}

#[derive(Default)]
struct Stats {
    scans: u32,
    total_us: u64,
    max_us: u64,
    calls: u64,
    near: usize,
    cops: usize,
    violent: usize,
    pool: PoolStats,
    last_report: u64,
}

pub struct Runtime {
    cfg: Config,
    n: Natives,
    world: World,
    brain: Brain,
    ents: HashMap<u64, Ent>,
    taskable: HashSet<u64>,
    /// Officers in a vehicle the mod may tell to get out.
    seated: HashSet<u64>,
    /// Each looked-at ped's relationship group and whether it is one of the street's own (not a script's).
    groups: HashMap<u64, (u32, bool)>,
    dir: PathBuf,
    last_do: u64,
    handles: Vec<Ent>,
    peds: Vec<Ped>,
    held: HashMap<u64, Held>,
    /// Peds seen shooting between two scans (the game's flag lasts a frame), and when each officer's
    /// shots were last written to the log.
    fired: HashSet<u64>,
    fire_logged: HashMap<u64, u64>,
    /// When each officer may fire next, and how many shots the mod has made.
    next_shot: HashMap<u64, u64>,
    /// Peds whose model was looked up: whether it is a gang's.
    gang: HashMap<u64, bool>,
    /// Victims told it is over, and when each gets its own reactions back.
    calmed: HashMap<u64, (Ent, u64)>,
    shots: u32,
    rng: u64,
    now: u64,
    player: Ent,
    last_scan: u64,
    last_roster: u64,
    last_mission_check: u64,
    in_mission: bool,
    mission_known: bool,
    pause: Option<&'static str>,
    pool_ok: Option<bool>,
    stats: Stats,
    qpf: i64,
}

static RT: Mutex<Option<Runtime>> = Mutex::new(None);

fn qpc() -> i64 {
    let mut v = 0i64;
    // SAFETY: writes the value we pass.
    unsafe { QueryPerformanceCounter(&mut v) };
    v
}

impl Runtime {
    pub fn new(cfg: Config, n: Natives, world: World, dir: PathBuf) -> Self {
        let mut qpf = 0i64;
        // SAFETY: writes the value we pass.
        unsafe { QueryPerformanceFrequency(&mut qpf) };
        let brain = Brain::new(cfg.tuning.clone());
        Runtime {
            cfg,
            n,
            world,
            brain,
            ents: HashMap::new(),
            taskable: HashSet::new(),
            seated: HashSet::new(),
            groups: HashMap::new(),
            dir,
            last_do: 0,
            handles: Vec::new(),
            peds: Vec::new(),
            held: HashMap::new(),
            fired: HashSet::new(),
            fire_logged: HashMap::new(),
            next_shot: HashMap::new(),
            gang: HashMap::new(),
            calmed: HashMap::new(),
            shots: 0,
            rng: 0x9E37_79B9_7F4A_7C15,
            now: 0,
            player: Ent::NONE,
            last_scan: 0,
            last_roster: 0,
            last_mission_check: 0,
            in_mission: false,
            mission_known: false,
            pause: None,
            pool_ok: None,
            stats: Stats::default(),
            qpf: qpf.max(1),
        }
    }

    /// Whether the mod has what it needs in this build.
    pub fn prepare(&mut self) -> bool {
        let missing: Vec<&str> = ids::ALL.iter().filter(|(i, ..)| !self.n.has(*i)).map(|(_, n, ..)| *n).collect();
        if !missing.is_empty() {
            log!("commands not found: {}", missing.join(", "));
        }
        match (self.world.ped_pool, self.world.handle_fn) {
            (Some(_), Some(_)) => {}
            (p, h) => {
                log!(
                    "the ped pool{} can't be found in this build: no way to see the street, the mod stays off",
                    match (p, h) {
                        (None, None) => " and the handle lookup",
                        (Some(_), None) => "'s handle lookup",
                        _ => "",
                    }
                );
                return false;
            }
        }
        if self.world.threads.is_none() {
            log!("the script thread table is not where 1.0.2.1 has it: story missions can't be told apart");
        }
        let need = [
            ids::PLAYER_PED_ID,
            ids::GET_ENTITY_COORDS,
            ids::GET_PED_RELATIONSHIP_GROUP_HASH,
            ids::IS_PED_IN_COMBAT,
            ids::IS_PED_IN_MELEE_COMBAT,
            ids::TASK_GO_TO_ENTITY,
            ids::TASK_HANDS_UP,
            ids::CUFF_PED,
            ids::CLEAR_PED_TASKS,
        ];
        need.iter().all(|i| self.n.has(*i))
    }

    // ---- calls -------------------------------------------------------------------------------

    fn call(&mut self, id: u64, a: Args) -> Option<Ret> {
        // SAFETY: only reached from `frame`, on a game script thread; the arguments are each
        // command's own (ViceHook's table, the ones used here seen working in game).
        unsafe { self.n.call(id, a) }
    }
    fn flag(&mut self, id: u64, a: Args) -> bool {
        self.call(id, a).is_some_and(|r| r.flag())
    }
    fn of(e: Ent) -> Args {
        Args::new().ent(e)
    }

    // ---- when to keep out --------------------------------------------------------------------

    fn check_mission(&mut self, now: u64) {
        if self.last_mission_check != 0 && now - self.last_mission_check < 1000 {
            return;
        }
        self.last_mission_check = now.max(1);
        let Some(scripts) = self.world.running_scripts() else {
            if self.mission_known {
                log!("the script table stopped being readable: story missions can't be told apart now");
            }
            self.mission_known = false;
            self.in_mission = false;
            return;
        };
        if !self.mission_known {
            log!("script table readable: {} scripts running", scripts.len());
        }
        self.mission_known = true;
        self.in_mission = scripts.contains(&MISSION_CONTROLLER);
    }

    /// Why the mod keeps out right now, if it does.
    fn gate(&mut self, now: u64) -> Option<&'static str> {
        if self.flag(ids::GET_IS_LOADING_SCREEN_ACTIVE, Args::new()) {
            return Some("a loading screen");
        }
        if self.flag(ids::IS_SCREEN_FADED_OUT, Args::new()) {
            return Some("the screen is faded out");
        }
        if self.flag(ids::IS_PLAYER_SWITCH_IN_PROGRESS, Args::new()) {
            return Some("a character switch");
        }
        self.check_mission(now);
        if self.in_mission && !self.cfg.in_missions {
            return Some("a story mission");
        }
        None
    }

    // ---- the scan ----------------------------------------------------------------------------

    /// One tick (about 30 a second); most return at once.
    pub fn frame(&mut self) {
        // SAFETY: no arguments.
        let now = unsafe { GetTickCount64() };
        // With no case open the street is looked at half as often.
        let every = if self.brain.cases.is_empty() { self.cfg.scan_ms * 2 } else { self.cfg.scan_ms };
        if now.wrapping_sub(self.last_scan) < every {
            self.watch_shots(now);
            return;
        }
        self.last_scan = now;
        let (t0, c0) = (qpc(), self.n.calls);
        self.scan(now);
        let us = ((qpc() - t0).max(0) as u64) * 1_000_000 / self.qpf as u64;
        self.stats.scans += 1;
        self.stats.total_us += us;
        self.stats.max_us = self.stats.max_us.max(us);
        self.stats.calls += self.n.calls - c0;
        self.report(now);
        if self.n.faults >= 20 {
            crate::hook::stop("20 faults in game commands");
        }
    }

    /// Between two scans, while officers use force: who fires (a shot shows for one frame only).
    fn watch_shots(&mut self, now: u64) {
        if self.pause.is_some() {
            return;
        }
        let mut keys: Vec<(u64, bool)> = Vec::new();
        for c in self.brain.cases.iter().filter(|c| c.phase == brain::Phase::Force) {
            keys.push((c.suspect, false));
            keys.extend(c.officers.iter().map(|&k| (k, true)));
        }
        for (k, officer) in keys {
            let Some(&e) = self.ents.get(&k) else { continue };
            if self.fired.contains(&k) || !self.flag(ids::IS_PED_SHOOTING, Self::of(e)) {
                continue;
            }
            self.fired.insert(k);
            if officer && self.fire_logged.get(&k).is_none_or(|&t| now - t >= 5000) {
                self.fire_logged.insert(k, now);
                log!("officer {k:#x} fires");
            }
        }
    }

    fn random(&mut self) -> u32 {
        self.rng ^= self.rng << 13;
        self.rng ^= self.rng >> 7;
        self.rng ^= self.rng << 17;
        (self.rng >> 32) as u32
    }

    fn scan(&mut self, now: u64) {
        self.now = now;
        let pause = self.gate(now);
        if pause != self.pause {
            match pause {
                Some(why) => log!("keeping out: {why}"),
                None => log!("back at work"),
            }
            self.pause = pause;
            if pause.is_some() {
                self.let_go(now);
            }
        }
        if pause.is_some() {
            return;
        }
        let Some(player) = self.call(ids::PLAYER_PED_ID, Args::new()).map(|r| r.ent()).filter(|e| !e.is_none()) else {
            return;
        };
        self.player = player;
        let Some(ppos) = self.call(ids::GET_ENTITY_COORDS, Self::of(player).flag(true)).map(|r| r.vec()) else {
            return;
        };
        let wanted = self.call(ids::GET_PLAYER_WANTED_LEVEL, Self::of(player)).is_some_and(|r| r.int() > 0);

        let mut handles = std::mem::take(&mut self.handles);
        let pool = self.world.peds(&mut handles);
        match (pool, self.pool_ok) {
            (Some(st), ok) if ok != Some(true) => {
                log!("ped pool readable: {} peds of {} slots, {} with a handle", st.peds, st.capacity, st.handles);
                self.pool_ok = Some(true);
            }
            (None, ok) if ok != Some(false) => {
                log!("the ped pool can't be read right now");
                self.pool_ok = Some(false);
            }
            _ => {}
        }
        self.stats.pool = pool.unwrap_or_default();

        // First the plain facts of each ped, then who fights whom.
        let t = self.brain.tuning.clone();
        let near = t.scene_m + t.witness_m;
        let far = near.max(t.scene_m + t.dispatch_m);
        self.ents.clear();
        self.taskable.clear();
        self.seated.clear();
        self.groups.clear();
        // In development, every 10 s, a line for each ped within 30 m of the player.
        let roster = self.cfg.dev && now - self.last_roster >= 10_000;
        if roster {
            self.last_roster = now;
            let me = self.player;
            let hp = self.call(ids::GET_ENTITY_HEALTH, Self::of(me)).map_or(0, |r| r.int());
            dlog!("roster, the player at {hp} hp (peds within 30 m, and every officer): key, group, population type, owning script, model, what it is doing");
        }
        let mut peds = std::mem::take(&mut self.peds);
        peds.clear();
        for &e in &handles {
            if e == player {
                continue;
            }
            let Some(pos) = self.call(ids::GET_ENTITY_COORDS, Self::of(e).flag(true)).map(|r| r.vec()) else { continue };
            let d = brain::dist(pos, ppos);
            if !(d <= far) || (d < 1.0 && self.flag(ids::IS_PED_A_PLAYER, Self::of(e))) {
                continue;
            }
            if let Some(p) = self.facts(e, pos, d, d <= near, roster) {
                self.ents.insert(p.key, e);
                if p.taskable {
                    self.taskable.insert(p.key);
                } else if p.cop && p.in_vehicle && p.ambient && !p.dead {
                    self.seated.insert(p.key);
                }
                peds.push(p);
            }
        }
        self.handles = handles;
        self.fired.clear();
        self.targets(&mut peds, player, ppos);
        self.stats.near = peds.len();
        self.stats.cops = peds.iter().filter(|p| p.cop).count();
        self.stats.violent = peds.iter().filter(|p| !p.cop && p.combat && (p.melee || p.shooting || p.armed)).count();

        let actions = self.brain.step(&Scene { now, player: ppos, player_wanted: wanted, peds: &peds });
        self.peds = peds;
        if self.cfg.dev && now - self.last_do >= 1000 {
            self.last_do = now;
            self.dev_command(ppos);
        }
        for a in actions {
            self.exec(a);
        }
        // Victims told it was over get their own reactions back.
        let due: Vec<(u64, Ent)> = self.calmed.iter().filter(|(_, v)| now >= v.1).map(|(k, v)| (*k, v.0)).collect();
        for (k, e) in due {
            self.calmed.remove(&k);
            if self.ents.contains_key(&k) {
                self.call(ids::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, Self::of(e).flag(false));
            }
        }
        // A held ped that left the world is forgotten.
        let ents = &self.ents;
        self.held.retain(|k, _| ents.contains_key(k));
    }

    /// Whether a ped's model is one of the gangs' (asked once for each ped).
    fn is_gang(&mut self, e: Ent) -> bool {
        if let Some(&g) = self.gang.get(&e.b) {
            return g;
        }
        if self.gang.len() > 4000 {
            self.gang.clear();
        }
        let g = self.call(ids::GET_ENTITY_MODEL, Self::of(e)).is_some_and(|r| crate::models::is_gang(r.0[0]));
        self.gang.insert(e.b, g);
        g
    }

    /// One ped's facts; `None` for what the mod has no business with (an animal, a far civilian).
    fn facts(&mut self, e: Ent, pos: [f32; 3], d: f32, near: bool, roster: bool) -> Option<Ped> {
        if !self.flag(ids::IS_PED_HUMAN, Self::of(e)) {
            return None;
        }
        let group = self.call(ids::GET_PED_RELATIONSHIP_GROUP_HASH, Self::of(e)).map_or(0, |r| r.uint());
        let cop = group == COP_GROUP;
        if !near && !cop {
            return None;
        }
        let dead = self.flag(ids::IS_ENTITY_DEAD, Self::of(e)) || self.flag(ids::IS_PED_DEAD_OR_DYING, Self::of(e).flag(true));
        let pop = self.call(ids::GET_ENTITY_POPULATION_TYPE, Self::of(e)).map_or(0, |r| r.int());
        // The street's own peds; a script's only when asked for (and a test's, never as officers).
        let street = AMBIENT_POP.contains(&pop) && !self.flag(ids::IS_ENTITY_A_MISSION_ENTITY, Self::of(e));
        let ambient = street || (pop == SCRIPT_POP && (self.cfg.event_peds || (self.cfg.dev && self.cfg.dev_scripted && !cop)));
        self.groups.insert(e.b, (group, street));
        // A gang member fights when it picks a fight (seen in game on `g_m_m_koltandassoc_00` in the street and
        // on a `g_m_m_m7mara_00` a test made); a civilian or a junkie told to fight runs away.
        let tough = street && !cop && near && self.is_gang(e);
        let far_officer = roster && cop && d > 30.0;
        let mut p = Ped { key: e.b, pos, cop, ambient, dead, group, tough, ..Ped::default() };
        if dead {
            if roster && (d <= 30.0 || cop) {
                dlog!("  {:#x} group {group:#010x} pop {pop} at {d:.0} m: dead{}", e.b, if cop { " OFFICER" } else { "" });
            }
            return Some(p);
        }
        let ragdoll = self.flag(ids::IS_PED_RAGDOLL, Self::of(e));
        let hp = self.call(ids::GET_ENTITY_HEALTH, Self::of(e)).map_or(0, |r| r.int());
        p.down = ragdoll || (hp <= 15 && self.flag(ids::WAS_PED_KNOCKED_OUT, Self::of(e)));
        p.cuffed = self.flag(ids::IS_PED_CUFFED, Self::of(e));
        p.combat = self.flag(ids::IS_PED_IN_COMBAT, Self::of(e).ent(Ent::NONE));
        p.melee = self.flag(ids::IS_PED_IN_MELEE_COMBAT, Self::of(e));
        p.shooting = self.flag(ids::IS_PED_SHOOTING, Self::of(e)) || self.fired.contains(&e.b);
        p.hurt = cop && hp <= 75;
        // 4: a firearm, in the numbering the earlier games used for this command.
        p.armed = self.flag(ids::IS_PED_ARMED, Self::of(e).int(4));
        p.fleeing = self.flag(ids::IS_PED_FLEEING, Self::of(e));
        // 1: the task runs. 0 is "waiting to start", and a ped was seen to stay there, still beating its victim.
        p.hands_up = self.held.contains_key(&p.key)
            && self.call(ids::GET_SCRIPT_TASK_STATUS, Self::of(e).uint(TASK_HANDS_UP).flag(true)).is_some_and(|r| r.int() == 1);
        p.in_vehicle = self.flag(ids::IS_PED_IN_ANY_VEHICLE, Self::of(e).flag(false).flag(false).flag(false));
        p.taskable = ambient
            && !p.down
            && !p.in_vehicle
            && !self.flag(ids::IS_ENTITY_IN_AIR, Self::of(e))
            && !self.flag(ids::IS_PED_FALLING, Self::of(e))
            && !self.flag(ids::IS_PED_SWIMMING, Self::of(e));
        if roster && (d <= 30.0 || far_officer) {
            let script = self.call(ids::GET_ENTITY_SCRIPT, Self::of(e)).map_or(0, |r| r.uint());
            let model = self.call(ids::GET_ENTITY_MODEL, Self::of(e)).map_or(0, |r| r.0[0]);
            let armed: Vec<bool> = [1, 2, 4, 7].iter().map(|&f| self.flag(ids::IS_PED_ARMED, Self::of(e).int(f))).collect();
            let player = self.player;
            let on_player = p.combat && self.flag(ids::IS_PED_IN_COMBAT, Self::of(e).ent(player));
            dlog!(
                "  {:#x} (first cell {:#x}) group {group:#010x} pop {pop} script {script} model {model:#x} at {d:.0} m hp {hp}:{}{}{}{}{}{}{}{}{}{}{} armed(1,2,4,7) {armed:?}",
                e.b,
                e.a,
                if p.in_vehicle { " in-vehicle" } else { "" },
                if cop { " OFFICER" } else { "" },
                if ambient { " ambient" } else { " not-ambient" },
                if p.taskable { " taskable" } else { "" },
                if p.combat { " combat" } else { "" },
                if on_player { " WITH-THE-PLAYER" } else { "" },
                if p.melee { " melee" } else { "" },
                if p.shooting { " shooting" } else { "" },
                if p.fleeing { " fleeing" } else { "" },
                if p.cuffed { " cuffed" } else { "" },
                if p.down { " down" } else { "" },
            );
        }
        Some(p)
    }

    /// Whom each fighting ped fights: the player, or the nearest ped it is in combat with.
    fn targets(&mut self, peds: &mut [Ped], player: Ent, ppos: [f32; 3]) {
        let spots: Vec<(u64, [f32; 3], bool)> = peds.iter().map(|p| (p.key, p.pos, p.dead)).collect();
        for p in peds.iter_mut().filter(|p| !p.dead && (p.combat || p.melee)) {
            let Some(&e) = self.ents.get(&p.key) else { continue };
            let to_player = brain::dist(p.pos, ppos);
            if to_player <= 30.0 {
                p.hurt_by_player = self.flag(ids::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, Self::of(e).ent(player).flag(true).flag(true));
            }
            if !p.combat {
                continue;
            }
            if to_player <= 40.0 && self.flag(ids::IS_PED_IN_COMBAT, Self::of(e).ent(player)) {
                p.target = Some(PLAYER);
                continue;
            }
            let mut others: Vec<(u64, f32)> =
                spots.iter().filter(|(k, _, dead)| *k != p.key && !dead).map(|(k, pos, _)| (*k, brain::dist(*pos, p.pos))).filter(|(_, d)| *d <= 30.0).collect();
            others.sort_by(|a, b| a.1.total_cmp(&b.1));
            for (k, _) in others.into_iter().take(8) {
                let Some(&o) = self.ents.get(&k) else { continue };
                if self.flag(ids::IS_PED_IN_COMBAT, Self::of(e).ent(o)) {
                    p.target = Some(k);
                    break;
                }
            }
        }
    }

    // ---- acting ------------------------------------------------------------------------------

    fn ent(&self, key: u64) -> Option<Ent> {
        if key == PLAYER { Some(self.player) } else { self.ents.get(&key).copied() }
    }

    fn exec(&mut self, a: Action) {
        if !matches!(a, Action::Note(_)) {
            dlog!("  {a:x?}");
        }
        match a {
            Action::Note(s) => log!("{s}"),
            Action::GoTo { who, target, stop, run } => {
                let (Some(w), Some(t)) = (self.ent(who), self.ent(target)) else { return };
                if self.taskable.contains(&who) {
                    let speed = if run { 2.0 } else { 1.0 };
                    self.call(ids::TASK_GO_TO_ENTITY, Self::of(w).ent(t).int(-1).float(stop).float(speed));
                }
            }
            Action::Order { cop, suspect } => {
                let (Some(c), Some(s)) = (self.ent(cop), self.ent(suspect)) else { return };
                if !self.taskable.contains(&suspect) {
                    return;
                }
                // The hard stop. Seen in game (npc16, c72): after the soft one a ped kept beating the player
                // with the hands-up task waiting, through the cuffs, and killed it; after the hard one the fight
                // is over and the hands are up 0.3 s later (c73).
                self.call(ids::CLEAR_PED_TASKS_IMMEDIATELY, Self::of(s).flag(true).flag(true));
                self.call(ids::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, Self::of(s).flag(true));
                self.call(ids::TASK_HANDS_UP, Self::of(s).int(60_000).ent(c).int(-1).int(0));
                let h = self.held.entry(suspect).or_default();
                h.ent = s;
                h.blocked = true;
            }
            Action::Cuff { suspect, .. } => {
                let Some(s) = self.ent(suspect) else { return };
                self.call(ids::CUFF_PED, Self::of(s));
                let h = self.held.entry(suspect).or_default();
                h.ent = s;
                h.cuffed = true;
            }
            Action::Fight { who, target } => {
                let (Some(w), Some(t)) = (self.ent(who), self.ent(target)) else { return };
                if self.taskable.contains(&who) {
                    self.call(ids::TASK_COMBAT_PED, Self::of(w).ent(t).uint(0).int(16).int(0).int(0));
                }
            }
            Action::Stop { who } => {
                let Some(w) = self.ent(who) else { return };
                if self.taskable.contains(&who) {
                    self.call(ids::CLEAR_PED_TASKS, Self::of(w).flag(true).flag(true));
                }
            }
            Action::Release { suspect } => {
                let held = self.held.remove(&suspect);
                let Some(s) = self.ent(suspect).or(held.map(|h| h.ent)) else { return };
                self.free(s, held.unwrap_or(Held { ent: s, blocked: true, cuffed: true }));
            }
            Action::Detain { .. } => {
                // Still cuffed, still the mod's to free when it has to let go of everyone.
            }
            Action::Dismount { who } => {
                let Some(w) = self.ent(who) else { return };
                if self.seated.contains(&who) {
                    // The car is stopped first (seen in game: a driver told to get out drove on for 140 m), and
                    // nobody is told out of a car that still moves (seen in game: an officer told out of a moving
                    // car 34 m from the fight was at 60 hp two seconds later and at 1 hp ten seconds after that).
                    let v = self.call(ids::GET_VEHICLE_PED_IS_USING, Self::of(w).flag(false)).map(|r| r.ent()).filter(|v| !v.is_none());
                    let speed = v.and_then(|v| self.call(ids::GET_ENTITY_SPEED, Self::of(v))).map_or(0.0, |r| r.float());
                    if let Some(v) = v {
                        self.call(ids::BRING_VEHICLE_TO_HALT, Self::of(v).float(4.0).int(3).flag(false).flag(false));
                    }
                    if speed <= LEAVE_SPEED {
                        self.call(ids::TASK_LEAVE_ANY_VEHICLE, Self::of(w).int(0).int(0));
                    }
                    dlog!("    the car of {who:#x} does {speed:.1} m/s{}", if speed <= LEAVE_SPEED { ": out" } else { ": halt first" });
                }
            }
            Action::Dispatch { suspect } => {
                let Some(at) = self.peds.iter().find(|p| p.key == suspect).map(|p| p.pos) else { return };
                // The game's own law response to a place, with its defaults (seen in game: units come
                // within a minute, the player gets no wanted level). It hangs on a player's law state.
                let id = self.call(ids::CREATE_LAW_DISPATCH_RESPONSE_FOR_COORDS, Self::of(self.player).vec(at).int(0).int(0).uint(0).int(0).flag(false)).map(|r| r.int());
                log!("units called to ({:.0}, {:.0}, {:.0}): response {id:?}", at[0], at[1], at[2]);
            }
            Action::Provoke { who, target } => {
                let (Some(w), Some(t)) = (self.ent(who), self.ent(target)) else { return };
                if self.taskable.contains(&who) {
                    self.call(ids::TASK_COMBAT_PED, Self::of(w).ent(t).uint(0).int(16).int(0).int(0));
                }
            }
            Action::Fire { who, target } => {
                let now = self.now;
                if self.next_shot.get(&who).is_some_and(|&t| now < t) {
                    return;
                }
                let (Some(w), Some(_)) = (self.ent(who), self.ent(target)) else { return };
                let pos = |k: u64| self.peds.iter().find(|p| p.key == k).map(|p| p.pos);
                let (Some(from), Some(to)) = (pos(who), pos(target)) else { return };
                let d = brain::dist(from, to);
                if !(2.0..=40.0).contains(&d) {
                    return;
                }
                let pause = 500 + (self.random() % 700) as u64;
                self.next_shot.insert(who, now + pause);
                // Nine in ten at 5 m, one in three from 30 m; a miss passes about a metre beside.
                let chance = (95.0 - 2.0 * d).clamp(30.0, 90.0) as u32;
                let hit = self.random() % 100 < chance;
                let dir = [(to[0] - from[0]) / d, (to[1] - from[1]) / d];
                let muzzle = [from[0] + dir[0] * 0.7, from[1] + dir[1] * 0.7, from[2] + 0.45];
                let mut at = [to[0], to[1], to[2] + 0.25];
                if !hit {
                    let side = if self.random() % 2 == 0 { 1.0 } else { -1.0 } * (0.8 + (self.random() % 70) as f32 / 100.0);
                    at = [at[0] - dir[1] * side, at[1] + dir[0] * side, at[2] + 0.3];
                }
                self.call(
                    ids::SHOOT_SINGLE_BULLET_BETWEEN_COORDS,
                    Args::new().vec(muzzle).vec(at).int(SHOT_DAMAGE).flag(true).uint(SERVICE_PISTOL).ent(w).flag(true).float(-1.0).flag(true),
                );
                self.shots += 1;
                if self.fire_logged.get(&who).is_none_or(|&t| now - t >= 5000) {
                    self.fire_logged.insert(who, now);
                    log!("officer {who:#x} fires at {target:#x} from {d:.0} m ({} shots by officers so far)", self.shots);
                }
            }
            Action::Calm { who } => {
                let Some(w) = self.ent(who) else { return };
                if self.taskable.contains(&who) {
                    // What made it cower is shut out for a while, or it goes straight back to cowering
                    // (seen in game: tasks cleared and a walk given, it did not move).
                    self.call(ids::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, Self::of(w).flag(true));
                    self.call(ids::CLEAR_PED_TASKS, Self::of(w).flag(true).flag(true));
                    self.call(ids::TASK_WANDER_STANDARD, Self::of(w).float(10.0).int(10));
                    self.calmed.insert(who, (w, self.now + 20_000));
                }
            }
            Action::Flee { who, from } => {
                let (Some(w), Some(f)) = (self.ent(who), self.ent(from)) else { return };
                if self.taskable.contains(&who) {
                    self.call(ids::CLEAR_PED_TASKS, Self::of(w).flag(true).flag(true));
                    self.call(ids::TASK_FLEE_PED, Self::of(w).ent(f).int(20_000).int(0));
                }
            }
        }
    }

    /// Gives a ped the mod held back to the game.
    fn free(&mut self, s: Ent, h: Held) {
        if !self.flag(ids::DOES_ENTITY_EXIST, Self::of(s)) {
            return;
        }
        if h.cuffed {
            self.call(ids::UNCUFF_PED, Self::of(s));
        }
        if h.blocked {
            self.call(ids::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, Self::of(s).flag(false));
        }
        self.call(ids::CLEAR_PED_TASKS, Self::of(s).flag(true).flag(true));
        // On its way (seen in game: a ped let go without a task stands where it was).
        let standing = !self.flag(ids::IS_PED_RAGDOLL, Self::of(s))
            && !self.flag(ids::IS_ENTITY_IN_AIR, Self::of(s))
            && !self.flag(ids::IS_PED_FALLING, Self::of(s))
            && !self.flag(ids::IS_PED_IN_ANY_VEHICLE, Self::of(s).flag(false).flag(false).flag(false))
            && !self.flag(ids::IS_ENTITY_DEAD, Self::of(s));
        if standing {
            self.call(ids::TASK_WANDER_STANDARD, Self::of(s).float(10.0).int(10));
        }
    }

    /// Lets go of every officer and every held ped.
    fn let_go(&mut self, now: u64) {
        let actions = self.brain.stand_down();
        let n = actions.len();
        for a in actions {
            self.exec(a);
        }
        for (_, (e, _)) in std::mem::take(&mut self.calmed) {
            if self.flag(ids::DOES_ENTITY_EXIST, Self::of(e)) {
                self.call(ids::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, Self::of(e).flag(false));
            }
        }
        let held: Vec<Held> = self.held.drain().map(|(_, h)| h).collect();
        for h in &held {
            self.free(h.ent, *h);
        }
        if n + held.len() > 0 {
            log!("let go of everyone ({} tasks dropped, {} peds freed)", n, held.len());
        }
        let _ = now;
    }

    // ---- development --------------------------------------------------------------------------

    /// `StreetLaw.do` beside the DLL, read once and removed: `brawl` sends the nearest street tough
    /// at the street ped nearest to it (a fight to police, with nobody a script made in it);
    /// `brawl <attacker key> <victim key>` names them (keys as the roster prints them).
    fn dev_command(&mut self, ppos: [f32; 3]) {
        let path = self.dir.join("StreetLaw.do");
        let Ok(text) = std::fs::read_to_string(&path) else { return };
        let _ = std::fs::remove_file(&path);
        let words: Vec<&str> = text.split_whitespace().collect();
        // brawl: the plain fight task; brawlb: with other events blocked; brawla: and told to always fight.
        let mode = match words.first() {
            Some(&"brawl") => 0,
            Some(&"brawlb") => 1,
            Some(&"brawla") => 2,
            _ => {
                log!("StreetLaw.do: \"{}\" is not a command (brawl, brawlb, brawla)", text.trim());
                return;
            }
        };
        let key = |w: &str| u64::from_str_radix(w.trim_start_matches("0x"), 16).ok();
        let street = |rt: &Runtime, p: &Ped| !p.cop && p.taskable && !p.dead && rt.groups.get(&p.key).is_some_and(|g| g.1);
        let attacker = match words.get(1).and_then(|w| key(w)) {
            Some(k) => self.peds.iter().find(|p| p.key == k).cloned(),
            None => {
                let mut c: Vec<&Ped> = self.peds.iter().filter(|p| street(self, p) && !p.combat).collect();
                c.retain(|p| p.tough);
                c.sort_by(|a, b| brain::dist(a.pos, ppos).total_cmp(&brain::dist(b.pos, ppos)));
                c.first().map(|p| (*p).clone())
            }
        };
        let Some(a) = attacker else {
            log!("StreetLaw.do brawl: no street tough on its feet near the player");
            return;
        };
        let victim = match words.get(2).and_then(|w| key(w)) {
            Some(k) => self.peds.iter().find(|p| p.key == k).cloned(),
            None => {
                let mut c: Vec<&Ped> = self.peds.iter().filter(|p| street(self, p) && p.key != a.key).collect();
                c.retain(|p| self.groups.get(&p.key).map(|g| g.0) != self.groups.get(&a.key).map(|g| g.0));
                c.sort_by(|x, y| brain::dist(x.pos, a.pos).total_cmp(&brain::dist(y.pos, a.pos)));
                c.first().map(|p| (*p).clone())
            }
        };
        let (Some(v), Some(&ae)) = (victim, self.ents.get(&a.key)) else {
            log!("StreetLaw.do brawl: nobody for {:#x} to fight", a.key);
            return;
        };
        let Some(&ve) = self.ents.get(&v.key) else { return };
        log!(
            "StreetLaw.do brawl: {:#x} (group {:#010x}, {:.0} m from the player) is sent at {:#x} ({:.0} m from it)",
            a.key,
            self.groups.get(&a.key).map_or(0, |g| g.0),
            brain::dist(a.pos, ppos),
            v.key,
            brain::dist(a.pos, v.pos)
        );
        if mode >= 1 {
            self.call(ids::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, Self::of(ae).flag(true));
            let h = self.held.entry(a.key).or_default();
            h.ent = ae;
            h.blocked = true;
        }
        if mode >= 2 {
            // 5 and 46: "always fight" and "can fight armed peds when not armed" in the earlier games' numbering.
            self.call(ids::SET_PED_COMBAT_ATTRIBUTES, Self::of(ae).int(5).flag(true));
            self.call(ids::SET_PED_COMBAT_ATTRIBUTES, Self::of(ae).int(46).flag(true));
        }
        if mode >= 1 {
            self.call(ids::CLEAR_PED_TASKS, Self::of(ae).flag(true).flag(true));
        }
        self.call(ids::TASK_COMBAT_PED, Self::of(ae).ent(ve).uint(0).int(16).int(0).int(0));
    }

    // ---- the log -----------------------------------------------------------------------------

    fn report(&mut self, now: u64) {
        let every = if self.cfg.dev { 10_000 } else { 300_000 };
        if self.stats.last_report == 0 {
            self.stats.last_report = now;
            return;
        }
        if now - self.stats.last_report < every || self.stats.scans == 0 {
            return;
        }
        let s = &self.stats;
        let closed: Vec<String> = self.brain.closed.iter().map(|(o, n)| format!("{o:?} {n}")).collect();
        log!(
            "street: {} peds in the pool ({} handles), {} looked at, {} officers, {} fighting; {} cases open, closed: {}; a scan costs {} us (worst {} us, {} commands), {} scans",
            s.pool.peds,
            s.pool.handles,
            s.near,
            s.cops,
            s.violent,
            self.brain.cases.len(),
            if closed.is_empty() { "none".to_string() } else { closed.join(", ") },
            s.total_us / s.scans as u64,
            s.max_us,
            s.calls / s.scans as u64,
            s.scans
        );
        if self.cfg.dev {
            for c in &self.brain.cases {
                dlog!("  case {:#x}: {:?} {:?}, officers {:x?}, victim {:x?}", c.suspect, c.severity, c.phase, c.officers, c.victim);
            }
            let mut groups: HashMap<bool, usize> = HashMap::new();
            for p in &self.peds {
                *groups.entry(p.ambient).or_default() += 1;
            }
            dlog!(
                "  ambient {} / not {}; taskable {}; held {}",
                groups.get(&true).copied().unwrap_or(0),
                groups.get(&false).copied().unwrap_or(0),
                self.taskable.len(),
                self.held.len()
            );
        }
        self.stats = Stats { last_report: now, pool: self.stats.pool, ..Stats::default() };
    }
}

pub fn install(rt: Runtime) {
    *RT.lock().unwrap_or_else(|e| e.into_inner()) = Some(rt);
}

/// One tick (from the hook, on a game script thread).
pub fn tick() {
    let mut g = match RT.try_lock() {
        Ok(g) => g,
        Err(_) => return,
    };
    if let Some(rt) = g.as_mut() {
        rt.frame();
    }
}
