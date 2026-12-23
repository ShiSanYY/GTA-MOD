//! `StreetLaw.ini`, beside the DLL: read at start, written with the defaults when missing.

use crate::brain::Tuning;

#[derive(Clone, Debug, PartialEq)]
pub struct Config {
    /// The whole mod.
    pub enabled: bool,
    /// Keep working during story missions (off: the mod lets go of everyone while one runs).
    pub in_missions: bool,
    /// Peds and officers the game's own street events made count too (story missions never do).
    pub event_peds: bool,
    /// Real ms between two looks at the street while a case is open (twice that with none).
    pub scan_ms: u64,
    pub tuning: Tuning,
    /// Development: a detailed log (a census of the peds, every decision, the cost of each scan).
    pub dev: bool,
    /// With `dev`: peds a script made (a test's) can be suspects. Never officers.
    pub dev_scripted: bool,
}

impl Default for Config {
    fn default() -> Self {
        Config { enabled: true, in_missions: false, event_peds: false, scan_ms: 250, tuning: Tuning { protect_player: false, ..Tuning::default() }, dev: false, dev_scripted: false }
    }
}

pub const DEFAULT_INI: &str = include_str!("../StreetLaw.ini");


fn flag(v: &str) -> Option<bool> {
    match v.trim().to_ascii_lowercase().as_str() {
        "1" | "on" | "true" | "yes" => Some(true),
        "0" | "off" | "false" | "no" => Some(false),
        _ => None,
    }
}

fn number(v: &str, lo: f32, hi: f32) -> Option<f32> {
    v.trim().parse::<f32>().ok().filter(|x| x.is_finite() && (lo..=hi).contains(x))
}

/// Reads the settings; each line it could not use is reported in `problems`.
pub fn parse(text: &str, problems: &mut Vec<String>) -> Config {
    let mut c = Config::default();
    for (n, raw) in text.lines().enumerate() {
        let line = raw.trim().trim_start_matches('\u{feff}');
        if line.is_empty() || line.starts_with(';') || line.starts_with('#') || line.starts_with('[') {
            continue;
        }
        let Some((k, v)) = line.split_once('=') else {
            problems.push(format!("line {}: no '=' in \"{line}\"", n + 1));
            continue;
        };
        let (k, v) = (k.trim().to_ascii_lowercase(), v.split(';').next().unwrap_or("").trim());
        let t = &mut c.tuning;
        let ok = match k.as_str() {
            "enabled" => flag(v).map(|b| c.enabled = b).is_some(),
            "in_missions" => flag(v).map(|b| c.in_missions = b).is_some(),
            "event_peds" => flag(v).map(|b| c.event_peds = b).is_some(),
            "units" => flag(v).map(|b| t.dispatch_units = b).is_some(),
            "scan_ms" => number(v, 50.0, 2000.0).map(|x| c.scan_ms = x as u64).is_some(),
            "arrests" => flag(v).map(|b| t.arrests = b).is_some(),
            "protect_player" => flag(v).map(|b| t.protect_player = b).is_some(),
            "lethal_force" => flag(v).map(|b| t.lethal = b).is_some(),
            "sight" => number(v, 5.0, 150.0).map(|x| t.sight_m = x).is_some(),
            "custody" => number(v, 3.0, 600.0).map(|x| t.custody_ms = (x * 1000.0) as u64).is_some(),
            "calls" => flag(v).map(|b| t.witness_calls = b).is_some(),
            "call_delay" => number(v, 0.0, 120.0).map(|x| t.call_delay_ms = (x * 1000.0) as u64).is_some(),
            "dispatch" => number(v, 10.0, 300.0).map(|x| t.dispatch_m = x).is_some(),
            "comply" => number(v, 0.0, 100.0).map(|x| t.comply_pct = x as u32).is_some(),
            "chases" => flag(v).map(|b| t.chase = b).is_some(),
            "armed_comply" => number(v, 0.0, 100.0).map(|x| t.armed_comply_pct = x as u32).is_some(),
            "detain" => number(v, 10.0, 3600.0).map(|x| t.detain_ms = (x * 1000.0) as u64).is_some(),
            "care" => flag(v).map(|b| t.victim_care = b).is_some(),
            "incidents" => flag(v).map(|b| t.incidents = b).is_some(),
            "incident_minutes" => number(v, 0.2, 240.0).map(|x| t.incident_gap_ms = (x * 60_000.0) as u64).is_some(),
            "dev" => flag(v).map(|b| c.dev = b).is_some(),
            "scripted_peds" => flag(v).map(|b| c.dev_scripted = b).is_some(),
            _ => {
                problems.push(format!("line {}: unknown setting \"{k}\"", n + 1));
                true
            }
        };
        if !ok {
            problems.push(format!("line {}: \"{v}\" is not a value {k} takes; kept the default", n + 1));
        }
    }
    if c.tuning.dispatch_m < c.tuning.sight_m {
        problems.push(format!("dispatch ({}) is below sight ({}): using {} for both", c.tuning.dispatch_m, c.tuning.sight_m, c.tuning.sight_m));
        c.tuning.dispatch_m = c.tuning.sight_m;
    }
    c
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_shipped_file_is_the_defaults() {
        let mut p = Vec::new();
        assert_eq!(parse(DEFAULT_INI, &mut p), Config::default());
        assert!(p.is_empty(), "{p:?}");
    }

    #[test]
    fn local_profile_keeps_witness_calls_without_extra_dispatch() {
        let mut p = Vec::new();
        let c = parse(&DEFAULT_INI.replace("units = 1", "units = 0"), &mut p);
        assert!(!c.tuning.dispatch_units && !c.in_missions && !c.event_peds && p.is_empty());
    }

    #[test]
    fn the_ini_beside_the_dll_matches_the_defaults() {
        let file = include_str!("../StreetLaw.ini").replace("\r\n", "\n");
        assert_eq!(file, DEFAULT_INI.replace("\r\n","\n"), "StreetLaw.ini and DEFAULT_INI differ");
    }

    #[test]
    fn values_are_read() {
        let mut p = Vec::new();
        let c = parse("[police]\nsight = 25 ; metres\ncustody=45\nlethal_force = off\n[dev]\ndev = 1\nevent_peds = yes\nscripted_peds = 1\nunits = 0\ncomply = 30\nchases = 1\n", &mut p);
        assert!(p.is_empty(), "{p:?}");
        assert_eq!(c.tuning.sight_m, 25.0);
        assert_eq!(c.tuning.custody_ms, 45_000);
        assert!(!c.tuning.lethal);
        assert!(c.dev && c.event_peds && c.dev_scripted && !c.tuning.dispatch_units && c.tuning.chase);
        assert_eq!(c.tuning.comply_pct, 30);
    }

    #[test]
    fn bad_values_keep_defaults_and_say_so() {
        let mut p = Vec::new();
        let c = parse("sight = far\ncomply = 140\nfoo = 1\nnonsense\n", &mut p);
        assert_eq!(c, Config::default());
        assert_eq!(p.len(), 4, "{p:?}");
        let mut p = Vec::new();
        let c = parse("sight = 100\ndispatch = 50\n", &mut p);
        assert_eq!((c.tuning.sight_m, c.tuning.dispatch_m), (100.0, 100.0));
        assert_eq!(p.len(), 1);
    }
}

