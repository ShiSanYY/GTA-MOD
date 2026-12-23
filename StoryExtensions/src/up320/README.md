<p align="center">
  <img src=".github/helpme-title.svg" alt="Help Me!" width="100%">
</p>

<p align="center">
  <b>Call 911 from the phone in GTA VI, and the police, the fire department or an ambulance come to you.</b>
</p>

<p align="center">
  <a href="https://github.com/keiranross/HelpMe/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/keiranross/HelpMe?style=flat-square&color=2b3240&label=release"></a>
  <img alt="GTA VI 1.0.2.1" src="https://img.shields.io/badge/GTA%20VI-1.0.2.1-E81B2C?style=flat-square">
  <img alt="Built for VISE" src="https://img.shields.io/badge/built%20for-VISE-2160F0?style=flat-square">
  <img alt="One Luau script" src="https://img.shields.io/badge/Luau-one%20script-2b3240?style=flat-square">
  <img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-2b3240?style=flat-square">
</p>

---

A **911** app sits on your phone's home screen. Open it and an operator
answers: pick **Police**, **Fire** or **Ambulance** on the phone's own screen.
A unit drives to you with its lights and siren on, its crew gets out, and they
deal with whatever is going on around you. When there's nothing left to do,
they leave.

A **Tow Truck** contact in Contacts sends a tow truck for your car, or for
the nearest wreck.

It's a single Luau script for [VISE](https://github.com/letilav0/VISE), with
the operator's voice and the phone sounds in a folder next to it.

## Install

You need GTA VI **1.0.2.1** on PC and
[VISE](https://github.com/letilav0/VISE) **v0.9.0** or newer.

1. Install VISE into your game folder by following its README.
2. Download the latest `HelpMe-*.zip` from the
   [latest release](https://github.com/keiranross/HelpMe/releases/latest)
   and unzip it into the `scripts` folder VISE loads Luau scripts from, so
   that `helpme.luau` and the `helpme` folder sit side by side.
3. Start the game, or carry on playing: VISE loads the script at once.

To take it out again, delete `helpme.luau` and the `helpme` folder.

## Making a call

1. Open the **911** app on your phone's home screen. You hear it ring and the
   operator picks up.
2. Choose **Police**, **Fire** or **Ambulance**. The operator tells you help is
   on the way.
3. The line under **911** keeps you posted: on the way, on scene, what the crew
   is doing, and when they leave.

The unit starts on a road out of sight and drives to you Code 3. Out of town
it takes longer to set off: at once in Vice City, Vice Beach and Vice-Dale,
about 15 seconds in the towns, and about 40 seconds out in the countryside
(the line under **911** counts it down). You can call the same service again
60 seconds after your last call, even if the first unit is still out: a
second unit comes, and the first one finishes its job.

## Who comes

- **Police**: the police of the area you're in, in their own cars and
  uniforms: Vice City, Vice Beach, Key Lento, Ambrosia, the sheriffs and so on.
  They go after anyone attacking or shooting at you or at them, and the
  attackers turn on the officers. They never come after you. Under heavy fire
  (several shooters, an officer down, or a fight that drags on) they radio for
  **backup**, and if it gets worse, for **SWAT**: an armoured van with four
  officers.
- **Fire**: the area's firefighters in their fire engine. They walk up to each
  fire around you (burning cars and people too) and hose it down until it's
  out.
- **Ambulance**: EMTs, who treat you first if you're hurt, then anyone hurt
  nearby. They kneel by each patient and keep them from getting worse while
  they work; people who are down are revived, the dead are pronounced dead.

If there's nothing to deal with, they look around and leave after a short
while. They also leave once it's quiet, if you go far away, or after four
minutes.

## Calling a tow truck

Open **Contacts** and call **Tow Truck**. A tow truck comes for your car (the
last one you drove, if it's near) or, if it isn't, for the nearest wreck. It
pulls up in front of the car, the driver hooks it up, and the car is towed
away to the impound lot. Get out of the car first: the truck waits a minute
for you. The game's tow hook picks the car up; for the drive the car is
carried fixed behind the truck, so it can't drop off on the way. If the hook
won't take the car at all, it goes straight on behind the truck.

## Settings

The settings are at the top of `helpme.luau`. Change one and save the file:
VISE reloads the script at once.

- `response_by_area`: units take longer to come out of town (`false`: they
  all set off at once).
- `delay_city_s`, `delay_town_s`, `delay_rural_s`: how long, in seconds
  (0, 15 and 40).
- `medics_kneel`: medics kneel by the people they treat.
- `firefighters_hose`: firefighters walk up to each fire and hose it down
  (`false`: the fires near you just go out once they're there).
- `firetruck_cannon`: the fire engine's driver stays in the truck and aims its
  water cannon at the fire while his partner hoses it (`false`: both hose on
  foot).
- `tow_truck`: the Tow Truck contact.
- `tow_fixed_fallback`: the car is carried fixed behind the truck for the
  drive, and when the hook won't take it (`false`: the hook only; if it won't
  take the car, the truck leaves without it).

## In `vise.log`

Lines start with `helpme: `: each call, the unit that was sent and where it
came from, what kind of place you called from and how long it took to set
off, when it arrived, what the crew did (threats, backup, SWAT, fires,
patients, the tow), and when and why it left.

## Credits

The operator's voice is [Piper](https://github.com/rhasspy/piper)'s *kristin*
voice, trained on public-domain recordings from [LibriVox](https://librivox.org).

## License

Help Me! is free software under the [GNU General Public License v3.0](LICENSE).
