# StreetLaw: ledger

A DLL for larp's `mods` folder: police that deal with violent NPCs, and NPCs that react to what happens around
them. Standalone like VarIable Weather (binds the game's script commands by id, ticks from `PLAYER_PED_ID`).
An item is ticked only once it was seen working in game; the evidence is named beside it.

Test setup (2026-12-18): `E:\larp\jeu-npc\larp\larpb.exe` (the installed build 7d0be4bd under another name), ViceHook
0.14.2 with a Lua probe (`mods\scripts\probe`: runs `cmd.lua`, writes `out-<id>.txt`), a copy of the save
(`data-snap-1217` to `data-bench`), `tools\npc-warm.txt` for the menu, `tools\vhpipe.ps1`, `tools\shotn.ps1`.

## Phase 0: what the game gives us (probes)

- [x] P1 enumerate the peds around the player: `GET_PED_NEARBY_PEDS` and `_GET_ENTITIES_NEAR_POINT` give nothing usable (c01, c02);
      the ped pool walk (ViceHook's) in the DLL: 149 to 184 peds, every one with a handle (npc4 log, 12:14 to 12:28)
- [x] P2 police vs civilian: relationship group 0xA49E591C on `s_m_x_vc_policedispatch_00`, ambient civilian group 0x9D85F5D4
      population type 6, player 7, script-made peds 8 (c03, c04). Still to see on the game's own officers (the roster in the log)
- [x] P3 aggressor: `IS_PED_IN_COMBAT(a, none)` and `(a, victim)` true, `IS_PED_IN_MELEE_COMBAT` true on both, the victim's
      `IS_PED_IN_COMBAT` false; `HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(victim, attacker)` true and stays true (c11, c15)
- [x] P4 staged fight: `TASK_COMBAT_PED(gang ped, civilian, 0, 16, 0, 0)`: victim 150 -> 79 hp in 16 s. The same on a civilian
      model makes the tasked ped flee (c08 to c11)
- [x] P5 `TASK_ARREST_PED(cop, npc)` does nothing: status 7, the officer does not move, armed or not (c12, c13)
- [x] P6 `TASK_HANDS_UP(ped, ms, cop, -1, 0)` (status 97 = 1 while it runs) + `CUFF_PED` (hands behind the back, walks when
      tasked) (c13 to c15, shot npc3_c14.png); `TASK_COMBAT_PED(armed cop, attacker)` shoots: 150 -> 36 hp in 4 s (c17)
- [x] P7 `CLEAR_PED_TASKS(ped, true, true)` stops a fight; `GET_SCRIPT_TASK_STATUS(ped, 97, true)`: 1 running, 7 none,
      2 interrupted. The go-to task has no known status id (joaat of the old name answers 7 while the ped runs) (c18)
- [ ] P8 story missions: the mission controller script in the thread table (as VarIable Weather does); cutscenes: nothing yet

## Phase 1: the user's example, end to end

- [x] S1 mod skeleton: image, bind by id, tick, guard, ini, log, offline check of every id used: 59 ids bind on the exe on
      disk, the four engine addresses match; in game beside ViceHook: 6,820 commands bound, hooked (npc4 log 12:12:43)
- [x] S2 ped scan, classification, incidents: brawl (c28) and gunman (c29), both with peds the probe made, each opened a
      case within 1 s; a street ped as suspect: npc7 13:05:39; the scripted
      scene's peds are left alone (npc6 log: "OFFICER not-ambient"). The scan is not staggered (see S5)
- [x] S3a a brawl (attacker and victim made by the probe) handled by the street's own officers (population type 6), npc6 c28, log saved as runs\npc6.streetlaw.log:
      12:44:36 case + witness call, 12:44:45 units called (no officer near), 12:45:26 three officers 110 m away in vehicles,
      12:45:34 one gets out at 35 m, 12:45:50 order (hands up), 12:45:52 cuffed, 12:46:12 released; wanted level 0 throughout
- [x] S3a' the same with street peds only (no ped of the probe): npc7 13:05:39 a street gang ped (group 0xCC7D7358,
      population type 4) sent at a street junkie by `StreetLaw.do brawl`; case, call, units at 13:05:48, officer out of
      its car at 13:06:38, order 13:06:58, cuffed 13:06:59, released 13:07:20 (shots npc7_street_*.png, the player's view)
- [x] S3b force on an armed suspect. Street officers told to fight draw and aim but do not fire: npc7 c35 (two officers,
      weapon in hand, in combat 90 s, no shot, gunman 150 hp), c36 (from 10 m, also with combat attributes 5 and 46: no
      shot in 42 s), c37 (the gunman told to fight the officer: officer dead in 8 s without firing). So the mod makes
      the shots (`SHOOT_SINGLE_BULLET_BETWEEN_COORDS`, the officer as owner; c39: 150 -> 125 -> 100 -> 75 -> 44 hp, wanted
      level 0). Seen: npc8 c41 (gunman and victim made by the probe, two street officers), 13:28:57 force, first shot
      13:29:02 from 8 m, gunman 150 -> 111 -> 91 -> 52 -> 49 -> 10 hp, weapon out of its hand, "Neutralised after 17 s"
      (shot npc8_c41_1b.png: the officer aiming, the gunman hit). Not seen: the gunman who gives up at gunpoint
- [x] S4 beside VarIable Weather Everywhere, no ViceHook, shipped settings but `incident_minutes = 2`, dev off (npc9, 14
      minutes): both mods hooked and running (weather set 13:40:55), and by itself: 13:46:39 a gang ped of the street
      goes for a passer-by, case, call, units 13:46:47, officer out of its car 13:47:42, order 13:48:02, cuffed
      13:48:03, released 13:48:23. No error line in either log
- [x] S5 cost. Measured by the mod (dev off): 0.39 to 0.50 ms a scan (worst 0.9 ms with no case; 1.7 ms, once 5.4 ms,
      while a case ran), two scans a second with no case open, four with one. Alternated 7-minute runs, standing
      window 240-400 s, VarIable Weather in all four, `incidents = 0` in the runs with the mod: without 29.0 and 28.7
      fps (median 29.4, 28.9; p95 39.2, 40.2 ms), with 29.2 and 28.4 fps (median 29.5, 29.0; p95 38.8, 41.2 ms): no
      difference outside the spread between two runs of the same kind (runs slab1..4)

## Phase 2: layers (each an ini switch)

- [ ] L1 witnesses: the call is built and seen (six times); bystanders that flee, cower or watch: not built
- [x] L2 proportional response: fists -> arrest (S3a), weapon and shots -> officers fire (S3b, seen once with the
      build of 13:19, not with the final one). An armed suspect who has stopped is ordered to give up and does: seen
      once (npc14 c70; the officers' firearm flags were false at 15:41:47 and 15:41:57: no gun was pointed)
- [ ] L3 victims: the one who hits back is not a suspect (unit-tested, not seen). "Told it is over" did nothing in npc8
      c34 (tasks cleared + a walk: the victim stayed, fleeing true) nor with its events blocked for 20 s (npc10 c47):
      `[victims] care` is off by default since. A knocked-out victim stays down: `REVIVE_INJURED_PED` did nothing (npc8 c44)
- [ ] L4 police presence: backup call when an officer is hurt (seen to be made, npc7 13:14:23: it brought nobody);
      a repeat offender left in cuffs and let go 90 s later (npc8 c42: detained 13:35:19, let go 13:36:49, uncuffed);
      chase and search: built, off, not seen. No ride to a station
- [ ] L5 player: a ped that attacks the player is a suspect unless the player started it or is wanted. Seen in game
      with a gang ped a test made and a player who does nothing: 8 staged attacks (see the notes of npc10 to npc13).
      In time only with an officer close (npc10 c49: 20 m away, cuffs 6 s after the case opened). The player died
      under the fists in 15 to 28 s in 4 of 4 runs with no officer close (c53, c54, c56, c60); the units take about
      a minute. OPEN: the player's death some 17 s after the release in c49 is not explained. c59, c64 and c66 were
      not that scene (called units, the player kept alive by the test); the one staged repeat (npc17 c75) showed
      the officers "in combat with the player" after the release, harmless for 5 minutes. Surrender instead of
      death: not built
- [x] L6 street incidents: a gang member goes for a passer-by about every `incident_minutes`. Seen by itself in npc9
      (13:46:39), with the build that knew gang members by two relationship groups. npc8: a junkie picked twice did
      not fight (ran): junkies are out, and a ped that does not fight within 10 s is not asked again
- [x] L6' gang members known by model (the 62 `g_m_*` / `g_f_*` of ViceHook's spawn list) instead of by those two
      groups: seen in npc15 (15:48:32, a fight breaks out by itself, whole chain after it)

## Notes

- 2026-12-18, session npc3 (save copy, player at -6362, 3856, 18): the complaint reproduced: two officers 3 m from a ped
  beating another did nothing, then walked over and stood there (shot npc3_c11b.png).
- An entity is two cells; a vector is two cells (x, y in the first, z in the second); results come back the same way.
- c18: an officer sent with `TASK_GO_TO_ENTITY(cop, suspect, -1, 2.0, 2.0)` covered 11 m in 2.4 s; with stop distance 1.0 it
  stopped at 2.0 m, so the cuff distance is 2.6 m. Bystanders joined the brawl and beat the suspect who had its hands up:
  the surrender has to block events, and the others have to be told to stop.
- c19 CRASH (11:58:09, read of 0xFFFFFFFFFFFFFFFF at game+0x10EDA45, a task update on a job thread): two of the spawned peds
  were falling under the map when `TASK_COWER`, `TASK_FLEE_PED` and `TASK_GO_TO_ENTITY` were given. Rule in the mod: never
  task a ped that is in the air, falling, swimming, on the ground or in a vehicle. Which of the three commands it was is
  not known: `TASK_COWER` and `TASK_FLEE_PED` are still to be run alone on a ped that stands.
- Not yet run in game: `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS`, `UNCUFF_PED`, `TASK_TURN_PED_TO_FACE_ENTITY`,
  `TASK_WANDER_STANDARD`, `IS_PED_ARMED` flags other than 7, `GET_PLAYER_WANTED_LEVEL`, `IS_PED_IN_ANY_VEHICLE`.
- 2026-12-18, session npc4 (first run of the DLL). A scan: 0.4 to 0.9 ms for about 1,500 commands, every 250 ms (worst
  2.8 ms, once 7.2 ms). The population types on the street are 4, 5 and 6; a script's peds are 8 and are mission entities.
- npc4, staged brawl (c21, probe peds): case opened 1 s after the first blow, a witness's call, an officer sent from
  113 m 9 s later, there in 27 s, order (hands up, status 97 = 1), cuffed 1.5 s after, held 20 s (shot npc4_now.png).
  BUT that officer (`ie_dcsha_m_00`, population type 8, script 36) belongs to a scene the game's own script stages here
  about 100 s after the world loads (two officers 125 m from the player, then a pair that fights for 10 s and is
  removed: seen again in npc5). The mod had also cuffed that scene's attacker. So: a script's peds are left alone by
  default (`event_peds = 0`), and the arrest by the street's own officers is still to be seen.
- npc4, c23: `_CREATE_LAW_DISPATCH_RESPONSE_FOR_COORDS(player ped, place, 0, 0, 0, 0, false)` returned 0; officers within
  230 m went 2 (5.5 minutes of baseline, every census line) to 3, 5, 6 in 40 to 70 s; two of population type 6 walked up to
  the place, one first seen in a vehicle; the player's wanted level and score stayed 0 for 100 s. The handler takes the
  entity's player law state (game+0x3EB66F0): it returns -1 for an entity that is not a player. One observation.
- npc4, c24 (each alone, on peds that stand, no crash): `UNCUFF_PED` uncuffs; `TASK_WANDER_STANDARD(ped, 10.0, 10)` walks
  (5.4 m in 5 s); `IS_PED_ARMED(ped, 4)` is true with a pistol in hand and false without (flag 7 the same, 1 and 2
  false); `TASK_TURN_PED_TO_FACE_ENTITY` turns; `TASK_FLEE_PED(victim, attacker, 12000, 0)` on a cowering victim: flees
  in place (0 m); `TASK_COWER(ped, 8000, attacker, 0)`: no visible state. So the c19 crash was the falling peds.
- npc4, c25 (gunman): the gang ped with a pistol shot once (victim 150 -> 34 hp in 2 s), then stood. The officer the mod
  sent to fight was the script's, unarmed: it did nothing to the gunman in 60 s. Every officer in the roster reads
  unarmed (nothing in hand). To see: does a street officer draw and fire when told to fight.
- 2026-12-18, session npc6 (build with `event_peds = 0`; dev switches on). `StreetLaw.do brawl` on street peds makes no
  fight: a junkie (group 0x77FB9D19) sent at a ped 14 m away and a civilian sent at one 1 m away did nothing in 75 s
  and 20 s. Fights are staged with the probe's gang ped (`scripted_peds = 1` admits it; never an officer).
- npc6, c28: the whole chain with street officers (see S3a). Second observation of the units call: 2 officers (the
  script's) in every census line from 12:38 to 12:44:45, 5 from 12:46:01. `TASK_LEAVE_ANY_VEHICLE(officer, 0, 0)` got the
  officer out (on foot and sent 5 s later); after the mod's `Stop` it went back to its vehicle by itself. Whether the
  car was moving when it was told to get out is not known. After the release the victim still cowers where it was
  (fleeing true, 0.8 m from the attacker, 50 hp) for at least 2 minutes: nobody deals with it.
- npc6, c29 (gunman, two street officers 14 and 15 m away): victim dead in 2 s. Both officers sent to fight at once.
  One had a weapon in hand 11 s later; the other was shot (43 hp, fleeing, then 10 hp and down). The gunman kept 150
  hp. When it stopped shooting for 6 s the mod ordered it (the wounded, fleeing officer was picked to give the
  order), it raised its hands, was cuffed with the pistol still in hand, and "detained": it stands there cuffed.
  The surviving officer left the area within 90 s. To fix: never send an officer that is hurt, fleeing or down; an
  officer shot = backup; a killer is not approached at a walk by an officer with empty hands; take the weapon away.
- npc6, c30: `SET_CURRENT_PED_WEAPON(ped, joaat("weapon_unarmed"), true, 0, false, false, 0)` leaves the pistol in hand;
  `TASK_ARREST_PED(cop, suspect)` again nothing in 20 s; `GET_CLOSEST_VEHICLE(place, 80.0, 0, 70)` returns nothing.
  A ped from a key of the log, in the probe: `ent(key)` in `lib.txt`.
- Advisor (12:33) still open: one run with no ViceHook, VarIable Weather loaded, dev = 0 (S4); alternated on/off fps
  runs (S5); nothing goes into `E:\larp\jeu` without the user's say.
- 2026-12-18, session npc7 (build of 13:01: hurt officers not sent, backup call, detention ends after 90 s, victim told
  it is over, roster with the first cell). An entity's first cell is the same for every ped of a session
  (0x298cb81666bf32c6 in npc7) and changes with the session: the probe's `ent(first cell, key)` builds one from the roster.
- npc7: plain `TASK_COMBAT_PED` does make a street gang ped fight (7 m from the player, victim 3 m from it). The two
  failures of npc6 were a junkie 50 m from the player and a civilian.
- npc7, c38: `SET_PED_RELATIONSHIP_GROUP_HASH(ped, joaat("STREETLAW_WANTED"))` does not take (the group reads back
  unchanged): a group that does not exist is refused. `GET_RELATIONSHIP_BETWEEN_PEDS(officer, gunman)` = 0 both ways.
- npc7: the third units call of the session (13:14:23, backup for the officer the gunman killed) brought nobody in
  2 minutes; the first (13:05:48) brought three officers in 40 s. Not understood (a limit of the game's, or chance).
- Build of 13:19 adds: officers' shots made by the mod (`Fire`), street incidents (`[street] incidents`, a tough of
  groups 0xCC7D7358 / 0x618CAA60 / 0x77FB9D19 goes for a passer-by within 6 m, 10 to 45 m from the player, about
  every `incident_minutes`). 25 unit tests pass. Neither seen in game yet.
- 2026-12-18, session npc8 (build of 13:19). c34: third whole chain with probe peds (83 s). c41: officers' fire (S3b).
  c42: the officer told to get out 33 m away was still driving when it passed within 5 m, gave the order from the
  car and was 143 m away before it was on foot: the suspect stood with its hands up for a minute. Fixed after: the
  order needs an officer on its feet, an officer in a car is told again every 2.5 s, and the car is brought to a
  halt first (`GET_VEHICLE_PED_IS_USING`, `BRING_VEHICLE_TO_HALT(vehicle, 4.0, 3, false, false)`: NOT yet run in game).
- Units calls made by the mod so far: 12:44:44, 13:05:48, 13:27:19, 13:33:02, 13:46:47 (an officer on the scene 41 to
  55 s later each time) and 13:14:23 (nobody in 2 minutes). The player's wanted level was 0 at every probe line.
- A ped let go by the mod stood where it was (c43): `free` now gives it a walk. Not yet seen.
- The game's idle camera takes over without ViceHook's scripted camera: pictures of a player-like run show the
  player's character, not the scene. The log is the evidence there.
- 2026-12-18, session npc10 (build of 14:23). c47: whole chain with the car halted first (units 14:26:53, officer on
  foot 14:27:39, order 14:27:53, cuffs 14:27:55, released 14:28:15). c48: a released suspect walks away (66 m).
  c49: a gang ped a test made beats the player (who does nothing); a street officer 20 m away is sent at once:
  case 14:29:53, order 14:29:57, cuffs 14:29:59, released 14:30:19; the player was at 50 hp. Then the screen faded
  at 14:30:43 and the player was 300 m away at full health: it had died (about 14:30:36, the fade comes 6 to 7 s
  after a death in the four deaths timed later). Not explained: at 14:30:28 the released attacker was 28 m away
  and two officers showed `combat` (one on foot 4 m from the player, one arriving in a car at 13 m); the mod gave no
  order after 14:30:19. c50 (gunman) was spoilt by that respawn.
- npc10 c52: the player does not die by itself at 50 hp (it climbs back to 65 = half of 130 and stays, 100 s).
- npc10 c53, npc11 c54, c56, c60: the same attack with no officer close: the player dies in 23, 19, 27 and 14 s
  (`GET_PED_SOURCE_OF_DEATH` = the attacker in the three runs that asked). The case opens within 5 s, the witness
  call takes 6 s, the units about a minute: too late for a player who stands still.
- npc11 c59: the player kept alive by the test until the cuffs: units called 14:56:45, officer on the scene
  14:57:43, order 14:58:01, cuffs 14:58:03, released 14:58:23; nothing touched the player in the 150 s after.
- npc12 c64 (player held at 65 hp until the cuffs): no death either (125 s watched after the cuffs, no officer in
  combat with the player in the 10 s rosters). It showed a bug instead: an officer told out of a car doing 11 m/s,
  34 m from the fight, was at 60 hp two seconds later and at 1 hp after ten; the mod read that as "hurt by the
  suspect": officers beat the suspect down (150 -> 50 hp) and held it 90 s for a fist fight. Fixed: nobody is told
  out of a car faster than 1.5 m/s (the halt comes first), and an officer hurt more than 8 m from an unarmed suspect
  does not make the case a deadly one.
- npc13 c66 (build with those fixes): car at 11.2 m/s -> "halt first"; 2.6 s later 0.0 m/s -> out; order 15:28:37,
  cuffs 15:28:41, released 15:29:01; no officer under 150 hp in the session. `BRING_VEHICLE_TO_HALT` does stop it.
- npc13 c67 (gunman): the only officer around, sent from 82 m, walked the other way for a minute while told to go
  to the suspect every 2.6 s (55 -> 109 m from the player); a script's officer driving by (population type 8) was
  put on the case and could not be told anything; the case was stood down after 66 s with the gunman standing
  there, its victim dead. Fixed after: an officer on foot who gets no nearer for 10 s is taken off the case (another
  one, or the units, are sent for), and only the street's own officers are picked. 28 unit tests pass.
  Whether `TASK_GO_TO_ENTITY` works at all from beyond 40 m is not known (the officer was gone before the test).
- npc14 c70 (final build, sha256 4e908af3e0331fd0...): gunman made by a test shoots a civilian made by a test (150 ->
  33 hp in a second; the case is opened as `Armed`, the shot itself was not caught) and stands there: units called
  15:40:35, an officer out of a car (11.3 -> 0.0 m/s first) 15:41:26, another sent from 84 m at 15:41:32 gives the
  order at 15:41:50 (so the go-to does work from that far), hands up, cuffs 15:41:53, detained 15:42:13. It keeps
  the pistol in hand while cuffed. No officer under 150 hp in the session, no shot by the mod.
- npc15 (the same DLL, the shipped ini as is, no ViceHook, VarIable Weather loaded): 15:48:32 a fight breaks out by
  itself (a gang member 5 m from a passer-by), case 15:48:33, units called 15:48:42, officer out of its car
  15:49:40, order 15:49:56, cuffs 15:49:58, released 15:50:18.
- npc14 c70, the other case: a `Brawl` between two peds 78 m from the player (0x203456b25299f on 0x203446b25299f,
  never within 30 m: not in a roster, not identified) opened at 15:40:57, took the arriving unit first and made a
  second units call; closed `Gone` after 38 s.
- npc15, to the end (22 min): that one fight, no other in the 15 minutes after it (no line says why: without the
  development log a try that finds no pair is not written). A scan cost 0.42 to 0.48 ms, twice a second, worst
  6.2 ms; no fault line.
- npc16 c72 (DLL 4e908af3): THE BUG OF THE DAY. Order 16:09:18.05, cuffs 16:09:19.67 while the attacker was still
  in melee, its hands-up task at status 0 (waiting); the roster of 16:09:20.97 shows it `combat melee cuffed` 1 m
  from the player; the player went 85 -> 0 hp in 6 s; source of death = the attacker (a ped, not a vehicle).
  c73: `CLEAR_PED_TASKS_IMMEDIATELY` + events blocked + hands up on a ped beating the player: combat and melee
  false and hands-up running 0.3 s later, for the 15 s watched.
- Fix (DLL e65e0062, 29 unit tests): the order uses the immediate clear; "hands up" means the task runs (status
  1, not 0); nobody is cuffed while shooting or in melee; a suspect in melee while cuffed is ordered again, at
  most once a second.
- npc17 c75 (DLL e65e0062), first attack: car at 15.5 m/s -> halt -> 0.0, order 16:23:33.0, cuffs 16:23:34.6 with
  hands-up running and no melee, the player untouched in cuffs, released 16:23:54.7. Second attack 2 s later (the
  player at 65 hp, kept above 50 by the test): case 16:23:56.7, "no officer near", units called 16:24:04, the
  test's own clear stopped the attacker at 16:24:00; case `Cold` after 127 s. From the roster of 16:23:55.19 on,
  the three officers of the first call are `combat WITH-THE-PLAYER` (95 roster rows to 16:29:11), 8 to 16 m from
  the player, not moving, firearm flag false, the player's wanted level 0 and health untouched. Being in combat
  with someone else than the suspect, none was picked for the second case.
- npc17 c76: `CLEAR_PED_TASKS` on one of them, `CLEAR_PED_TASKS_IMMEDIATELY` on another, the third left alone:
  all three still in combat with the player 40 s later, same places. Not a task; not understood. No such row in
  npc12, npc13, npc14 or npc16 (same kind of scenes). c49 had two officers shown `combat` 9 s after the release.
- Units calls, all sessions (21): an officer on the scene 41 to 59 s later 13 times (12:44:44, 13:05:48, 13:27:19,
  13:33:02, 13:46:47, 14:26:53, 14:56:45, 15:17:50, 15:27:33, 15:40:35, 15:48:42, 16:08:14, 16:22:26); nobody in
  2 minutes once (13:14:23); not to be judged 7 times (14:31:16, 14:38:31, 14:44:52, 14:47:43: the player died or
  was moved; 15:18:50, 15:41:20, 16:24:04: units of an earlier call arriving or there).
- Not built, found today: officers do not draw for an armed suspect who has stopped; a single shot is read as
  `Armed`, not `Shooting`; officers shown in combat with the player are lost to new cases.
- npc18 (player-like, DLL e65e0062) was cut a minute after the world loaded by a power outage (Windows event 41 at
  17:25, the game's reads failing with 0x800701b1 at 16:32:03): nothing to read from it.
- npc19 (the same, 17:29 to 17:45, 12 minutes in the world): no fight broke out, no case, no fault line, the game
  closed normally; a scan cost 0.35 ms on average (worst 0.8 ms), twice a second. So with the final DLL the arrest
  chain was seen in one development run (c75, first attack), not yet in a run set up like a player's.
- npc20 c78 (DLL e65e0062, development): the chain again (units called 17:53:00, car 11.2 -> 0.0 m/s, order
  17:54:17.4, cuffs 17:54:19.0 with hands-up running and no melee, released 17:54:39), then the test's own steps
  one at a time, 35 s each: nothing; the player's health written 130 -> 65; a gang ped made 4 m from the player
  with no task. Thirteen rosters from 17:54:48 to 17:56:50: no officer in combat at any of them. So none of those
  steps alone brings the "in combat with the player" state of c75; it was seen in 1 run of 3 with the flag logged
  after a release (c66 no, c75 yes, c78 no). Units calls: 22, an officer on the scene 14 times (this one 54 s).
- The 16:19 note to the user ("cause found") was wrong as worded: c72's bug (beaten in cuffs, dead 6 s after the
  cuffs) is not c49 (dead 37 s after the cuffs, the attacker 28 m away). Retracted at 17:48.

## Launcher and install (2026-12-18 evening)

- [x] Rows in the player's launcher (French, v074 8957d260 + patch `E:\larp\patches\l74-streetlaw-launcher-2026-12-18.patch`,
  worktree `E:\larp\wt-l74` branch `l74sl`, uncommitted): the mod's switch (`enabled`), help when attacked
  (`protect_player`), street fights (`incidents`), a chip. Driven on a scratch copy with `E:\larp\tools\launcher-rows.ps1`:
  each switch writes its one line, the two parts grey while the mod is off.
- [x] The same rows in the ReCity launcher (`tools/launcher`, branch v077, uncommitted): a "Mods" card in Settings,
  `Ini.Set` given its section. Built and driven on a scratch copy (ReCity.exe). In no release.
- [x] npc21 (player's layout: DLL and ini in `<root>\mods` beside the weather mod, no ViceHook, `enabled = 0`):
  "enabled = 0 in StreetLaw.ini: nothing to do", world reached, 0 ERROR, weather mod running.
- [x] npc22 c80 (`<root>\mods`, development, `protect_player = 0`): a gang ped beat the player for 81 s (the test
  healed it; lowest read 110 hp), two officers in the street, "1 fighting; 0 cases open, closed: none" at every
  10 s line, the attacker never ordered or cuffed, wanted 0. Logs `E:\larp\runs\npc22.*`.
- [x] Installed 18:21 in `E:\larp\jeu`: `mods\StreetLaw.dll` e65e0062, `mods\StreetLaw.ini` = shipped file with
  `protect_player = 0`, `LarpLauncher.exe` 98eff23f (was 7860e0fe). Backup `E:\larp\jeu-sauvegarde-2026-12-18-streetlaw`,
  entry at the top of `E:\larp\jeu\VERSION.txt`. The installed launcher read back: mod On, help Off, fights On,
  no file changed.
- [x] npc23 (18:26 to 18:35, the installed ini byte for byte, `<root>\mods`, no ViceHook, 7 min in the world):
  street fight 18:31:27 not taken up; street fight 18:33:35, case 18:33:36 (Brawl), witness call, units called
  18:33:43, officer out of its car 18:34:37 (54 s), order 18:34:49.0, cuffs 18:34:50.6; the run's time was up
  20 s later (release not seen). 0 ERROR, weather mod running, a scan 0.43 ms (worst 1.8 ms). First chain with
  the final DLL in a run set up like a player's. Units calls: 23, an officer on the scene 15 times.
- [ ] Not done: a start from the player's own folder (its data and settings: frame generation, Frame Warp).
- Found: the ReCity launcher (v077) lost the weather mod's rows of the player's launcher (8957d260 is not an
  ancestor of v077), and the release ships `VarIableWeather.dll` beside a "Weather fix" switch with nothing that
  keeps the two apart.
- Test bed left as for npc23: the mods in `E:\larp\jeu-npc\mods` with the installed ini, ViceHook, ViceMenu and
  `scripts` in `larp\mods-off` (`cmd.txt` parked on `c81idle`). For a development run move them back to
  `larp\mods` and set `dev = 1`, `scripted_peds = 1`.
