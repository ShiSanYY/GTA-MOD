"""Read-only Xbox 1.0.2.1 winter resource checks. Outputs JSON to stdout."""
import argparse
import hashlib
import json
import re
import struct
import xml.etree.ElementTree as ET
import zlib
from pathlib import Path
from runpy import run_path

# Plain zlib entries from the local OpenRAGE common-list/data-list metadata.
# (archive index, byte offset, stored size, expanded size)
COMMON = {
    "tracks": (46, 495616, 2416, 36522),
    "shaders": (78, 6619136, 7056, 43791),
    "weather": (144, 2125824, 9840, 212258),
    "effects": (185, 6610944, 4544, 24285),
    "mounts": (211, 1216512, 1344, 9399),
    "modifiers": (244, 3588096, 6752, 133038),
    "modules": (269, 3596288, 15120, 150715),
    "grid": (296, 1237568, 240, 409),
    "mission": (347, 3493888, 46928, 681242),
    "procedural": (381, 2187264, 1408, 20701),
}
DATA = {"weatherlists": (97, 481492992, 13392, 41928),
        "weatherremaptable": (179, 481518144, 496, 808)}
# Coverage candidate from Kerosene src/weather.cpp. The controls were read
# independently from diffuseMap / normalMap in the local weatherparticles export.
COVERAGE = 0xD90A0D368B5154D6
CONTROLS = [0x680751C88A0F84BA, 0x94746D345040E76B, 0xADE7E1C978EBCB5A,
            0x8E2FBB27E7C4CE34, 0xC6A806F2B34104D1, 0x75F33AD5F3E201C5]
SNOW = ("SNOW", "SNOWLIGHT", "SNOWCLEARING", "BLIZZARD", "AM_Snow", "HAIL", "AM_Hail")


def read_plain(path, record):
    index, offset, size, expected = record
    with path.open("rb") as stream:
        stream.seek(offset)
        data = stream.read(size)
    result = bytearray()
    while data:
        part = zlib.decompressobj()
        result.extend(part.decompress(data, expected + 1 - len(result)))
        if not part.eof or len(result) > expected:
            raise ValueError(f"Invalid chunk in {path} #{index}")
        data = part.unused_data.lstrip(b"\0")
    if len(result) != expected:
        raise ValueError(f"Unexpected size in {path} #{index}")
    return bytes(result)


def texture_keys(path):
    with path.open("rb") as stream:
        header = stream.read(1024 * 1024)
        pos = header.find(b"ETPF")
        if not header.startswith(b"RDS5") or pos < 0:
            raise ValueError(f"Missing texture table in {path}")
        count = struct.unpack_from("<I", header, pos + 8)[0]
        if not 0 < count <= 1000000:
            raise ValueError(f"Unexpected texture count in {path}")
        stream.seek(pos + 16 + 16 * count)
        keys = struct.unpack(f"<{count}Q", stream.read(8 * count))
    if any(a > b for a, b in zip(keys, keys[1:])):
        raise ValueError(f"Unsorted texture keys in {path}")
    return keys


def textures(root):
    seen, matches, counts = set(), [], {}
    for file in sorted(root.rglob("*.ttpf")):
        name = file.relative_to(root).as_posix()
        keys = texture_keys(file)
        counts[name] = len(keys)
        seen.update(keys)
        if COVERAGE in keys:
            matches.append(name)
    if not counts:
        raise ValueError(f"No texture packs in {root}")
    return dict(packs=len(counts), entries=sum(counts.values()), unique=len(seen),
                target=f"{COVERAGE:016X}", hits=matches,
                positive_controls={f"{k:016X}": k in seen for k in CONTROLS},
                per_pack=counts)


