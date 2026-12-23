//! What the street does: decisions made from a snapshot of the peds near the player. No game calls
//! here, so every rule below runs in the unit tests at the end of the file.
//!
//! A ped that attacks someone becomes the suspect of a case. A case needs police who know about
//! it: officers who are close enough to see it, or, once a witness has called it in, officers
//! further away. They run in, order the suspect to give up, cuff, and hold; against a weapon they
//! use theirs. Who started it matters: someone hitting back is not a suspect, and neither is a
//! ped the player attacked first.

use std::collections::HashMap;

/// The player's key in [`Ped::target`] and [`Case::victim`].
pub const PLAYER: u64 = 1;

/// One ped, as the scan saw it.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Ped {
    pub key: u64,
    pub pos: [f32; 3],
    /// Police.
    pub cop: bool,
    /// The mod may give it tasks: an ambient ped (not a mission's), on its feet, on foot.
    pub taskable: bool,
    /// The mod may open a case on it (an ambient ped, or a scripted one in development).
    pub ambient: bool,
    pub dead: bool,
    /// Knocked out or lying on the ground.
    pub down: bool,
    /// In combat (the game's own state: it means to hurt someone).
    pub combat: bool,
    /// In a melee exchange (attacking or being attacked).
    pub melee: bool,
    pub shooting: bool,
    /// A firearm in hand.
    pub armed: bool,
    /// In a vehicle (an officer in one can be told to get out).
    pub in_vehicle: bool,
    pub fleeing: bool,
    pub cuffed: bool,
    /// The hands-up task the mod gave is running.
    pub hands_up: bool,
    /// Whom it fights: a ped's key, or [`PLAYER`].
    pub target: Option<u64>,
    /// The player has hurt it.
    pub hurt_by_player: bool,
    /// Badly hurt (an officer in that state is not sent anywhere).
    pub hurt: bool,
    /// Its relationship group.
    pub group: u32,
    /// One of the street's own peds of a kind that fights when it picks a fight (a gang member, a junkie).
    pub tough: bool,
}

/// One scan.
pub struct Scene<'a> {
    /// Real time, ms.
    pub now: u64,
    pub player: [f32; 3],
    /// The player has a wanted level: the police are not on their side.
    pub player_wanted: bool,
    pub peds: &'a [Ped],
}

#[derive(Clone, Debug, PartialEq)]
pub struct Tuning {
    /// Police arrest peds who attack others.
    pub arrests: bool,
    /// ... and peds who attack the player (when the player did not start it and is not wanted).
    pub protect_player: bool,
    /// A witness calls the police when no officer saw it.
    pub witness_calls: bool,
    /// The call brings the game's own police units when no officer is near enough.
    pub dispatch_units: bool,
    /// Some suspects run instead of giving up.
    pub chase: bool,
    /// Officers use their weapons against an armed suspect.
    pub lethal: bool,
    /// Cases are opened this close to the player, m.
    pub scene_m: f32,
    /// An officer sees a fight from this far, m.
    pub sight_m: f32,
    /// A called-in fight draws officers from this far, m.
    pub dispatch_m: f32,
    /// A bystander this close is a witness, m.
    pub witness_m: f32,
    /// From the first blow seen by a witness to officers being sent, ms.
    pub call_delay_ms: u64,
    /// The officer orders the suspect to give up from this close, m.
    pub order_m: f32,
    /// ... and cuffs from this close, m.
    pub cuff_m: f32,
    /// How long the officer holds a cuffed suspect, ms.
    pub custody_ms: u64,
    /// Percent of unarmed suspects who give up when ordered (the others run, with `chase`).
    pub comply_pct: u32,
    /// Percent of suspects with a weapon in hand who give up at gunpoint (after shots: six tenths of it).
    pub armed_comply_pct: u32,
    /// How long a suspect left in cuffs stays there before it is let go, ms.
    pub detain_ms: u64,
    /// Once the suspect is in cuffs, a victim still cowering is told it is over.
    pub victim_care: bool,
    /// Now and then a street tough near the player picks a fight with a passer-by.
    pub incidents: bool,
    /// About this long between two such fights, ms.
    pub incident_gap_ms: u64,
}

impl Default for Tuning {
    fn default() -> Self {
        Tuning {
            arrests: true,
            protect_player: true,
            witness_calls: true,
            dispatch_units: true,
            chase: false,
            lethal: true,
            scene_m: 80.0,
            sight_m: 40.0,
            dispatch_m: 150.0,
            witness_m: 25.0,
            call_delay_ms: 6000,
            order_m: 5.0,
            cuff_m: 2.6,
            custody_ms: 20_000,
            comply_pct: 65,
            armed_comply_pct: 50,
            detain_ms: 90_000,
            victim_care: false,
            incidents: true,
            incident_gap_ms: 300_000,
        }
    }
}

