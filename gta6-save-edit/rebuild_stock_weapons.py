"""Rebuild the backed-up story autosave with only Jason's four stock guns."""

from datetime import datetime
from pathlib import Path
import hashlib
import os
import shutil
import subprocess
import sys
from collections import Counter

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "save-garage-main" / "engine"))

import featurelib
import guns
import items
import money
import weaponunlocks
import xboxsave


ORIGINAL = ROOT / "backup-20261210-003445"
LIVE = Path.home() / "Downloads" / "larp-v1.3.0-正式版-release-windows-FULL" / "Larp" / "data"
OWNER = "jason"
VERIFIED_GUN = "63701876"
OTHER_GUNS = ["29eb8ae0", "a96d4140", "8a47693c"]
TARGET_GUNS = {int(key, 16) for key in [VERIFIED_GUN, *OTHER_GUNS]}


def autosave(root):
    matches = [p for p in root.rglob("0") if p.parent.parent.name.startswith("SARC0015~")]
    if len(matches) != 1:
        raise RuntimeError(f"Expected one autosave under {root}, got {len(matches)}")
    return matches[0]


def prepare():
    key_source = (ROOT / "key-source.txt").read_bytes()
    assert hashlib.sha256(key_source).hexdigest() == xboxsave.KEYS_SOURCE_SHA256
    keys = xboxsave.parse_keys(key_source)
    original_slot = autosave(ORIGINAL)
    original, original_header = xboxsave.decode(original_slot.read_bytes(), keys)
    assert original_header.slot == "SARC0015" and guns._active_character(original) == OWNER

    # The editor normally also repairs unrelated ownership flags. The caller
    # wants four standard guns only, so leave all unlock-list flags as recorded.
    repair_unlocks = weaponunlocks.after_edit
    try:
        weaponunlocks.after_edit = lambda data: (data, [])
        edited, _ = guns.apply(original, {
            OWNER: [VERIFIED_GUN],
            "experimental": {OWNER: OTHER_GUNS},
        })
    finally:
        weaponunlocks.after_edit = repair_unlocks

    old_save = featurelib.Save(original)
    new_save = featurelib.Save(edited)
    assert weaponunlocks._lists(old_save) == weaponunlocks._lists(new_save)
    _, old_inventories = guns._inventories(old_save.text(money.SEC_INV))
    _, new_inventories = guns._inventories(new_save.text(money.SEC_INV))
    assert old_inventories[0] == new_inventories[0] and old_inventories[2:] == new_inventories[2:]
    assert money.scan(original)["items"] == money.scan(edited)["items"]

    old_weapons = guns.held_weapons(original)
    new_weapons = guns.held_weapons(edited)
    guns.check_kept(old_weapons, new_weapons)
    added = {guid: row for guid, row in new_weapons[OWNER].items() if guid not in old_weapons[OWNER]}
    gun_rows = {guid: row for guid, row in added.items() if row[0] == 3}
    assert Counter(row[1] for row in gun_rows.values()) == Counter(TARGET_GUNS)
    remaining = set(added) - set(gun_rows)
    for guid, (_, model, _, _, _, equipped) in gun_rows.items():
        assert not equipped
        kit_rows = [(key, row) for key, row in added.items() if row[3] == guid]
        assert len(kit_rows) == 1
        kit_guid, kit = kit_rows[0]
        assert kit[0] == 1 and kit[5]
        remaining.remove(kit_guid)
        factory_parts = [(key, row) for key, row in added.items() if row[3] == kit_guid]
        assert all(row[0] == 1 and row[5] for _, row in factory_parts)
        for key, _ in factory_parts:
            remaining.remove(key)
        print(f"{items.ITEMS[model]['t']}: one stock kit, {len(factory_parts)} factory parts")
    assert not remaining

    encoded = xboxsave.encode(edited, original_slot.read_bytes(), keys)
    unpacked, new_header = xboxsave.decode(encoded, keys)
    assert unpacked == edited
    assert (new_header.slot, new_header.time, new_header.title, new_header.percent) == (
        original_header.slot, original_header.time, original_header.title, original_header.percent,
    )
    return encoded, xboxsave.save_game_header(encoded), keys


def ensure_game_closed():
    result = subprocess.run(
        ["tasklist.exe", "/FI", "IMAGENAME eq larp.exe", "/FO", "CSV", "/NH"],
        check=True, capture_output=True,
    )
    if b'"larp.exe"' in result.stdout.lower():
        raise RuntimeError("Close Larp before the autosave is installed.")


def install(data, header, keys, *, expected_base=None, backup_label="stock-rebuild",
            slot_path=None, backup_dir=None):
    ensure_game_closed()
    live_slot = autosave(LIVE) if slot_path is None else slot_path
    backup = backup_dir
    if backup is None:
        backup = ROOT / (f"backup-before-{backup_label}-" + datetime.now().strftime("%Y%m%d-%H%M%S"))
        shutil.copytree(LIVE, backup)
    recovery_slot = backup / live_slot.relative_to(LIVE)
    before = {name: recovery_slot.with_name(name).read_bytes() for name in ("0", "1", "manifest")}
    ensure_game_closed()
    versions = [file for file in live_slot.parent.parent.glob("v*/0") if file.is_file()]
    assert versions == [live_slot]
    assert all(live_slot.with_name(name).read_bytes() == value for name, value in before.items())
    if expected_base is not None and before["0"] != expected_base:
        raise RuntimeError("The live autosave changed after it was read.")
    expected_header = xboxsave.parse_header(before["0"])
    planned_header = xboxsave.parse_header(data)
    assert planned_header.slot == expected_header.slot

    def replace(name, content):
        destination = live_slot.with_name(name)
        staged = destination.with_name(destination.name + ".stock-rebuild.tmp")
        try:
            staged.write_bytes(content)
            os.replace(staged, destination)
        finally:
            staged.unlink(missing_ok=True)

    replaced = []
    try:
        for name, content in (("0", data), ("1", header)):
            replace(name, content)
            replaced.append(name)
        result = live_slot.read_bytes()
        assert result == data
        assert xboxsave.decode(result, keys)[1] == planned_header
        assert live_slot.with_name("1").read_bytes() == xboxsave.save_game_header(result)
        assert live_slot.with_name("manifest").read_bytes() == before["manifest"]
    except BaseException:
        for name in replaced:
            replace(name, before[name])
        raise
    print(f"Updated {expected_header.slot}: {live_slot.parent}")
    print(f"Backup of the previous data: {backup}")
    print(f"Verified SHA-256: {hashlib.sha256(data).hexdigest()}")
    return backup


if __name__ == "__main__":
    payload, xbox_header, save_keys = prepare()
    if "--install" in sys.argv:
        install(payload, xbox_header, save_keys)
