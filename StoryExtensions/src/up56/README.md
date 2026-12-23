# Gore Limit for larp

A small [larp](https://github.com/larpcity/larp) mod DLL that raises the
per-ped limb-dismemberment limits in **GTA VI 1.0.2.1** at runtime. It works as
a normal mod in `Larp\mods` and does **not** patch `larp.exe` or the game
executable on disk.

[![Build](https://github.com/Jose76Tron/larp-gore-limit/actions/workflows/build.yml/badge.svg)](https://github.com/Jose76Tron/larp-gore-limit/actions/workflows/build.yml)
[![Latest build](https://img.shields.io/github/v/release/Jose76Tron/larp-gore-limit?label=latest%20build)](https://github.com/Jose76Tron/larp-gore-limit/releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

## What it does

The game keeps one dismemberment timestamp per ped and rejects another limb
while a cooldown is running. It also refuses to modify a corpse after a short
window. This DLL waits for the title image to be mapped, verifies every patch
site, and applies the following **in memory**:

- the three per-ped dismemberment cooldown branches (bullet, explosion, type 1);
- the two secondary cooldown branches in the limb validator;
- the four 10-second corpse-window constants.

Result: the same body can lose several limbs instead of stopping after the
first one. The change is applied on every launch, so updating or rebuilding
larp does not remove it. Nothing in the game folder is modified.

## What it does not do

- It does not add models, meshes or missing-limb variants. If the ped model or
  drawable only supports one missing limb, extra cuts may look incomplete or
  produce visual artefacts.
- It does not change `PED::EXPLODE_PED_HEAD` or the headshot behaviour.
- It is not a general damage or ragdoll mod; it only removes the cooldown and
  corpse-window gates.
- It does not work online and is not affiliated with Rockstar Games, Take-Two,
  larp/LarpCity or the authors of other gore patches.

## Requirements

- Windows 10 or 11, x64.
- larp (LarpCity) with its native `mods\` loader.
- GTA VI Xbox Series build **1.0.2.1** running under larp.
- Your own copy of the game.

## Install

1. Download `gore_limit.asi` (and optionally `gore_limit.ini`) from
   [Releases](https://github.com/Jose76Tron/larp-gore-limit/releases/latest).
2. Create `Larp\mods\` if it does not exist.
3. Copy `gore_limit.asi` there. Optionally copy `gore_limit.ini` beside it.
4. Start the game as usual (`series-x.cmd`, `series-s.cmd`, or your launcher).

No environment variable, launcher edit or file backup is needed.

## Verify

Open `Larp\mods\gore_limit.log` after starting the game. It is appended to on
each launch and should contain:

```text
gore_limit: v1.0.0 watcher started
gore_limit: title image 0x... (176 MB) found
gore_limit: 9 sites patched (9 cooldown/window edits)
```

If the log says `... mismatch at +0x...; build not patched`, the game build is
not the verified 1.0.2.1 image and nothing was changed. Open an issue with the
log and your larp version.

Offline check, before launching:

```bat
python tools\verify_sites.py "E:\Games\GTAVI\game_scarlett_master.exe"
```

It prints `OK` or `MISMATCH` for every site and exits non-zero on a mismatch.

## Configuration

`gore_limit.ini` beside the DLL:

```ini
[gore_limit]
; 1 = apply the runtime patch (default), 0 = do nothing.
enabled = 1
; 1 = write gore_limit.log next to the DLL (default), 0 = no log.
log = 1
```

## Uninstall

Delete `gore_limit.asi` from `Larp\mods`. The game executable, save and cache
were never modified.

## Patch sites

All sites are for the Xbox Series **1.0.2.1** title image. The DLL verifies the
original bytes before writing and refuses the whole patch if any site differs.

| RVA | Original | Replacement | Purpose |
| :--- | :--- | :--- | :--- |
| `0x4AEF88E` | `0F 82 26 02 00 00` | six `90` | bullet dismember cooldown (`jb`) |
| `0x4AEFBCC` | `0F 82 8E 00 00 00` | six `90` | type-1 dismember cooldown (`jb`) |
| `0x4AF0044` | `0F 82 15 02 00 00` | six `90` | explosion dismember cooldown (`jb`) |
| `0x4AF0E50` | `77 2D` | `90 90` | secondary cooldown in the limb validator |
| `0x4AF0EB8` | `77 4B` | `90 90` | second secondary cooldown |
| `0x4AF0F3A` | `10 27 00 00` | `FF FF FF 7F` | corpse window (10000 ms → max) |
| `0x4AF0F7A` | `10 27 00 00` | `FF FF FF 7F` | corpse window |
| `0x4AF0FA9` | `10 27 00 00` | `FF FF FF 7F` | corpse window |
| `0x4AF0FCD` | `10 27 00 00` | `FF FF FF 7F` | corpse window |

## Build

Requirements: Visual Studio 2022 (MSVC x64) or Build Tools.

From an **x64 Native Tools Command Prompt for VS 2022**:

```bat
build.bat
```

Or directly:

```bat
cl /nologo /LD /std:c++20 /O2 /GS- /W4 /MT src\gore_limit.cpp /Fe:gore_limit.asi
```

The output is `gore_limit.asi`. Copy it to `Larp\mods\`.

GitHub Actions builds every push and publishes the latest `main` build as the
`latest` release. Tags `v*` publish a versioned release with `SHA256SUMS.txt`,
so you do not need a compiler to use it.

## How it works

- `DllMain` (`DLL_PROCESS_ATTACH`) resolves the DLL folder and reads the
  optional `gore_limit.ini`.
- A watcher thread enumerates loaded modules and finds the mapped title image
  (`larp-image-*.dll`, 176 MB class).
- All nine sites are checked against their exact original bytes. One mismatch
  aborts the patch; the log names the failing site.
- Matching sites are made writable, replaced, the instruction cache is flushed,
  and the original page protection is restored.
- The DLL uses only `kernel32`. It has no network code, no telemetry, and reads
  or writes only its own `gore_limit.ini` and `gore_limit.log`.

## Compatibility

- Tested with larp 1.3.1 x64 source builds on Windows 11.
- The patch is in-memory only, so it is independent of the larp package version
  and of `larp.exe` rebuilds.
- The nine sites are specific to the Xbox Series 1.0.2.1 title image. A newer
  game build will fail closed at the signature check instead of guessing.
- If larp's mods loader is not used, the DLL is simply not loaded.

## Disclaimer

This project contains no game files, assets or code from the game or from
larp. Use it only with content you are entitled to use. It is not affiliated
with Rockstar Games, Take-Two Interactive, larp/LarpCity or the authors of other
gore patches. Modding can crash the game or corrupt a save; back up your save
before testing.

## Credits

- [larp / LarpCity](https://github.com/larpcity/larp) for the compatibility
  layer and its mods loader.
- The public VI-Patch notes that document the corpse-window concept; this
  project contains no code from it. All offsets here were verified on the Xbox
  Series 1.0.2.1 image.

## License

[MIT](LICENSE)

---

## Español: inicio rápido

DLL para larp que sube el límite de desmembrado por ped en GTA VI 1.0.2.1.
Parchea en memoria los cooldowns y la ventana de cadáver; no modifica
`larp.exe` ni el ejecutable del juego, así que sobrevive a rebuilds y
actualizaciones de larp.

1. Copia `gore_limit.asi` (y opcionalmente `gore_limit.ini`) a `Larp\mods\`.
2. Arranca el juego normal.
3. Comprueba `Larp\mods\gore_limit.log`: debe decir `9 sites patched`.

Si el modelo del ped no soporta varias extremidades ausentes, pueden aparecer
huecos o glitches visuales. Haz copia de tu save antes de probar.

Comprobación offline:

```bat
python tools\verify_sites.py "E:\Games\GTAVI\game_scarlett_master.exe"
```