/// What the game is asked to do. Keys are [`Ped::key`]s.
#[derive(Clone, Debug, PartialEq)]
pub enum Action {
    /// `who` goes to `target`, stopping `stop` m short.
    GoTo { who: u64, target: u64, stop: f32, run: bool },
    /// The suspect is told to give up: it drops what it was doing and puts its hands up, facing `cop`.
    Order { cop: u64, suspect: u64 },
    Cuff { cop: u64, suspect: u64 },
    /// `who` attacks `target` with what it carries.
    Fight { who: u64, target: u64 },
    /// `who` drops what it is doing (an officer let go, a brawler told to break it up).
    Stop { who: u64 },
    /// Uncuffed and free to go.
    Release { suspect: u64 },
    /// Stays cuffed; the mod lets go of it.
    Detain { suspect: u64 },
    /// `who` runs from `from`.
    Flee { who: u64, from: u64 },
    /// `who` gets out of the vehicle it is in.
    Dismount { who: u64 },
    /// The game's own police are called to where `suspect` is.
    Dispatch { suspect: u64 },
    /// `who` (a victim still cowering) is told it is over and walks on.
    Calm { who: u64 },
    /// `who`, an officer with its weapon out, fires at `target` (the mod makes the shots: the game's
    /// street officers aim at a ped they are told to fight but were never seen to fire).
    Fire { who: u64, target: u64 },
    /// `who` picks a fight with `target`.
    Provoke { who: u64, target: u64 },
    /// For the log.
    Note(String),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum Severity {
    /// Fists.
    Brawl,
    /// A weapon in hand.
    Armed,
    /// Shots fired.
    Shooting,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Phase {
    /// Nobody from the police knows yet.
    Spotted,
    /// Officers are on their way.
    Responding,
    /// The suspect was told to give up; an officer walks in to cuff.
    Ordered,
    /// Cuffed, an officer beside it.
    Custody,
    /// The suspect runs, an officer after it.
    Chase,
    /// Officers fight the suspect.
    Force,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Outcome {
    /// Held, then let go with a warning.
    Released,
    /// Left cuffed (a serious case, or not the first).
    Detained,
    /// Outran the officers.
    Escaped,
    /// Dead or out cold.
    Neutralised,
    /// The ped is no longer in the world.
    Gone,
    /// Nobody saw it, nobody called.
    Cold,
    /// The officers gave up, or the mod was told to let go.
    StoodDown,
}

#[derive(Clone, Debug)]
pub struct Case {
    pub suspect: u64,
    pub victim: Option<u64>,
    pub severity: Severity,
    pub phase: Phase,
    pub officers: Vec<u64>,
    pub opened: u64,
    pub last_violent: u64,
    pub phase_at: u64,
    /// When the police know without having seen it (a witness's call).
    pub reported_at: Option<u64>,
    /// When the game's own units were called.
    pub dispatched_at: Option<u64>,
    /// The victim is dead, or stayed on the ground.
    pub victim_down: bool,
    pub victim_dead: bool,
    /// An officer on this case was shot or beaten down.
    pub officer_hurt: bool,
    backup_called: bool,
    victim_down_since: Option<u64>,
    cuffs: u8,
    /// Times the officers stopped shooting because the suspect had stopped: each makes giving up likelier.
    standoffs: u8,
    orders: u8,
    last_order: u64,
    /// The lead officer's distance when last checked, and when: an officer who is not getting
    /// closer is sent again.
    progress: (f32, u64),
    /// How many checks in a row the lead officer got no nearer, and the officers taken off for it.
    stalls: u8,
    dropped: Vec<u64>,
    last_fight: u64,
    down_since: Option<u64>,
}

#[derive(Clone, Copy, Debug, Default)]
struct Seen {
    violent_since: u64,
    last_violent: u64,
    last_seen: u64,
    combat_player_since: Option<u64>,
    hurt_by_player_since: Option<u64>,
}

/// What the police remember about a ped.
#[derive(Clone, Copy, Debug, Default)]
struct Record {
    cautions: u8,
    detained: bool,
    /// Got away: an officer who sees it before then goes after it.
    wanted_until: u64,
    last: u64,
}

const CONFIRM_MS: u64 = 500;
const CALM_MS: u64 = 3000;
/// An unarmed suspect can only have hurt an officer this close to it (metres).
const HURT_REACH_M: f32 = 8.0;
const COLD_MS: u64 = 25_000;
const RESPOND_MAX_MS: u64 = 60_000;
const CHASE_MAX_MS: u64 = 45_000;
const FORCE_MAX_MS: u64 = 90_000;
const LOSE_M: f32 = 60.0;
const CATCH_M: f32 = 2.5;
const WANTED_MS: u64 = 120_000;
const RECOGNISE_M: f32 = 20.0;
const FORGET_MS: u64 = 600_000;
/// Units that were called are waited for this long before the case goes cold.
const DISPATCH_WAIT_MS: u64 = 120_000;
/// Between two calls for units.
const DISPATCH_GAP_MS: u64 = 45_000;
/// A victim on the ground this long is hurt, not just knocked over.
const VICTIM_DOWN_MS: u64 = 4000;
/// An officer in a vehicle gets out when the suspect is this close.
const DISMOUNT_M: f32 = 35.0;
/// An armed suspect is ordered to give up from this far.
const GUNPOINT_M: f32 = 10.0;

pub fn dist(a: [f32; 3], b: [f32; 3]) -> f32 {
    ((a[0] - b[0]).powi(2) + (a[1] - b[1]).powi(2) + (a[2] - b[2]).powi(2)).sqrt()
}

/// A ped's temper, 0 to 99, the same every time for the same ped.
pub fn temper(key: u64) -> u32 {
    let mut x = key ^ 0x9E37_79B9_7F4A_7C15;
    x ^= x >> 33;
    x = x.wrapping_mul(0xFF51_AFD7_ED55_8CCD);
    x ^= x >> 33;
    x = x.wrapping_mul(0xC4CE_B9FE_1A85_EC53);
    x ^= x >> 33;
    (x % 100) as u32
}

fn violent(p: &Ped) -> bool {
    !p.dead && !p.cuffed && (p.shooting || (p.combat && (p.melee || p.armed)))
}

/// An officer who can be sent: alive, on its feet, not running away, not badly hurt.
fn fit(p: &Ped) -> bool {
    p.cop && !p.dead && !p.down && !p.fleeing && !p.hurt
}

/// Someone was killed or shot at, or an officer was hurt.
fn deadly(c: &Case) -> bool {
    c.severity == Severity::Shooting || c.victim_dead || c.officer_hurt
}

fn officers_wanted(s: Severity) -> usize {
    match s {
        Severity::Brawl => 1,
        Severity::Armed => 2,
        Severity::Shooting => 3,
    }
}

pub struct Brain {
    pub tuning: Tuning,
    pub cases: Vec<Case>,
    seen: HashMap<u64, Seen>,
    records: HashMap<u64, Record>,
    /// Cases closed, by outcome, since the start (for the log).
    pub closed: Vec<(Outcome, u32)>,
    last_dispatch: Option<u64>,
    /// Suspects left in cuffs, and since when.
    detained: Vec<(u64, u64)>,
    /// When the next street fight may break out (0: not set yet).
    next_incident: u64,
    /// The ped last told to pick a fight, and when: one that did not is not asked again.
    provoked: Option<(u64, u64)>,
    duds: Vec<u64>,
}

impl Brain {
    pub fn new(tuning: Tuning) -> Self {
        Brain { tuning, cases: Vec::new(), seen: HashMap::new(), records: HashMap::new(), closed: Vec::new(), last_dispatch: None, detained: Vec::new(), next_incident: 0, provoked: None, duds: Vec::new() }
    }

    fn count(&mut self, o: Outcome) {
        match self.closed.iter_mut().find(|(k, _)| *k == o) {
            Some((_, n)) => *n += 1,
            None => self.closed.push((o, 1)),
        }
    }

    /// Lets go of everything (a mission starts, the mod is switched off): officers go back to
    /// what they do, suspects held by the mod are freed.
    pub fn stand_down(&mut self) -> Vec<Action> {
        let mut out = Vec::new();
        for c in std::mem::take(&mut self.cases) {
            for &o in &c.officers {
                out.push(Action::Stop { who: o });
            }
            if matches!(c.phase, Phase::Ordered | Phase::Custody) {
                out.push(Action::Release { suspect: c.suspect });
            }
            self.count(Outcome::StoodDown);
        }
        for (k, _) in std::mem::take(&mut self.detained) {
            out.push(Action::Release { suspect: k });
            if let Some(r) = self.records.get_mut(&k) {
                r.detained = false;
            }
        }
        out
    }

    /// The odds, in percent, that the suspect of `c` gives up when ordered.
    fn odds(&self, c: &Case, t: &Tuning) -> u32 {
        let rec = self.records.get(&c.suspect).copied().unwrap_or_default();
        let base = match c.severity {
            Severity::Brawl => t.comply_pct,
            Severity::Armed => t.armed_comply_pct,
            Severity::Shooting => t.armed_comply_pct * 6 / 10,
        };
        if base == 0 {
            return 0;
        }
        (base + 15 * (c.officers.len() as u32).saturating_sub(1) + 25 * c.standoffs as u32).saturating_sub(20 * rec.cautions as u32)
    }

    /// One scan's decisions.
    pub fn step(&mut self, s: &Scene) -> Vec<Action> {
        let now = s.now;
        let t = self.tuning.clone();
        let mut out = Vec::new();
        let by: HashMap<u64, &Ped> = s.peds.iter().map(|p| (p.key, p)).collect();

        // Who is violent, since when, and how each stands with the player.
        for p in s.peds.iter().filter(|p| !p.cop) {
            let e = self.seen.entry(p.key).or_default();
            e.last_seen = now;
            if violent(p) {
                if e.last_violent == 0 || now - e.last_violent > CALM_MS {
                    e.violent_since = now;
                }
                e.last_violent = now;
            }
            if p.combat && p.target == Some(PLAYER) {
                e.combat_player_since.get_or_insert(now);
            } else if e.last_violent != 0 && now - e.last_violent > CALM_MS {
                e.combat_player_since = None;
            }
            if p.hurt_by_player {
                e.hurt_by_player_since.get_or_insert(now);
            }
        }
        self.seen.retain(|_, e| now - e.last_seen < 60_000);
        self.records.retain(|_, r| now - r.last < FORGET_MS);

        // Suspects left in cuffs are let go after a while (there is no ride to a station yet).
        let mut detained = std::mem::take(&mut self.detained);
        detained.retain(|&(k, since)| {
            if !by.contains_key(&k) {
                return false;
            }
            if now - since < t.detain_ms {
                return true;
            }
            out.push(Action::Release { suspect: k });
            out.push(Action::Note(format!("{k:#x} is let go after {} s in cuffs", (now - since) / 1000)));
            if let Some(r) = self.records.get_mut(&k) {
                r.detained = false;
                r.cautions = r.cautions.saturating_add(1);
                r.last = now;
            }
            false
        });
        self.detained = detained;

        // New cases.
        if t.arrests {
            for p in s.peds.iter().filter(|p| !p.cop && p.ambient && !p.dead && !p.cuffed) {
                if self.cases.iter().any(|c| c.suspect == p.key) || dist(p.pos, s.player) > t.scene_m {
                    continue;
                }
                let rec = self.records.get(&p.key).copied().unwrap_or_default();
                if rec.detained {
                    continue;
                }
                let e = self.seen.get(&p.key).copied().unwrap_or_default();
                let recognised =
                    rec.wanted_until > now && s.peds.iter().any(|c| c.cop && !c.dead && dist(c.pos, p.pos) <= RECOGNISE_M);
                if !recognised {
                    if !violent(p) || !(p.shooting || now - e.violent_since >= CONFIRM_MS) {
                        continue;
                    }
                    if p.target == Some(PLAYER) {
                        // The police side with the player only when the player did not start it.
                        let started_by_player = match (e.hurt_by_player_since, e.combat_player_since) {
                            (Some(h), Some(c)) => h <= c,
                            (Some(_), None) => true,
                            _ => false,
                        };
                        if !t.protect_player || s.player_wanted || started_by_player {
                            continue;
                        }
                    } else if let Some(other) = p.target.and_then(|k| self.cases.iter().find(|c| c.suspect == k)) {
                        // Hitting back at someone who attacked first, and is still at it, is defence.
                        let threat = matches!(other.phase, Phase::Spotted | Phase::Responding | Phase::Chase | Phase::Force)
                            || now - other.last_violent < CALM_MS;
                        if other.opened < e.violent_since && threat {
                            continue;
                        }
                    }
                }
                let severity = if p.shooting {
                    Severity::Shooting
                } else if p.armed {
                    Severity::Armed
                } else {
                    Severity::Brawl
                };
                out.push(Action::Note(format!(
                    "case opened on {:#x}: {:?}{}{}",
                    p.key,
                    severity,
                    if p.target == Some(PLAYER) { ", attacking the player" } else { "" },
                    if recognised { ", recognised after getting away" } else { "" }
                )));
                self.cases.push(Case {
                    suspect: p.key,
                    victim: p.target,
                    severity,
                    phase: Phase::Spotted,
                    officers: Vec::new(),
                    opened: now,
                    last_violent: now,
                    phase_at: now,
                    reported_at: None,
                    dispatched_at: None,
                    victim_down: false,
                    victim_dead: false,
                    officer_hurt: false,
                    backup_called: false,
                    victim_down_since: None,
                    cuffs: 0,
                    standoffs: 0,
                    orders: 0,
                    last_order: 0,
                    progress: (f32::MAX, now),
                    stalls: 0,
                    dropped: Vec::new(),
                    last_fight: 0,
                    down_since: None,
                });
            }
        }

        // Each case moves on.
        let mut cases = std::mem::take(&mut self.cases);
        let mut taken: Vec<u64> = cases.iter().flat_map(|c| c.officers.iter().copied()).collect();
        let mut kept = Vec::with_capacity(cases.len());
        for mut c in cases.drain(..) {
            match self.advance(&mut c, s, &by, &t, &mut taken, &mut out) {
                None => kept.push(c),
                Some(o) => {
                    for &k in &c.officers {
                        out.push(Action::Stop { who: k });
                        taken.retain(|&x| x != k);
                    }
                    let r = self.records.entry(c.suspect).or_default();
                    r.last = now;
                    match o {
                        Outcome::Released => r.cautions = r.cautions.saturating_add(1),
                        Outcome::Detained => {
                            r.detained = true;
                            self.detained.push((c.suspect, now));
                        }
                        Outcome::Escaped => r.wanted_until = now + WANTED_MS,
                        _ => {}
                    }
                    out.push(Action::Note(format!("case on {:#x} closed: {:?} after {} s", c.suspect, o, (now - c.opened) / 1000)));
                    self.count(o);
                }
            }
        }
        self.cases = kept;
        self.incident(s, &t, &mut out);
        out
    }

    /// Now and then, with nothing else going on, a street tough near the player goes for a passer-by.
    fn incident(&mut self, s: &Scene, t: &Tuning, out: &mut Vec<Action>) {
        let now = s.now;
        if !t.incidents {
            return;
        }
        if self.next_incident == 0 {
            self.next_incident = now + t.incident_gap_ms / 2;
            return;
        }
        if let Some((k, at)) = self.provoked {
            if self.cases.iter().any(|c| c.suspect == k) || self.records.contains_key(&k) {
                self.provoked = None;
            } else if now - at >= 10_000 {
                // It did not fight (some peds run instead): not asked again, and another gets its turn soon.
                self.provoked = None;
                self.duds.push(k);
                self.duds.retain(|d| s.peds.iter().any(|p| p.key == *d));
                self.next_incident = now + 15_000;
                out.push(Action::Note(format!("{k:#x} did not pick the fight")));
            }
            return;
        }
        if now < self.next_incident || !self.cases.is_empty() || !self.detained.is_empty() || s.player_wanted {
            return;
        }
        let calm = |p: &Ped| !p.cop && p.ambient && p.taskable && !p.combat && !p.melee && !p.fleeing && !p.cuffed && !p.hands_up;
        let mut best: Option<(u64, u64, f32)> = None;
        for a in s.peds.iter().filter(|p| p.tough && calm(p) && !self.records.contains_key(&p.key) && !self.duds.contains(&p.key)) {
            let dp = dist(a.pos, s.player);
            if !(10.0..=45.0).contains(&dp) {
                continue;
            }
            for v in s.peds.iter().filter(|v| v.key != a.key && calm(v) && v.group != a.group && dist(v.pos, s.player) > 6.0) {
                let d = dist(a.pos, v.pos);
                if d <= 6.0 && best.is_none_or(|b| d < b.2) {
                    best = Some((a.key, v.key, d));
                }
            }
        }
        match best {
            Some((a, v, d)) => {
                // 70 % to 130 % of the gap.
                self.next_incident = now + t.incident_gap_ms * (70 + (temper(a ^ now) as u64 * 60) / 100) / 100;
                self.provoked = Some((a, now));
                out.push(Action::Provoke { who: a, target: v });
                out.push(Action::Note(format!("a fight breaks out: {a:#x} goes for {v:#x}, {d:.0} m from it")));
            }
            None => self.next_incident = now + 10_000,
        }
    }

    /// Moves one case on. `Some` when it is over.
    fn advance(
        &mut self,
        c: &mut Case,
        s: &Scene,
        by: &HashMap<u64, &Ped>,
        t: &Tuning,
        taken: &mut Vec<u64>,
        out: &mut Vec<Action>,
    ) -> Option<Outcome> {
        let now = s.now;
        let Some(&sp) = by.get(&c.suspect) else {
            return Some(Outcome::Gone);
        };
        if sp.dead {
            return Some(Outcome::Neutralised);
        }
        if violent(sp) {
            c.last_violent = now;
            if sp.shooting {
                c.severity = Severity::Shooting;
            } else if sp.armed {
                c.severity = c.severity.max(Severity::Armed);
            }
            if sp.target.is_some() {
                c.victim = sp.target;
            }
        }
        if let Some(v) = c.victim.and_then(|k| by.get(&k)) {
            if v.dead {
                c.victim_down = true;
                c.victim_dead = true;
            } else if v.down {
                let since = *c.victim_down_since.get_or_insert(now);
                c.victim_down |= now - since >= VICTIM_DOWN_MS;
            } else {
                c.victim_down_since = None;
            }
        }
        c.down_since = if sp.down { c.down_since.or(Some(now)) } else { None };

        // A witness calls it in.
        if t.witness_calls && c.reported_at.is_none() && c.phase == Phase::Spotted {
            let witness = s.peds.iter().any(|p| {
                !p.cop && !p.dead && !p.down && p.key != c.suspect && !p.combat && dist(p.pos, sp.pos) <= t.witness_m
            });
            if witness {
                c.reported_at = Some(now + t.call_delay_ms + (temper(c.suspect ^ now) as u64 * 30));
                out.push(Action::Note(format!("a witness is calling the police about {:#x}", c.suspect)));
            }
        }

        // Officers who are still there.
        let before = c.officers.len();
        let hurt: Vec<u64> = c.officers.iter().copied().filter(|k| by.get(k).is_some_and(|p| p.cop && !fit(p))).collect();
        c.officers.retain(|k| by.get(k).is_some_and(|p| fit(p)));
        if c.officers.len() != before {
            taken.retain(|k| by.contains_key(k) && !hurt.contains(k));
        }
        for k in hurt {
            // An officer shot or beaten down on a case: the others stop asking nicely, and more are called.
            // Only when the suspect can have done it: within reach of its fists, or with its gun out. (Seen in
            // game: an officer hurt getting out of its car 32 m from a fist fight had made that fight a deadly case.)
            let by_suspect = sp.shooting
                || sp.armed
                || c.severity == Severity::Shooting
                || by.get(&k).is_some_and(|p| dist(p.pos, sp.pos) <= HURT_REACH_M);
            if !by_suspect {
                out.push(Action::Note(format!("officer {k:#x} is hurt and out of the case on {:#x}", c.suspect)));
                continue;
            }
            if matches!(c.phase, Phase::Responding | Phase::Ordered | Phase::Force | Phase::Chase) && !c.officer_hurt {
                c.officer_hurt = true;
                c.severity = c.severity.max(Severity::Armed);
                out.push(Action::Note(format!("officer {k:#x} is hurt dealing with {:#x}", c.suspect)));
            }
        }
        if c.officer_hurt && !c.backup_called && t.dispatch_units {
            c.backup_called = true;
            c.dispatched_at = Some(now);
            self.last_dispatch = Some(now);
            out.push(Action::Dispatch { suspect: c.suspect });
            out.push(Action::Note(format!("an officer is hurt: backup is called for {:#x}", c.suspect)));
        }
        // More when the case needs them and they know about it.
        if matches!(c.phase, Phase::Spotted | Phase::Responding | Phase::Force | Phase::Chase) && c.officers.len() < officers_wanted(c.severity) {
            let known = c.reported_at.is_some_and(|r| now >= r);
            let reach = if known { t.dispatch_m } else { t.sight_m };
            let mut free: Vec<(&Ped, f32)> = s
                .peds
                .iter()
                // The street's own officers only (seen in game: one a script owned, driving by, was put on a case
                // and could not be told anything), and not one already taken off this case.
                .filter(|p| fit(p) && p.ambient && !taken.contains(&p.key) && !c.dropped.contains(&p.key))
                .filter(|p| !p.combat || p.target == Some(c.suspect))
                .map(|p| (p, dist(p.pos, sp.pos)))
                // On foot: within reach. In a vehicle: close enough to stop and get out.
                .filter(|(p, d)| if p.taskable { *d <= reach } else { p.in_vehicle && *d <= DISMOUNT_M.min(reach) })
                .collect();
            free.sort_by(|a, b| a.1.total_cmp(&b.1));
            for (p, d) in free.into_iter().take(officers_wanted(c.severity) - c.officers.len()) {
                c.officers.push(p.key);
                taken.push(p.key);
                out.push(Action::Note(format!(
                    "officer {:#x} responds to {:#x} from {:.0} m{}",
                    p.key,
                    c.suspect,
                    d,
                    if p.in_vehicle { ", getting out of the vehicle" } else { "" }
                )));
                match c.phase {
                    _ if p.in_vehicle => out.push(Action::Dismount { who: p.key }),
                    Phase::Force => out.push(Action::Fight { who: p.key, target: c.suspect }),
                    _ => out.push(Action::GoTo { who: p.key, target: c.suspect, stop: 2.0, run: true }),
                }
                if c.phase == Phase::Spotted {
                    c.phase = Phase::Responding;
                    c.phase_at = now;
                    c.progress = (d, now);
                }
            }
        }

        // Nobody near enough and it was called in: the game's own units are sent for.
        if t.dispatch_units
            && c.officers.is_empty()
            && c.dispatched_at.is_none()
            && c.reported_at.is_some_and(|r| now >= r)
            && now - c.last_violent <= COLD_MS
            && self.last_dispatch.is_none_or(|l| now - l >= DISPATCH_GAP_MS)
        {
            c.dispatched_at = Some(now);
            self.last_dispatch = Some(now);
            out.push(Action::Dispatch { suspect: c.suspect });
            out.push(Action::Note(format!("no officer near {:#x}: units are called", c.suspect)));
        }

        // The lead: the officer nearest to the suspect.
        let lead = c.officers.iter().filter_map(|k| by.get(k).map(|p| (*k, dist(p.pos, sp.pos)))).min_by(|a, b| a.1.total_cmp(&b.1));

        match c.phase {
            Phase::Spotted => {
                let coming = c.reported_at.is_some_and(|r| now < r) || c.dispatched_at.is_some_and(|d| now - d < DISPATCH_WAIT_MS);
                if !coming && now - c.last_violent > COLD_MS {
                    return Some(Outcome::Cold);
                }
            }
            Phase::Responding => {
                let Some((lead, d)) = lead else {
                    c.phase = Phase::Spotted;
                    c.phase_at = now;
                    return None;
                };
                if now - c.phase_at > RESPOND_MAX_MS {
                    return Some(Outcome::StoodDown);
                }
                // Someone attacking with a weapon right now is met with weapons; so is one who has
                // killed or shot at someone, still holds the weapon and is not the kind to give up.
                let armed_case = c.severity >= Severity::Armed;
                let gives_up = temper(c.suspect) < self.odds(c, t);
                if armed_case && t.lethal && (now - c.last_violent < CALM_MS || (deadly(c) && sp.armed && !gives_up)) {
                    self.force(c, None, out);
                    return None;
                }
                // The order comes from an officer on its feet (seen in game: one driving past gave it,
                // and the suspect stood with its hands up while the car went on for 140 m).
                let on_foot = by.get(&lead).is_some_and(|p| p.taskable);
                if on_foot && d <= if armed_case { GUNPOINT_M } else { t.order_m } {
                    if c.down_since.is_some_and(|since| now - since > 4000) {
                        return Some(Outcome::Neutralised);
                    }
                    if armed_case {
                        // At gunpoint: it gives up, or it turns on the officer.
                        if gives_up || !t.lethal {
                            self.order(c, lead, s, t, out);
                        } else {
                            out.push(Action::Fight { who: c.suspect, target: lead });
                            self.force(c, Some(lead), out);
                        }
                    } else if !t.chase || gives_up {
                        self.order(c, lead, s, t, out);
                    } else {
                        c.phase = Phase::Chase;
                        c.phase_at = now;
                        c.progress = (d, now);
                        out.push(Action::Flee { who: c.suspect, from: lead });
                        for &k in &c.officers {
                            out.push(Action::GoTo { who: k, target: c.suspect, stop: 1.5, run: true });
                        }
                        out.push(Action::Note(format!("{:#x} runs from officer {lead:#x}", c.suspect)));
                    }
                    return None;
                }
                // An officer on foot who gets no nearer for 10 s is not coming (seen in game: one sent from 82 m
                // walked the other way for a minute, told again every 2.5 s): it is off the case, and another
                // officer, or the units, are sent for.
                if on_foot && now - c.progress.1 >= 2500 {
                    c.stalls = if d > c.progress.0 - 1.0 { c.stalls + 1 } else { 0 };
                    if c.stalls >= 4 {
                        c.stalls = 0;
                        c.officers.retain(|k| *k != lead);
                        c.dropped.push(lead);
                        c.phase_at = now;
                        out.push(Action::Stop { who: lead });
                        out.push(Action::Note(format!("officer {lead:#x} is not getting to {:#x}: off the case", c.suspect)));
                        return None;
                    }
                }
                self.keep_moving(c, by, d, now, 2500, true, out);
            }
            Phase::Ordered => {
                let Some((lead, d)) = lead else {
                    // The officer is gone: the suspect is free again.
                    out.push(Action::Release { suspect: c.suspect });
                    c.phase = Phase::Spotted;
                    c.phase_at = now;
                    return None;
                };
                let since = now - c.phase_at;
                // Nobody is cuffed while still hitting (seen in game: one cuffed 1.6 s after the order was still
                // beating the player, and went on in cuffs until the player was dead).
                let fighting = sp.shooting || (sp.combat && sp.melee);
                if sp.cuffed || (!fighting && ((d <= t.cuff_m && since >= 1500) || (since > 15_000 && d <= t.order_m + 1.0))) {
                    if !sp.cuffed {
                        out.push(Action::Cuff { cop: lead, suspect: c.suspect });
                    }
                    for &k in &c.officers {
                        out.push(Action::Stop { who: k });
                    }
                    c.phase = Phase::Custody;
                    c.phase_at = now;
                    out.push(Action::Note(format!("{:#x} cuffed by officer {lead:#x}", c.suspect)));
                    if let Some(v) = c.victim.and_then(|k| by.get(&k)).filter(|v| t.victim_care && !v.cop && v.taskable && v.fleeing && !v.combat) {
                        out.push(Action::Calm { who: v.key });
                        out.push(Action::Note(format!("the victim {:#x} is told it is over", v.key)));
                    }
                    return None;
                }
                if since > 30_000 {
                    c.phase = Phase::Responding;
                    c.phase_at = now;
                    c.progress = (d, now);
                    return None;
                }
                if !sp.hands_up && !sp.down && now - c.last_order >= 2000 && c.orders < 5 {
                    // Something broke the surrender (a blow from a third ped, say): order again.
                    self.order(c, lead, s, t, out);
                    return None;
                }
                if by.get(&lead).is_some_and(|p| p.in_vehicle) {
                    self.keep_moving(c, by, d, now, 2500, true, out);
                } else {
                    self.keep_moving_to(c, lead, d, now, 3000, false, t.cuff_m, out);
                }
            }
            Phase::Custody => {
                let since = now - c.phase_at;
                // A suspect that fights on in cuffs is stopped again, at most once a second.
                if sp.combat && sp.melee && now - c.last_order >= 1000 {
                    if let Some((lead, _)) = lead {
                        c.last_order = now;
                        out.push(Action::Order { cop: lead, suspect: c.suspect });
                        out.push(Action::Note(format!("{:#x} fights on in cuffs: stopped again", c.suspect)));
                    }
                }
                if !sp.cuffed && c.cuffs < 2 && since > 1500 * (c.cuffs as u64 + 1) {
                    if let Some((lead, _)) = lead {
                        c.cuffs += 1;
                        out.push(Action::Cuff { cop: lead, suspect: c.suspect });
                    }
                }
                if since >= t.custody_ms {
                    let rec = self.records.get(&c.suspect).copied().unwrap_or_default();
                    let serious = c.severity > Severity::Brawl || c.victim_down || rec.cautions >= 1;
                    return Some(if serious {
                        out.push(Action::Detain { suspect: c.suspect });
                        Outcome::Detained
                    } else {
                        out.push(Action::Release { suspect: c.suspect });
                        Outcome::Released
                    });
                }
            }
            Phase::Chase => {
                let Some((lead, d)) = lead else {
                    return Some(Outcome::Escaped);
                };
                if d <= CATCH_M || (sp.down && d <= t.order_m) {
                    self.order(c, lead, s, t, out);
                    out.push(Action::Note(format!("{:#x} caught by officer {lead:#x}", c.suspect)));
                    return None;
                }
                if d > LOSE_M || now - c.phase_at > CHASE_MAX_MS {
                    return Some(Outcome::Escaped);
                }
                if !sp.fleeing && !sp.down && now - c.last_order >= 4000 {
                    c.last_order = now;
                    out.push(Action::Flee { who: c.suspect, from: lead });
                }
                self.keep_moving(c, by, d, now, 2000, true, out);
            }
            Phase::Force => {
                let Some((lead, d)) = lead else {
                    c.phase = Phase::Spotted;
                    c.phase_at = now;
                    return None;
                };
                if c.down_since.is_some_and(|since| now - since > 4000) {
                    return Some(Outcome::Neutralised);
                }
                if now - c.phase_at > FORCE_MAX_MS {
                    return Some(Outcome::StoodDown);
                }
                // It stopped fighting. Officers hold their fire, unless it killed or shot at someone,
                // still has the weapon in hand and is not the kind to give up.
                let stubborn = deadly(c) && sp.armed && temper(c.suspect) >= self.odds(c, t);
                if !violent(sp) && !stubborn && now - c.last_violent > 6000 && now - c.phase_at > 6000 {
                    // It stopped fighting: the officers hold their fire and it is ordered again.
                    for &k in &c.officers {
                        out.push(Action::Stop { who: k });
                    }
                    c.standoffs = c.standoffs.saturating_add(1);
                    c.phase = Phase::Responding;
                    c.phase_at = now;
                    c.progress = (d, now);
                    out.push(Action::GoTo { who: lead, target: c.suspect, stop: 2.0, run: true });
                    out.push(Action::Note(format!("{:#x} stopped fighting: officers hold their fire", c.suspect)));
                    return None;
                }
                // Shots are for a suspect that attacks right now, or one that has killed or shot at
                // someone, keeps the weapon in hand and will not give up.
                if t.lethal && !sp.down && (now - c.last_violent < CALM_MS || stubborn) {
                    for &k in &c.officers {
                        if by.get(&k).is_some_and(|p| p.armed && p.taskable) {
                            out.push(Action::Fire { who: k, target: c.suspect });
                        }
                    }
                }
                if now - c.last_fight >= 4000 {
                    c.last_fight = now;
                    for &k in &c.officers {
                        if by.get(&k).is_some_and(|p| !p.combat && p.taskable) {
                            out.push(Action::Fight { who: k, target: c.suspect });
                        }
                    }
                }
            }
        }
        None
    }

    /// Officers fight the suspect with what they carry.
    fn force(&mut self, c: &mut Case, turned_on: Option<u64>, out: &mut Vec<Action>) {
        c.phase = Phase::Force;
        c.phase_at = c.last_violent.max(c.phase_at);
        c.last_fight = c.phase_at;
        for &k in &c.officers {
            out.push(Action::Fight { who: k, target: c.suspect });
        }
        out.push(Action::Note(match turned_on {
            Some(o) => format!("{:#x} turns on officer {o:#x}: officers use force", c.suspect),
            None => format!("officers use force on {:#x} ({:?})", c.suspect, c.severity),
        }));
    }

    /// The lead orders the suspect to give up, the others fighting it are told to break it up.
    fn order(&mut self, c: &mut Case, lead: u64, s: &Scene, t: &Tuning, out: &mut Vec<Action>) {
        let now = s.now;
        if c.phase != Phase::Ordered {
            c.phase = Phase::Ordered;
            c.phase_at = now;
            out.push(Action::Note(format!("officer {lead:#x} orders {:#x} to give up", c.suspect)));
        }
        c.orders += 1;
        c.last_order = now;
        c.progress = (f32::MAX, now);
        out.push(Action::Order { cop: lead, suspect: c.suspect });
        for p in s.peds.iter().filter(|p| !p.cop && p.combat && p.target == Some(c.suspect) && p.taskable) {
            out.push(Action::Stop { who: p.key });
        }
        out.push(Action::GoTo { who: lead, target: c.suspect, stop: (t.cuff_m - 1.4).max(0.8), run: false });
    }

    #[allow(clippy::too_many_arguments)]
    fn keep_moving(&mut self, c: &mut Case, by: &HashMap<u64, &Ped>, d: f32, now: u64, every: u64, run: bool, out: &mut Vec<Action>) {
        if now - c.progress.1 >= every {
            let stalled = d > c.progress.0 - 1.0;
            for &k in &c.officers {
                // An officer still in its car is told to get out again, getting closer or not.
                if by.get(&k).is_some_and(|p| p.in_vehicle) {
                    out.push(Action::Dismount { who: k });
                } else if stalled {
                    out.push(Action::GoTo { who: k, target: c.suspect, stop: 2.0, run });
                }
            }
            c.progress = (d, now);
        }
    }

    #[allow(clippy::too_many_arguments)]
    fn keep_moving_to(&mut self, c: &mut Case, lead: u64, d: f32, now: u64, every: u64, run: bool, within: f32, out: &mut Vec<Action>) {
        if d > within && now - c.progress.1 >= every {
            if d > c.progress.0 - 0.5 {
                out.push(Action::GoTo { who: lead, target: c.suspect, stop: (within - 1.4).max(0.8), run });
            }
            c.progress = (d, now);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn civ(key: u64, x: f32) -> Ped {
        Ped { key, pos: [x, 0.0, 0.0], taskable: true, ambient: true, ..Ped::default() }
    }
    fn cop(key: u64, x: f32) -> Ped {
        Ped { key, pos: [x, 0.0, 0.0], cop: true, taskable: true, ambient: true, ..Ped::default() }
    }
    fn attacker(key: u64, x: f32, target: u64) -> Ped {
        Ped { combat: true, melee: true, target: Some(target), ..civ(key, x) }
    }
    fn scene(now: u64, peds: &[Ped]) -> Scene<'_> {
        Scene { now, player: [0.0, 0.0, 0.0], player_wanted: false, peds }
    }
    fn run(b: &mut Brain, now: u64, peds: &[Ped]) -> Vec<Action> {
        b.step(&scene(now, peds))
    }
    fn has(a: &[Action], f: impl Fn(&Action) -> bool) -> bool {
        a.iter().any(f)
    }

    /// The user's example: a ped beats another, an officer 20 m away runs in, orders, cuffs,
    /// holds, and lets a first offender go with a warning.
    #[test]
    fn a_brawl_ends_in_cuffs() {
        let mut b = Brain::new(Tuning::default());
        let (a, v, c) = (10, 11, 20);
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, ..civ(v, 1.0) }, cop(c, 20.0)];
        assert!(run(&mut b, 1000, &peds).is_empty(), "one sighting is not yet a case");
        let acts = run(&mut b, 1600, &peds);
        assert!(has(&acts, |x| *x == Action::GoTo { who: c, target: a, stop: 2.0, run: true }), "{acts:?}");
        assert_eq!(b.cases[0].phase, Phase::Responding);
        assert_eq!(b.cases.len(), 1, "the one hit is not a suspect");

        peds[2].pos = [4.0, 0.0, 0.0];
        let acts = run(&mut b, 4000, &peds);
        assert!(has(&acts, |x| *x == Action::Order { cop: c, suspect: a }), "{acts:?}");
        assert!(has(&acts, |x| matches!(x, Action::GoTo { who, run: false, .. } if *who == c)));
        assert_eq!(b.cases[0].phase, Phase::Ordered);

        // Hands up; the officer is not close enough yet.
        peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
        peds[2].pos = [3.0, 0.0, 0.0];
        assert!(!has(&run(&mut b, 5000, &peds), |x| matches!(x, Action::Cuff { .. })));
        peds[2].pos = [2.0, 0.0, 0.0];
        let acts = run(&mut b, 6000, &peds);
        assert!(has(&acts, |x| *x == Action::Cuff { cop: c, suspect: a }), "{acts:?}");
        assert_eq!(b.cases[0].phase, Phase::Custody);

        peds[0].cuffed = true;
        assert!(run(&mut b, 16_000, &peds).iter().all(|x| !matches!(x, Action::Release { .. })));
        let acts = run(&mut b, 26_100, &peds);
        assert!(has(&acts, |x| *x == Action::Release { suspect: a }), "{acts:?}");
        assert!(has(&acts, |x| *x == Action::Stop { who: c }), "the officer is let go");
        assert!(b.cases.is_empty());
        assert_eq!(b.closed, vec![(Outcome::Released, 1)]);
    }

    #[test]
    fn a_second_offence_or_a_victim_out_cold_stays_cuffed() {
        for second in [false, true] {
            let mut b = Brain::new(Tuning::default());
            let (a, v, c) = (10, 11, 20);
            let rounds = if second { 2 } else { 1 };
            let mut t0 = 0;
            for round in 0..rounds {
                let last = round == rounds - 1;
                let victim = Ped { melee: true, down: !second, ..civ(v, 1.0) };
                let mut peds = vec![attacker(a, 0.0, v), victim, cop(c, 2.0)];
                run(&mut b, t0 + 1000, &peds);
                run(&mut b, t0 + 1600, &peds);
                run(&mut b, t0 + 1700, &peds);
                peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
                let acts = run(&mut b, t0 + 4000, &peds);
                assert!(has(&acts, |x| matches!(x, Action::Cuff { .. })), "{acts:?}");
                peds[0].cuffed = true;
                let acts = run(&mut b, t0 + 25_000, &peds);
                if last {
                    assert!(has(&acts, |x| *x == Action::Detain { suspect: a }), "second {second}: {acts:?}");
                } else {
                    assert!(has(&acts, |x| *x == Action::Release { suspect: a }), "{acts:?}");
                }
                t0 += 40_000;
            }
            // A detained ped is left alone afterwards.
            let peds = vec![attacker(a, 0.0, v), civ(v, 1.0), cop(c, 2.0)];
            run(&mut b, t0 + 1000, &peds);
            assert!(run(&mut b, t0 + 2000, &peds).is_empty());
        }
    }

    #[test]
    fn hitting_back_is_not_a_crime_until_the_attacker_has_given_up() {
        let mut b = Brain::new(Tuning::default());
        let (a, d, c) = (10, 11, 20);
        let mut peds = vec![attacker(a, 0.0, d), civ(d, 1.0), cop(c, 30.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        assert_eq!(b.cases.len(), 1);
        // The victim fights back.
        peds[1] = attacker(d, 1.0, a);
        run(&mut b, 2000, &peds);
        run(&mut b, 3000, &peds);
        assert_eq!(b.cases.len(), 1, "defence opens no case");
        // The officer arrives and orders: the defender is told to stop.
        peds[2].pos = [3.0, 0.0, 0.0];
        let acts = run(&mut b, 4000, &peds);
        assert!(has(&acts, |x| *x == Action::Order { cop: c, suspect: a }));
        assert!(has(&acts, |x| *x == Action::Stop { who: d }), "{acts:?}");
        // The attacker has its hands up; the defender keeps hitting.
        peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
        run(&mut b, 5000, &peds);
        assert_eq!(b.cases.len(), 1);
        run(&mut b, 8000, &peds);
        assert_eq!(b.cases.len(), 2, "beating someone who gave up is a case of its own");
        assert_eq!(b.cases[1].suspect, d);
    }

    #[test]
    fn nobody_comes_unless_an_officer_saw_it_or_a_witness_called() {
        // An officer 100 m away, no witness: nothing, and the case goes cold.
        let mut b = Brain::new(Tuning::default());
        let (a, v, c, w) = (10, 11, 20, 30);
        let fight = vec![attacker(a, 0.0, v), Ped { melee: true, dead: true, ..civ(v, 1.0) }, cop(c, 100.0)];
        run(&mut b, 1000, &fight);
        assert!(!has(&run(&mut b, 1600, &fight), |x| matches!(x, Action::GoTo { .. })));
        assert!(!has(&run(&mut b, 12_000, &fight), |x| matches!(x, Action::GoTo { .. })));
        let calm = vec![civ(a, 0.0), fight[1].clone(), cop(c, 100.0)];
        run(&mut b, 20_000, &calm);
        run(&mut b, 46_000, &calm);
        assert!(b.cases.is_empty());
        assert_eq!(b.closed, vec![(Outcome::Cold, 1)]);

        // The same with a bystander: the call takes a few seconds, then the far officer is sent.
        let mut b = Brain::new(Tuning::default());
        let mut fight = fight;
        fight.push(civ(w, 10.0));
        run(&mut b, 1000, &fight);
        let acts = run(&mut b, 1600, &fight);
        assert!(has(&acts, |x| matches!(x, Action::Note(n) if n.contains("witness"))), "{acts:?}");
        assert!(!has(&acts, |x| matches!(x, Action::GoTo { .. })));
        assert!(!has(&run(&mut b, 5000, &fight), |x| matches!(x, Action::GoTo { .. })), "the call is not instant");
        let acts = run(&mut b, 12_000, &fight);
        assert!(has(&acts, |x| *x == Action::GoTo { who: c, target: a, stop: 2.0, run: true }), "{acts:?}");

        // With the calls switched off, the far officer stays where it is.
        let mut b = Brain::new(Tuning { witness_calls: false, ..Tuning::default() });
        run(&mut b, 1000, &fight);
        run(&mut b, 1600, &fight);
        assert!(!has(&run(&mut b, 12_000, &fight), |x| matches!(x, Action::GoTo { .. })));
    }

    #[test]
    fn with_no_officer_anywhere_the_call_brings_units_and_the_case_waits_for_them() {
        let mut b = Brain::new(Tuning::default());
        let (a, v, w, c) = (10, 11, 30, 20);
        let fight = vec![attacker(a, 0.0, v), Ped { melee: true, ..civ(v, 1.0) }, civ(w, 10.0)];
        run(&mut b, 1000, &fight);
        run(&mut b, 1600, &fight);
        assert!(!has(&run(&mut b, 5000, &fight), |x| matches!(x, Action::Dispatch { .. })), "the call takes time");
        let acts = run(&mut b, 12_000, &fight);
        assert!(has(&acts, |x| *x == Action::Dispatch { suspect: a }), "{acts:?}");
        assert!(!has(&run(&mut b, 13_000, &fight), |x| matches!(x, Action::Dispatch { .. })), "called once");
        // The fight is over, the attacker walks; the case stays open while the units are on their way.
        let calm = vec![civ(a, 0.0), civ(v, 1.0), civ(w, 10.0)];
        run(&mut b, 20_000, &calm);
        run(&mut b, 60_000, &calm);
        assert_eq!(b.cases.len(), 1);
        // A car pulls up 30 m away: its officer is told to get out, then runs in.
        let mut there = calm.clone();
        there.push(Ped { taskable: false, in_vehicle: true, ..cop(c, 30.0) });
        let acts = run(&mut b, 70_000, &there);
        assert!(has(&acts, |x| *x == Action::Dismount { who: c }), "{acts:?}");
        there[3] = cop(c, 30.0);
        let acts = run(&mut b, 73_000, &there);
        assert!(has(&acts, |x| matches!(x, Action::GoTo { who, .. } if *who == c)), "{acts:?}");
        // A second fight within the gap does not call again; units nobody waits for go cold.
        let mut b = Brain::new(Tuning::default());
        let two = vec![attacker(a, 0.0, v), civ(v, 1.0), civ(w, 10.0), attacker(40, 50.0, 41), civ(41, 51.0)];
        run(&mut b, 1000, &two);
        run(&mut b, 1600, &two);
        let acts: Vec<Action> = (0..10).flat_map(|i| run(&mut b, 12_000 + i * 1000, &two)).collect();
        assert_eq!(acts.iter().filter(|x| matches!(x, Action::Dispatch { .. })).count(), 1, "{acts:?}");
        let calm = vec![civ(a, 0.0), civ(v, 1.0), civ(w, 10.0), civ(40, 50.0), civ(41, 51.0)];
        run(&mut b, 30_000, &calm);
        run(&mut b, 200_000, &calm);
        assert!(b.cases.is_empty());
        // With the units switched off, nobody is called.
        let mut b = Brain::new(Tuning { dispatch_units: false, ..Tuning::default() });
        run(&mut b, 1000, &fight);
        run(&mut b, 1600, &fight);
        assert!(!has(&run(&mut b, 12_000, &fight), |x| matches!(x, Action::Dispatch { .. })));
    }

    #[test]
    fn a_victim_knocked_over_for_a_moment_is_not_a_serious_case() {
        let mut b = Brain::new(Tuning::default());
        let (a, v, c) = (10, 11, 20);
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, down: true, ..civ(v, 1.0) }, cop(c, 2.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        peds[1].down = false;
        peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
        run(&mut b, 4000, &peds);
        peds[0].cuffed = true;
        let acts = run(&mut b, 25_000, &peds);
        assert!(has(&acts, |x| *x == Action::Release { suspect: a }), "{acts:?}");
    }

    #[test]
    fn the_police_side_with_the_player_only_when_the_player_did_not_start_it() {
        let c = 20;
        // Attacked out of nowhere: a case.
        let mut b = Brain::new(Tuning::default());
        let peds = vec![attacker(10, 1.0, PLAYER), cop(c, 10.0)];
        run(&mut b, 1000, &peds);
        assert!(has(&run(&mut b, 1600, &peds), |x| matches!(x, Action::GoTo { who, .. } if *who == c)));
        assert_eq!(b.cases[0].victim, Some(PLAYER));

        // The player hit first: the ped fighting back is left alone.
        let mut b = Brain::new(Tuning::default());
        let hurt = vec![Ped { hurt_by_player: true, ..civ(10, 1.0) }, cop(c, 10.0)];
        run(&mut b, 500, &hurt);
        let back = vec![Ped { hurt_by_player: true, ..attacker(10, 1.0, PLAYER) }, cop(c, 10.0)];
        run(&mut b, 1000, &back);
        run(&mut b, 2000, &back);
        assert!(b.cases.is_empty());

        // Attacked first, then the player defends: still a case.
        let mut b = Brain::new(Tuning::default());
        run(&mut b, 1000, &peds);
        run(&mut b, 1300, &back);
        run(&mut b, 1600, &back);
        assert_eq!(b.cases.len(), 1);

        // A wanted player gets no help, and neither does anyone with the protection off.
        let mut b = Brain::new(Tuning::default());
        for now in [1000, 1600, 2200] {
            assert!(b.step(&Scene { now, player: [0.0; 3], player_wanted: true, peds: &peds }).is_empty());
        }
        let mut b = Brain::new(Tuning { protect_player: false, ..Tuning::default() });
        run(&mut b, 1000, &peds);
        assert!(run(&mut b, 1600, &peds).is_empty());
    }

    #[test]
    fn shots_bring_three_officers_and_their_guns() {
        let mut b = Brain::new(Tuning::default());
        let a = 10;
        let shooter = Ped { shooting: true, armed: true, combat: true, target: Some(11), ..civ(a, 0.0) };
        let mut peds = vec![shooter, civ(11, 5.0), cop(20, 10.0), cop(21, 15.0), cop(22, 30.0), cop(23, 35.0)];
        let acts = run(&mut b, 1000, &peds);
        assert_eq!(
            acts.iter().filter(|x| matches!(x, Action::Fight { target, .. } if *target == a)).count(),
            3,
            "shots need no second look: {acts:?}"
        );
        assert!(run(&mut b, 1300, &peds).is_empty(), "told once");
        assert_eq!(b.cases[0].phase, Phase::Force);
        assert_eq!(b.cases[0].officers, vec![20, 21, 22]);
        // An officer falls: the fourth steps in, straight into the fight.
        peds[2].dead = true;
        let acts = run(&mut b, 2000, &peds);
        assert!(has(&acts, |x| *x == Action::Fight { who: 23, target: a }), "{acts:?}");
        // The shooter dies: over, the officers are let go.
        peds[0].dead = true;
        let acts = run(&mut b, 3000, &peds);
        assert_eq!(acts.iter().filter(|x| matches!(x, Action::Stop { .. })).count(), 3);
        assert_eq!(b.closed, vec![(Outcome::Neutralised, 1)]);

        // With lethal force off, an armed suspect is ordered like any other.
        let mut b = Brain::new(Tuning { lethal: false, ..Tuning::default() });
        let knife = Ped { armed: true, ..attacker(a, 0.0, 11) };
        let peds = vec![knife, civ(11, 1.0), cop(20, 3.0), cop(21, 4.0)];
        run(&mut b, 1000, &peds);
        let acts = run(&mut b, 1600, &peds);
        assert!(has(&acts, |x| matches!(x, Action::Order { .. })), "{acts:?}");
        assert!(!has(&acts, |x| matches!(x, Action::Fight { .. })));
    }

    #[test]
    fn a_gunman_who_has_stopped_is_held_at_gunpoint_and_gives_up_or_turns_on_the_officer() {
        let meek = (1..).find(|k| temper(*k) < 30).unwrap();
        let fierce = (1..).find(|k| temper(*k) >= 95).unwrap();
        for (a, gives_up) in [(meek, true), (fierce, false)] {
            let mut b = Brain::new(Tuning::default());
            let c = 9000;
            // A gun pulled on someone, no shot fired, seen by nobody; then the gunman stands there, gun in
            // hand, and an officer comes within 9 m.
            let gunman = Ped { armed: true, combat: true, target: Some(8000), ..civ(a, 0.0) };
            run(&mut b, 1000, &[gunman.clone(), civ(8000, 5.0)]);
            run(&mut b, 1600, &[gunman, civ(8000, 5.0)]);
            let calm = vec![Ped { armed: true, ..civ(a, 0.0) }, civ(8000, 5.0), cop(c, 9.0)];
            let acts = run(&mut b, 6000, &calm);
            if gives_up {
                assert!(has(&acts, |x| *x == Action::Order { cop: c, suspect: a }), "{acts:?}");
                assert!(!has(&acts, |x| matches!(x, Action::Fight { .. })));
            } else {
                assert!(has(&acts, |x| *x == Action::Fight { who: a, target: c }), "{acts:?}");
                assert!(has(&acts, |x| *x == Action::Fight { who: c, target: a }), "{acts:?}");
                assert_eq!(b.cases[0].phase, Phase::Force);
                // It stops again: fire is held, and after enough stand-offs even this one gives up.
                let mut t = 6000;
                let mut ordered = false;
                for _ in 0..4 {
                    t += 7000;
                    let acts = run(&mut b, t, &calm);
                    assert!(has(&acts, |x| *x == Action::Stop { who: c }), "{acts:?}");
                    t += 500;
                    let acts = run(&mut b, t, &calm);
                    if has(&acts, |x| matches!(x, Action::Order { .. })) {
                        ordered = true;
                        break;
                    }
                }
                assert!(ordered);
            }
        }
    }

    /// Seen in game (npc16, c72): the suspect was cuffed 1.6 s after the order while still beating the player,
    /// its hands-up task waiting, and went on in cuffs until the player was dead.
    #[test]
    fn nobody_is_cuffed_while_still_hitting_and_a_fight_in_cuffs_is_stopped() {
        let mut b = Brain::new(Tuning::default());
        let (a, v, c) = (10, 11, 20);
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, ..civ(v, 1.0) }, cop(c, 1.5)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        let mut all = run(&mut b, 1700, &peds);
        assert_eq!(b.cases[0].phase, Phase::Ordered, "{all:?}");
        // The order did not take: the suspect still hits. No cuffs, and it is ordered again.
        all.clear();
        for now in [3300, 3900, 4500, 5100] {
            all.extend(run(&mut b, now, &peds));
        }
        assert!(!has(&all, |x| matches!(x, Action::Cuff { .. })), "{all:?}");
        assert!(has(&all, |x| *x == Action::Order { cop: c, suspect: a }), "{all:?}");
        assert_eq!(b.cases[0].phase, Phase::Ordered);
        // It stops: cuffs.
        peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
        let acts = run(&mut b, 5700, &peds);
        assert!(has(&acts, |x| matches!(x, Action::Cuff { .. })), "{acts:?}");
        assert_eq!(b.cases[0].phase, Phase::Custody);
        // It starts hitting again in cuffs: stopped again.
        peds[0] = Ped { cuffed: true, combat: true, melee: true, ..civ(a, 0.0) };
        let acts = run(&mut b, 7000, &peds);
        assert!(has(&acts, |x| *x == Action::Order { cop: c, suspect: a }), "{acts:?}");
    }

    /// Seen in game (npc13, c67): an officer sent from 82 m walked away for a minute and the case was dropped;
    /// an officer a script owned was put on the case too.
    #[test]
    fn an_officer_who_does_not_come_is_taken_off_and_the_units_are_called() {
        let mut b = Brain::new(Tuning::default());
        let (a, v) = (10, 11);
        // The second officer is a script's: never picked.
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, ..civ(v, 1.0) }, cop(20, 30.0), Ped { ambient: false, ..cop(21, 10.0) }];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        assert_eq!(b.cases[0].officers, vec![20]);
        let mut all = Vec::new();
        let mut now = 1600;
        for i in 0..8 {
            now += 2600;
            peds[2].pos[0] = 30.0 + i as f32;
            all.extend(run(&mut b, now, &peds));
        }
        assert!(b.cases[0].officers.is_empty(), "{:?}", b.cases[0].officers);
        assert!(has(&all, |x| *x == Action::Stop { who: 20 }), "{all:?}");
        assert!(has(&all, |x| matches!(x, Action::Dispatch { .. })), "the units are called: {all:?}");
        assert!(!has(&all, |x| matches!(x, Action::GoTo { who: 21, .. } | Action::Dismount { who: 21 })), "{all:?}");
        // An officer who does get nearer stays on.
        let mut b = Brain::new(Tuning::default());
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, ..civ(v, 1.0) }, cop(20, 38.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        let mut now = 1600;
        for i in 0..8 {
            now += 2600;
            peds[2].pos[0] = 38.0 - 3.0 * (i + 1) as f32;
            run(&mut b, now, &peds);
        }
        assert_eq!(b.cases[0].officers, vec![20]);
    }

    /// Seen in game (npc12, c64): an officer told out of a moving car 34 m from a fist fight was hurt by the
    /// fall, and the fight became a deadly case: officers beat the suspect down and backup was called.
    #[test]
    fn an_officer_hurt_far_from_a_fist_fight_does_not_make_it_a_deadly_case() {
        let mut b = Brain::new(Tuning::default());
        let (a, v) = (10, 11);
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, ..civ(v, 1.0) }, cop(20, 30.0), cop(21, 31.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        run(&mut b, 1700, &peds);
        assert_eq!(b.cases[0].phase, Phase::Responding);
        peds[2].hurt = true;
        let acts = run(&mut b, 2000, &peds);
        assert!(!b.cases[0].officer_hurt, "{acts:?}");
        assert_eq!(b.cases[0].severity, Severity::Brawl);
        assert!(!b.cases[0].officers.contains(&20));
        assert!(!has(&acts, |x| matches!(x, Action::Fight { .. } | Action::Fire { .. })), "{acts:?}");
        // Beaten by the suspect's fists, it is another matter.
        peds[3] = Ped { hurt: true, ..cop(21, 1.5) };
        run(&mut b, 2300, &peds);
        assert!(b.cases[0].officer_hurt);
        assert_eq!(b.cases[0].severity, Severity::Armed);
    }

    /// Seen in game (npc6, c29): a gunman killed a ped and shot an officer; when it stopped shooting, the
    /// wounded officer was sent to order it, and it was cuffed with the pistol in hand.
    #[test]
    fn a_killer_who_keeps_the_gun_is_not_asked_twice_and_a_hurt_officer_is_not_sent() {
        let fierce = (1..).find(|k| temper(*k) >= 95).unwrap();
        let meek = (1..).find(|k| temper(*k) < 20).unwrap();
        for (a, stubborn) in [(fierce, true), (meek, false)] {
            let mut b = Brain::new(Tuning::default());
            let shooter = Ped { shooting: true, armed: true, combat: true, target: Some(11), ..civ(a, 0.0) };
            run(&mut b, 1000, &[shooter, civ(11, 5.0), cop(20, 14.0), cop(21, 15.0)]);
            assert_eq!(b.cases[0].phase, Phase::Force);
            // The victim is dead, the gunman stands there with the gun.
            let mut calm = vec![Ped { armed: true, ..civ(a, 0.0) }, Ped { dead: true, ..civ(11, 5.0) }, cop(20, 14.0), cop(21, 15.0)];
            let acts = run(&mut b, 9000, &calm);
            if !stubborn {
                assert!(has(&acts, |x| *x == Action::Stop { who: 20 }), "fire is held for one who gives up: {acts:?}");
                assert_eq!(b.cases[0].phase, Phase::Responding);
                continue;
            }
            assert!(!has(&acts, |x| matches!(x, Action::Stop { .. })), "{acts:?}");
            assert_eq!(b.cases[0].phase, Phase::Force);
            // Officers with the weapon out fire; one that has not drawn yet does not.
            assert!(!has(&acts, |x| matches!(x, Action::Fire { .. })), "{acts:?}");
            calm[2].armed = true;
            let acts = run(&mut b, 9250, &calm);
            assert!(has(&acts, |x| *x == Action::Fire { who: 20, target: a }), "{acts:?}");
            assert!(!has(&acts, |x| matches!(x, Action::Fire { who: 21, .. })), "{acts:?}");
            // One officer is shot: it is off the case, and backup is called once.
            calm[3].hurt = true;
            calm[3].fleeing = true;
            let acts = run(&mut b, 9500, &calm);
            assert_eq!(b.cases[0].officers, vec![20]);
            assert!(has(&acts, |x| *x == Action::Dispatch { suspect: a }), "{acts:?}");
            let acts = run(&mut b, 14_000, &calm);
            assert!(!has(&acts, |x| matches!(x, Action::Dispatch { .. })), "{acts:?}");
            assert!(!acts.iter().any(|x| matches!(x, Action::Fight { who: 21, .. } | Action::GoTo { who: 21, .. } | Action::Order { cop: 21, .. })), "{acts:?}");
            // Down for good: over.
            calm[0].down = true;
            run(&mut b, 15_000, &calm);
            run(&mut b, 20_000, &calm);
            assert_eq!(b.closed, vec![(Outcome::Neutralised, 1)]);
        }
    }

    #[test]
    fn a_suspect_left_in_cuffs_is_let_go_later() {
        let mut b = Brain::new(Tuning::default());
        let (a, v, c) = (10, 11, 20);
        // The victim stays on the ground through the fight, then cowers.
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, down: true, ..civ(v, 1.0) }, cop(c, 2.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        run(&mut b, 1700, &peds);
        peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
        run(&mut b, 5700, &peds);
        peds[1] = Ped { fleeing: true, ..civ(v, 1.0) };
        let acts = run(&mut b, 6000, &peds);
        assert!(has(&acts, |x| matches!(x, Action::Cuff { .. })) || b.cases[0].phase == Phase::Custody, "{acts:?}");
        assert_eq!(b.cases[0].phase, Phase::Custody);
        peds[0].cuffed = true;
        let mut all = acts;
        all.extend(run(&mut b, 30_000, &peds));
        assert!(b.cases.is_empty());
        assert_eq!(b.closed, vec![(Outcome::Detained, 1)]);
        // 90 s in cuffs, then free, with a caution on record.
        assert!(run(&mut b, 100_000, &peds).is_empty());
        let acts = run(&mut b, 121_000, &peds);
        assert!(has(&acts, |x| *x == Action::Release { suspect: a }), "{acts:?}");
        assert!(run(&mut b, 122_000, &peds).is_empty());
        // Gone from the world before then: nothing to free.
        let mut b2 = Brain::new(Tuning::default());
        b2.detained.push((a, 0));
        assert!(run(&mut b2, 200_000, &[civ(v, 1.0)]).is_empty());
        assert!(b2.detained.is_empty());
    }

    /// Seen in game (npc8, c42): told to get out 33 m away, the officer was still driving when it came
    /// within 5 m, gave the order from the car and was 140 m further before it was on foot.
    #[test]
    fn an_officer_still_in_its_car_does_not_give_the_order() {
        let mut b = Brain::new(Tuning::default());
        let (a, v, c) = (10, 11, 20);
        let driving = |x| Ped { taskable: false, in_vehicle: true, ..cop(c, x) };
        let mut peds = vec![attacker(a, 0.0, v), civ(v, 1.0), driving(30.0)];
        run(&mut b, 1000, &peds);
        let acts = run(&mut b, 1600, &peds);
        assert!(has(&acts, |x| *x == Action::Dismount { who: c }), "{acts:?}");
        peds[2] = driving(4.0);
        let acts = run(&mut b, 4200, &peds);
        assert!(!has(&acts, |x| matches!(x, Action::Order { .. })), "{acts:?}");
        assert!(has(&acts, |x| *x == Action::Dismount { who: c }), "told again: {acts:?}");
        peds[2] = cop(c, 4.0);
        let acts = run(&mut b, 5000, &peds);
        assert!(has(&acts, |x| *x == Action::Order { cop: c, suspect: a }), "{acts:?}");
    }

    #[test]
    fn now_and_then_a_street_tough_picks_a_fight() {
        let t = Tuning { incident_gap_ms: 100_000, ..Tuning::default() };
        let mut b = Brain::new(t);
        let tough = |key, x| Ped { tough: true, group: 7, ..civ(key, x) };
        let passer = |key, x| Ped { group: 1, ..civ(key, x) };
        // Too close to the player, too far from anyone, one of its own: no.
        let quiet = vec![tough(10, 3.0), tough(11, 20.0), tough(12, 21.0), passer(13, 40.0)];
        assert!(run(&mut b, 1000, &quiet).is_empty());
        assert!(run(&mut b, 60_000, &quiet).is_empty());
        // A passer-by 2 m from a tough, 20 m from the player.
        let peds = vec![tough(11, 20.0), passer(13, 22.0), passer(14, 25.0)];
        let acts = run(&mut b, 70_000, &peds);
        assert!(has(&acts, |x| *x == Action::Provoke { who: 11, target: 13 }), "{acts:?}");
        // It did not take (the ped never fought): said once, that ped is not asked again, the other tough is.
        assert!(run(&mut b, 75_000, &peds).is_empty());
        let acts = run(&mut b, 80_500, &peds);
        assert!(has(&acts, |x| matches!(x, Action::Note(n) if n.contains("did not pick"))), "{acts:?}");
        let two = vec![tough(11, 20.0), passer(13, 22.0), tough(15, 30.0), passer(16, 33.0)];
        let acts = run(&mut b, 96_000, &two);
        assert!(has(&acts, |x| *x == Action::Provoke { who: 15, target: 16 }), "{acts:?}");
        // This one fights: a case, and no other fight is started while it is open or for a while after.
        let fight = vec![tough(11, 20.0), passer(13, 22.0), Ped { tough: true, group: 7, ..attacker(15, 30.0, 16) }, passer(16, 31.0)];
        run(&mut b, 97_000, &fight);
        run(&mut b, 97_600, &fight);
        assert_eq!(b.cases.len(), 1);
        assert!(!has(&run(&mut b, 300_000, &fight), |x| matches!(x, Action::Provoke { .. })));
        // Never with a wanted player, or the switch off.
        let mut b = Brain::new(Tuning { incident_gap_ms: 100_000, ..Tuning::default() });
        run(&mut b, 1000, &peds);
        assert!(b.step(&Scene { now: 70_000, player: [0.0; 3], player_wanted: true, peds: &peds }).is_empty());
        let mut b = Brain::new(Tuning { incidents: false, ..Tuning::default() });
        run(&mut b, 1000, &peds);
        assert!(run(&mut b, 900_000, &peds).is_empty());
    }

    #[test]
    fn a_cowering_victim_walks_on_once_the_attacker_is_cuffed() {
        let mut b = Brain::new(Tuning { victim_care: true, ..Tuning::default() });
        let (a, v, c) = (10, 11, 20);
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, ..civ(v, 1.0) }, cop(c, 2.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        run(&mut b, 1700, &peds);
        peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
        peds[1] = Ped { fleeing: true, ..civ(v, 1.0) };
        let mut all = run(&mut b, 4000, &peds);
        all.extend(run(&mut b, 4300, &peds));
        assert!(has(&all, |x| matches!(x, Action::Cuff { .. })), "{all:?}");
        assert!(has(&all, |x| *x == Action::Calm { who: v }), "{all:?}");
        // Switched off, as it is unless the ini turns it on: left alone.
        let mut b = Brain::new(Tuning::default());
        let mut peds = vec![attacker(a, 0.0, v), Ped { melee: true, ..civ(v, 1.0) }, cop(c, 2.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        run(&mut b, 1700, &peds);
        peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
        peds[1] = Ped { fleeing: true, ..civ(v, 1.0) };
        let mut all = run(&mut b, 4000, &peds);
        all.extend(run(&mut b, 4300, &peds));
        assert!(!has(&all, |x| matches!(x, Action::Calm { .. })), "{all:?}");
    }

    #[test]
    fn some_run_and_the_one_who_outruns_the_officer_is_remembered() {
        let t = Tuning { chase: true, comply_pct: 0, ..Tuning::default() };
        let mut b = Brain::new(t);
        let (a, c) = (10, 20);
        let mut peds = vec![attacker(a, 0.0, 11), civ(11, 1.0), cop(c, 4.0)];
        run(&mut b, 1000, &peds);
        let acts = run(&mut b, 1600, &peds);
        assert!(has(&acts, |x| *x == Action::Flee { who: a, from: c }), "{acts:?}");
        assert_eq!(b.cases[0].phase, Phase::Chase);
        // Caught: ordered, then cuffed.
        peds[0] = Ped { fleeing: true, ..civ(a, 30.0) };
        peds[2].pos = [28.0, 0.0, 0.0];
        let acts = run(&mut b, 9000, &peds);
        assert!(has(&acts, |x| *x == Action::Order { cop: c, suspect: a }), "{acts:?}");
        peds[0] = Ped { hands_up: true, ..civ(a, 30.0) };
        assert!(has(&run(&mut b, 11_000, &peds), |x| matches!(x, Action::Cuff { .. })));

        // Another one gets away...
        let mut b = Brain::new(Tuning { chase: true, comply_pct: 0, ..Tuning::default() });
        let mut peds = vec![attacker(a, 0.0, 11), civ(11, 1.0), cop(c, 4.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        run(&mut b, 1700, &peds);
        peds[0] = Ped { fleeing: true, ..civ(a, 70.0) };
        run(&mut b, 9000, &peds);
        assert_eq!(b.closed, vec![(Outcome::Escaped, 1)]);
        // ... and walks past an officer a minute later.
        peds[0] = civ(a, 10.0);
        let acts = run(&mut b, 60_000, &peds);
        assert!(has(&acts, |x| matches!(x, Action::Note(n) if n.contains("recognised"))), "{acts:?}");
        assert_eq!(b.cases.len(), 1);
        // After the memory runs out, it is left alone.
        let mut b2 = Brain::new(Tuning { chase: true, comply_pct: 0, ..Tuning::default() });
        b2.records.insert(a, Record { wanted_until: 50_000, last: 50_000, ..Record::default() });
        assert!(run(&mut b2, 60_000, &peds).is_empty());
    }

    #[test]
    fn officers_and_other_scripts_peds_are_never_suspects() {
        let mut b = Brain::new(Tuning::default());
        let fighting_cop = Ped { combat: true, melee: true, target: Some(11), ..cop(20, 0.0) };
        let mission_ped = Ped { ambient: false, ..attacker(12, 3.0, 11) };
        let far = attacker(13, 500.0, 11);
        let peds = vec![fighting_cop, civ(11, 1.0), mission_ped, far, cop(21, 5.0)];
        for now in [1000, 1600, 2200, 5000] {
            assert!(run(&mut b, now, &peds).is_empty());
        }
        assert!(b.cases.is_empty());
        // An officer who is not taskable (in a car, on the ground) is not sent.
        let mut b = Brain::new(Tuning::default());
        let peds = vec![attacker(10, 0.0, 11), civ(11, 1.0), Ped { taskable: false, ..cop(20, 5.0) }];
        run(&mut b, 1000, &peds);
        assert!(!has(&run(&mut b, 1600, &peds), |x| matches!(x, Action::GoTo { .. })));
    }

    #[test]
    fn standing_down_frees_everyone() {
        let mut b = Brain::new(Tuning::default());
        let (a, c) = (10, 20);
        let mut peds = vec![attacker(a, 0.0, 11), civ(11, 1.0), cop(c, 3.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        run(&mut b, 1700, &peds);
        peds[0] = Ped { hands_up: true, ..civ(a, 0.0) };
        run(&mut b, 2000, &peds);
        let acts = b.stand_down();
        assert!(has(&acts, |x| *x == Action::Stop { who: c }));
        assert!(has(&acts, |x| *x == Action::Release { suspect: a }));
        assert!(b.cases.is_empty());
        assert!(b.stand_down().is_empty());
    }

    #[test]
    fn a_stalled_officer_is_sent_again_and_a_vanished_suspect_closes_the_case() {
        let mut b = Brain::new(Tuning::default());
        let (a, c) = (10, 20);
        let peds = vec![attacker(a, 0.0, 11), civ(11, 1.0), cop(c, 30.0)];
        run(&mut b, 1000, &peds);
        run(&mut b, 1600, &peds);
        assert!(!has(&run(&mut b, 2600, &peds), |x| matches!(x, Action::GoTo { .. })), "not every scan");
        assert!(has(&run(&mut b, 4200, &peds), |x| matches!(x, Action::GoTo { .. })), "no closer after 2.5 s");
        let gone = vec![civ(11, 1.0), cop(c, 30.0)];
        let acts = run(&mut b, 5000, &gone);
        assert!(has(&acts, |x| *x == Action::Stop { who: c }));
        assert_eq!(b.closed, vec![(Outcome::Gone, 1)]);
    }

    #[test]
    fn tempers_spread() {
        let low = (0..1000u64).filter(|k| temper(k * 7919 + 13) < 65).count();
        assert!((560..740).contains(&low), "{low}");
    }
}

