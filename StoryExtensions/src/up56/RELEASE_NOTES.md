# Gore Limit for larp v1.0.0

A larp mod DLL that raises the per-ped limb-dismemberment limits in GTA VI
1.0.2.1 at runtime. It does not patch `larp.exe` or the game executable on
disk, so it survives larp updates and rebuilds.

## What it changes

- Removes the three per-ped dismemberment cooldowns (bullet, explosion, type 1).
- Removes the two secondary cooldowns in the limb validator.
- Removes the 10-second corpse window, so older bodies can still be cut.

Result: the same body can lose several limbs instead of stopping after the
first one.

## Install

1. Copy `gore_limit.asi` and `gore_limit.ini` to `<Larp>\mods\`.
2. Start the game normally (`series-x.cmd` / `series-s.cmd`).
3. Check `<Larp>\mods\gore_limit.log`; it must contain:

```text
gore_limit: v1.0.0 watcher started
gore_limit: title image 0x... (176 MB) found
gore_limit: 9 sites patched (9 cooldown/window edits)
```

## Notes

- Only the Xbox Series 1.0.2.1 title image is supported. Each site is verified
  before writing; an unknown build fails closed and leaves the game untouched.
- The ped model may not support several missing limbs; visual artefacts are
  possible. Back up your save before testing.
- `SHA256SUMS.txt` in the release contains the exact hash of the shipped
  `gore_limit.asi`.

## Checksums

See `SHA256SUMS.txt` in this release.

Source, build instructions and CI:
https://github.com/Jose76Tron/larp-gore-limit
