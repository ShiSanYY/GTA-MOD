# SPDX-License-Identifier: GPL-3.0-or-later
"""Regenerate only the optional vehicle table, using this build's OpenRage handler list."""
from pathlib import Path
import csv
from inspect_local import pe

project = Path(__file__).resolve().parents[1]
table = project.parent / "_tools/openrage-0.2.0-windows-x64/gta6_script_names/handlers.tsv"
with table.open(encoding="utf-8-sig") as stream:
    rows = {int(r["rva"], 16): r for r in csv.DictReader(stream, delimiter="\t")}
calls = dict(
    CAR_MODEL=0x3c0a460, MODEL_IS_CAR=0x4a89840, WANTED=0x3e885a0, ARREST=0x3e8bb00,
    SAVE_BUSY=0x44600c0, PLAYER_SWITCH=0x445fe00, CAR_CUT=0x4bf56c0, CAR_CINEMATIC=0x3cd3d20,
    AUTO_DRIVE=0x4503260, CAR_RUNNING=0x4a839c0, CAR_ENGINE=0x4a93160,
    FADED_IN=0x3cd48c0, FADED_OUT=0x3cd4910, FADING_IN=0x3cd4960,
    SLEEP_OUT=0x3cd38f0, SLEEP_IN=0x3cd6350, BUSY_SPINNER=0x44c0070,
    ADVANCE_TO_HMS=0x3ccd7e0, SLEEP_LABEL=0x37589b0,
    SLEEP_CONTROLS=0x4bc6130, CONTROLS_EXIST=0x4bc9720, RELEASE_CONTROLS=0x4bc9180,
    SLEEP_GROUP=0x4504dd0, GROUP_VALID=0x4502ee0, GROUP_FREE=0x450a780,
    ADD_CHOICE=0x44fbfc0, GRANT_CHOICE=0x4502530, CHOICE_TEXT=0x45077b0,
    CHOICE_BY_NAME=0x4500eb0, CHOICE_DONE=0x44ff740,
    LABEL_EMPTY=0x3758a20, GROUP_FLAG=0x44fbf20, CHOICE_READY=0x4502fa0,
    CHOICE_DISABLED=0x4502e80, MENU_PRESSED=0x4bcf600, MENU_EDGE=0x4bcf540)
lines = ["// Optional Xbox 1.0.2.1 bindings. See dev/sleep_bindings.py."]
for name, addr in calls.items():
    r = rows[addr]
    h = int(r["hash"], 16)
    off = pe.get_data(addr, 1024).index(h.to_bytes(8, "little"))
    lines.append(f"N({name}, {addr:#010x}, {h:#018x}ULL, {r['arg_cells']}, {r['return_cells']}, {off})")
(project/"src/sleep_natives.inc").write_text("\n".join(lines)+"\n",encoding="ascii")
