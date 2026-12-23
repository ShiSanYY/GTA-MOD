# StreetLaw

A mod for ReCity's `mods` folder (Xbox Series build 1.0.2.1 of the game): the police deal with peds who attack
other peds, instead of walking past them.

Status: 0.1.0, in testing (2026-12-18). What was seen in game and what was not is listed under
[What was checked](#what-was-checked); `TASKS.md` has the evidence for each line.

## What it does

- **A fight is a case.** A ped that attacks another (fists, a weapon in hand, shots) becomes the suspect of a
  case. The one who hits back is not a suspect while the attacker is still a threat.
- **Someone has to see it.** An officer within 40 m sees it. Otherwise a bystander within 25 m calls the police,
  which takes a few seconds; officers then come from up to 150 m, and when none is that near the game's own
  police units are sent for and arrive by car, most of a minute later.
- **Fists: an arrest.** The officer runs in, orders the suspect to give up (whatever it was doing stops and its
  hands go up), cuffs it and holds it for 20 s. A first fist fight ends with a release; a second one, a weapon,
  or a victim left on the ground, and the suspect stays in cuffs for 90 s more. There is no ride to a station
  yet: it is then let go.
- **A weapon: guns out.** Against a suspect who attacks with a weapon the officers draw and fire until it is down.
  One who has stopped is ordered to give up: by temper it does, or it turns on the officer. An officer hurt by
  the suspect is taken off the case and backup is called.
- **You (off by default).** With `[police] protect_player = 1`, a ped that attacks you is a suspect too, unless
  you hit first or are wanted. This helps when an officer is close; see the limits for why it ships off.
- **Street fights.** With nothing else going on, a gang member near you picks a fight with a passer-by, at most
  about every five minutes and only when one walks within 6 m of a passer-by, 10 to 45 m from you. Without this
  the police have very little to do: the street's own peds almost never fight by themselves. It can be switched
  off. With a player who stands still, the three runs set up like a player's had two such fights in about 40
  minutes (and one more that the gang member did not take up).

It keeps out during story missions, loading screens and character switches (it lets go of everyone when one
starts), never touches a ped or an officer a script made (a mission's or a staged street scene's), and never
gives a task to a ped that is falling, lying on the ground or swimming. An officer in a car is told out only
once the car has stopped.

## Install

Download `StreetLaw-<version>.zip` from the [releases](../../releases) and copy `StreetLaw.dll` and
`StreetLaw.ini` into the `mods` folder beside `ReCity.exe` (the folder above the game's `larp` folder; the game
also reads `larp\mods`). `StreetLaw.log` is written there. It runs beside VarIable Weather Everywhere; it does not need ViceHook.

The ReCity launcher shows it under Settings, Mods, once the two files are there: the mod's own switch, and two
of its parts, the help when you are attacked and the street fights. They write `enabled`, `protect_player` and
`incidents` in `StreetLaw.ini`; with `enabled = 0` the mod loads and leaves at once, without touching the game.

## Settings

`StreetLaw.ini` holds every switch with a line of explanation: the whole mod, story missions, arrests, the
protection of the player, the officers' weapons, how far an officer sees, how long a suspect is held, the
witness call and its delay, the units call, how often suspects give up, the street fights and how often, and a
development log.

## Limits

- **Help for the player is often too late.** A gang ped beating a player who does nothing kills it in 14 to 27 s
  (four runs). An officer 20 m away had the attacker in cuffs 6 s after the case opened (one run); with no officer
  close, the call and the units take about a minute. The mod does not make the player harder to kill.
- **One death of the player is not explained.** In one test the player, left at 50 hp by the attack, died about
  17 s after its attacker was released, with two officers near it whom the game showed as "in combat". The
  attacker was 28 m away and running 8 s before; nothing says what killed the player.
- **Officers were once shown "in combat with the player".** Staging that scene again (a second attack right
  after a release, the officers of a units call still there), the three officers were shown as in combat with
  the player, who was not wanted, from half a second after the release and for the five minutes watched. They
  stood 8 to 16 m away, weapons not drawn, and did nothing to it; clearing their tasks changed nothing; none of
  them was sent to the second attack 8 m from them. Two other runs of the same chain with that flag logged did
  not show the state, one of them repeating the test's own steps one at a time (nothing, the player's health
  written down, a ped made beside it). So it is not known what brings it about, whether the mod has a part in
  it, or whether it is what killed the player above. Switching `[police] protect_player` or `[witnesses] units`
  off is the way to keep the mod out of such scenes. With `protect_player = 0` (one test) a gang ped beat the
  player for 81 s with two officers in the street and the mod opened no case; `units = 0` was not run.
- **The officers' shots are made by the mod.** The game's street officers, told to fight a ped, draw and aim but
  do not fire, even when shot at (three tests). The mod fires for an officer that has its weapon out, from where
  it stands, one shot every 0.5 to 1.2 s, with more misses from further away.