def weather(common):
    xml = ET.fromstring(common["weather"])
    types = {e.findtext("Name").upper(): e for e in xml.find("WeatherTypes")}
    data = xml.find("WeatherTypeDatas")
    redirects = {e.findtext("From"): e.findtext("To") for e in xml.find("WeatherTypeIndirectionList")}
    grid = ET.fromstring(common["grid"])
    missions = [e for name, e in types.items() if name.startswith("AM_MISSION_")]
    return dict(
        type_count=len(types), data_count=len(data),
        selected_types={n: n.upper() in types for n in SNOW},
        snow_data={e.findtext("Name"): {field: e.find(field).get("value")
                   for field in ("Snow", "Rain", "SnowFillRate", "IsBlizzard")}
                   for e in data if float(e.find("Snow").get("value")) > 0},
        blizzards=[e.findtext("Name") for e in data if e.find("IsBlizzard").get("value") == "true"],
        missing_redirects={k: v for k, v in redirects.items() if v.upper() not in types},
        precipitation=[e.text for e in xml.find("ModPrecipitationList")],
        mission_count=len(missions),
        mission_precipitation=sorted({e.findtext("ModPrecipitation") for e in missions}),
        fog={n: {tag: types[n.upper()].findtext(tag) for tag in ("ModAtmosphere", "ModPrecipitation")}
             for n in ("AM_Fog_W", "AM_VeryFoggy_W")},
        grid={e.tag: e.text or e.attrib for e in grid},
        markers={token: token.encode().lower() in common[src].lower() for src, token in (
            ("tracks", "DEFORM_SNOW"), ("tracks", "kSnowTracksVehicle"),
            ("tracks", "kSnowTracksBiped"), ("shaders", "terrain_uber_4lyr_snow_dm_hbb.sps"),
            ("effects", "fallen_snow.fx"), ("mounts", "FALLEN_SNOW_TGS_INFO_FILE"),
            ("modifiers", "W_MOD_misc_Hail"), ("procedural", "MOUNTAIN_SUMMIT_SNOWY"))},
        named_snow_modifiers={src: re.findall(r'name="([^"]*(?:snow|blizzard)[^"]*)"',
                              common[src].decode("utf-8"), re.I)
                              for src in ("modules", "modifiers", "mission")})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock", type=Path)
    parser.add_argument("live", type=Path)
    parser.add_argument("--lists", type=Path, help="optional directory of previously exported top-*.json indexes")
    args = parser.parse_args()
    report = {}
    name_hash = run_path(str(Path(__file__).resolve().parents[3] / "build_mod.py"))["name_hash"]
    for role, root in (("stock", args.stock), ("live", args.live)):
        digest = hashlib.sha256((root / "common.rpf").read_bytes()).hexdigest()
        if digest != "31dc6aa5394dd8cd3c83b90c9661f37325f22851cc6d5d7150e11041c7618ced":
            raise ValueError(f"Different common.rpf in {root}. Refresh layout before reusing this audit.")
        common = {k: read_plain(root / "common.rpf", v) for k, v in COMMON.items()}
        data = {k: read_plain(root / "data.rpf", v) for k, v in DATA.items()}
        report[role] = dict(common_sha256=digest, weather=weather(common),
                            data_sha256={k: hashlib.sha256(v).hexdigest() for k, v in data.items()},
                            textures=textures(root))
        # Same non-cryptographic preset identifiers used by the project's weather calendar.
        report[role]["raw_id_counts"] = {
            k: {n: v.count(struct.pack("<I", int(name_hash(n)[5:], 16)))
                for n in (*SNOW, "AM_Fog_W", "AM_VeryFoggy_W")} for k, v in data.items()}
    if args.lists:
        indexes = {}
        for name in ("top-levels.rpf.json", "top-pack-story000-story000.rpf.json", "top-packs.rpf.json"):
            rows = json.loads((args.lists / name).read_text(encoding="utf-8-sig"))
            names = [row["name"] for row in rows if row["name"]]
            indexes[name] = dict(total=len(rows), named=len(names),
                                 matches=[s for s in names if re.search("snow|blizzard|winter|xmas", s, re.I)])
        report["cached_top_level_indexes"] = indexes
    print(json.dumps(report, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