- **A cuffed suspect stays where it is**, then is let go. Putting it in the police car is not done. A suspect
  who gave up with a pistol in hand keeps it in hand while cuffed: the command that takes it away has no effect.
- **A victim is left as it is.** One that was knocked out stays on the ground (`REVIVE_INJURED_PED` does nothing
  to it); one that cowers goes on cowering. `[victims] care = 1` tries to send it on its way and did nothing in
  two tests: it is off by default.
- **Street fights are started only by gang members**, known by their model (the 62 `g_m_*` and `g_f_*` models of
  ViceHook's spawn list): those seen in game fight when told to, civilians and junkies run. Where no gang member
  walks, the mod only reacts to fights that start by themselves.
- **The units call is the game's own response to a place.** Of 23 calls, an officer was on the scene 41 to 59 s
  later 15 times and nobody came in two minutes once; 7 cannot be judged (the player died or was moved within
  36 s four times, and three were made while the units of an earlier call were arriving or there). The player's
  wanted level stayed 0 at every reading.
- **An officer sent for may not come.** One sent from 82 m walked the other way for a minute. An officer who gets
  no nearer for 10 s is taken off the case and another one, or the units, are sent for (unit-tested; not seen in
  game since).
- **A single shot can pass for a weapon in hand**: the mod reads "is shooting" a few times a second.
- **Foot chases are off by default**: the flee task was seen to keep a ped running on the spot.
- Only build 1.0.2.1: on another build the mod finds its addresses by pattern or stays off, and says so in its log.

## What was checked

In game, on one save, at one place (a strip mall with a police presence), on 2026-12-18. "A test" means a ped
made and set fighting by a ViceHook script; the officers were always the street's own or the game's units.

- A brawl between two of the street's own peds, ended by the street's own officers: call, units, order, cuffs,
  release. Once started by a development command, twice by the mod's own street fight in runs set up like a
  player's (no ViceHook; the second with the shipped settings as they are, the gang member known by its model).
  Both with earlier builds. With the final build, two runs of that kind: one (10 minutes) had no fight and no
  fault; the other, with the shipped file (`protect_player = 0`, mods in the folder above the executable's),
  had the mod's street fight after 6 minutes, the call, the units, an officer out of its car
  54 s later, the order and the cuffs. That run ended 20 s later, before the release.
- The same with a gang ped and a civilian made by a test (four times), and the repeat offender left in cuffs and
  let go 90 s later (once).
- A gunman made by a test: officers fire, the gunman is down in 17 s (once, with the build of 13:19, not with
  the final one); a gunman who had stopped shooting is ordered to give up, does, and is cuffed (once; the officers
  had not drawn their weapons).
- A gang ped made by a test attacks the player, who does nothing: twelve attacks in eleven runs. In four the
  player was dead before any officer came. In six the attacker was cuffed (once by an officer who was 20 m away,
  five times by called units while the test kept the player alive). In one the attacker, cuffed while still
  hitting, beat the player to death in cuffs: since then the order stops the suspect at once and nobody is cuffed
  while still hitting (seen twice with the final build, in development runs: hands up when cuffed, the player
  untouched). The last is the second attack of the staged run in the limits.
- Officers arriving by car: the car is stopped (11 to 15 m/s to 0 in under 3 s) before they are told out (five
  times).
- Cost: a scan of the street takes 0.9 ms on average (1.3 ms for the slowest twentieth of the 10 s averages),
  twice a second with no case open and four times with one, in 70 minutes of development sessions. Four scans
  took 10 to 32 ms, which is a frame or so lost each. Without the development log, in two runs set up like a
  player's: 0.35 to 0.48 ms, worst 6.2 ms. Two pairs of alternated 7-minute runs with and without an
  earlier build of the mod gave 29.2 and 28.4 fps with, 29.0 and 28.7 without: no difference beyond the spread
  between two runs.

Not checked in game: foot chases, a story mission starting while a case is open, any place other than that
one, a session longer than an hour, a player who fights back or plays at all (every run had the player
standing), and three rules that only have unit tests: the officer who does not come, the officer hurt far from
the suspect, the suspect who fights on in cuffs.

The decisions (`src/brain.rs`) have no game calls and run in 29 unit tests: `cargo test --release --offline`.

## Build

```
python -I tools/gen_ids.py <vicehook>/data/natives-1794606036.json   # only when the list of commands changes
cargo build --release --offline
cargo run --release --offline --example offline_check -- <path to game_scarlett_master.exe>
```

The last line checks, without starting the game, that every command id the mod uses and its four engine
addresses are found in the executable.

## Credits and licence

GPL-3.0-or-later. The loader side (waiting for the game image, binding script commands by id, the tick from
`PLAYER_PED_ID`, the guarded calls) follows VarIable Weather Everywhere (GPL-3.0-or-later). The command ids come
from ViceHook's native table (MIT), itself from ScriptHook VI NativeDB (CC BY 4.0); the ped pool walk follows
ViceHook's. Nothing of the game is in this folder.
