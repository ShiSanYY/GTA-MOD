"""Build the VODKA data mod from locally extracted GTA VI 1.0.2.1 metadata."""

import argparse
from collections import Counter
from pathlib import Path
from random import Random
import re
import struct
import subprocess
import xml.etree.ElementTree as ET


SEASONS = {
    "hash_3EAC282A": ("Winter", "_W"),
    "hash_6A4FDBC9": ("Spring", "_Sp"),
    "hash_91F6D955": ("Summer", "_Su"),
    "hash_6C51F409": ("Autumn", "_Au"),
}
DAYS_PER_TEN = {"dry": 3, "rain": 5, "storm": 2}
PRESETS = {
    "dry": ("AM_Sunny", "AM_Scattered_Clouds", "AM_Overcast_Bright"),
    "rain": ("AM_Shower", "AM_HeavyRain", "AM_Thunder_Storm"),
    "storm": ("AM_Tropical_Storm",),
}
DAY_REFERENCES = "hash_6678A517/Item"
DISPLAY_GROUPS = {
    "dry": {"Clear", "Sunny", "ScatteredClouds", "Clouds", "Overcast"},
    "rain": {"Rain", "Shower", "HeavyRain", "Thunder", "ThunderLightning", "Thunderstorm"},
    "storm": {"TropicalStorm"},
}


def name_hash(name):
    h = 0
    for c in name.lower().encode("ascii"):
        h = (h + c) & 0xFFFFFFFF
        h = ((h << 10) + h) & 0xFFFFFFFF
        h ^= h >> 6
    h = ((h << 3) + h) & 0xFFFFFFFF
    h ^= h >> 11
    h = ((h << 15) + h) & 0xFFFFFFFF
    return f"hash_{h:08X}"


def day_quota(length):
    quotas = {group: length * share // 10 for group, share in DAYS_PER_TEN.items()}
    remainder = sorted(DAYS_PER_TEN, key=lambda group: -(length * DAYS_PER_TEN[group] % 10))
    for group in remainder[:length - sum(quotas.values())]:
        quotas[group] += 1
    return quotas


def order_days(quotas, random, previous):
    days = [group for group in ("dry", "rain") for _ in range(quotas[group])]
    random.shuffle(days)
    gaps = range(previous == "storm", len(days) + 1)
    storm_days = random.sample(gaps, quotas["storm"])
    for position in sorted(storm_days, reverse=True):
        days.insert(position, "storm")
    return days


def weather_plan(weather_defs, schedule):
    types = {
        item.findtext("Name"): item.findtext("WeatherAppDataName")
        for item in weather_defs.findall("WeatherTypes/Item")
    }
    categories = {
        name_hash(name): category
        for name, description in types.items()
        for category, descriptions in DISPLAY_GROUPS.items()
        if description in descriptions
    }
    days = {entry.findtext("Name"): entry for entry in schedule.findall("DayList/Item")}
    for season in schedule.findall("SeasonList/Item"):
        season_label, suffix = SEASONS[season.findtext("Name")]
        cycles = season.findall("CycleList/Item")
        references = [ref for cycle in cycles for ref in cycle.findall(DAY_REFERENCES)]
        names = list(dict.fromkeys(ref.text for ref in references))
        available = [
            name for name in names
            if not days[name].findall("ModList/Item")
            and days[name].findtext("Name").startswith(season_label.upper() + " ")
        ]
        if len(available) < sum(map(len, PRESETS.values())) or len(cycles) != 2:
            raise ValueError(f"Unsupported layout for {season_label}")
        options = {group: [] for group in PRESETS}
        for group, presets in PRESETS.items():
            for base in presets:
                weather = name_hash(base + suffix if base + suffix in types else base)
                if categories[weather] != group:
                    raise ValueError(f"Weather preset changed category: {base}")
                name = max(available, key=lambda candidate: sum(
                    entry.text == weather for entry in days[candidate].findall("hash_1B65493E/Item")
                ))
                available.remove(name)
                options[group].append(name)
                day = days[name]
                legacy = day.findall("WeatherTypeList/Item")
                actual = day.findall("hash_1B65493E/Item")
                durations = day.findall("Durations/Item")
                if not actual or len(legacy) != len(actual) or (len(actual) > 1 and len(actual) != len(durations)):
                    raise ValueError(f"Inconsistent weather arrays for {name}")
                for entry in legacy + actual:
                    entry.text = weather

        previous = None
        rng = Random(season_label)
        for cycle in cycles:
            refs = cycle.findall(DAY_REFERENCES)
            for start in range(0, len(refs), 10):
                block = refs[start:start + 10]
                groups = order_days(day_quota(len(block)), rng, previous)
                for ref, group in zip(block, groups):
                    ref.text = rng.choice(options[group])
                previous = groups[-1]
    return categories


def verify_weather(schedule, categories):
    days = {item.findtext("Name"): item for item in schedule.findall("DayList/Item")}
    seasons = schedule.findall("SeasonList/Item")
    if set(s.findtext("Name") for s in seasons) != set(SEASONS) or len(seasons) != 4:
        raise ValueError("The four original seasons did not survive the build")
    cycle_counts = []
    for season in seasons:
        label = SEASONS[season.findtext("Name")][0]
        for cycle in season.findall("CycleList/Item"):
            refs = cycle.findall(DAY_REFERENCES)
            groups = []
            for ref in refs:
                day = days[ref.text]
                legacy = [e.text for e in day.findall("WeatherTypeList/Item")]
                types = [e.text for e in day.findall("hash_1B65493E/Item")]
                hours = [float(e.attrib["value"]) for e in day.findall("Durations/Item")]
                if legacy != types or len(set(types)) != 1:
                    raise ValueError(f"Weather sources disagree for {ref.text}")
                if (hours or len(types) != 1) and (
                    len(types) != len(hours) or min(hours, default=0) <= 0 or abs(sum(hours) - 24) > 0.001
                ):
                    raise ValueError(f"Day lengths are inconsistent for {ref.text}")
                groups.append(categories[types[0]])
            for start in range(0, len(groups), 10):
                block = groups[start:start + 10]
                if Counter(block) != Counter(day_quota(len(block))):
                    raise ValueError(f"Wrong day allocation in {label} {cycle.findtext('Name')}")
            if any(a == b == "storm" for a, b in zip(groups, groups[1:])):
                raise ValueError(f"Consecutive tropical storm days in {label}")
            cycle_counts.append(len(refs))
            count = Counter(groups)
            print(f"{label} {cycle.findtext('Name')}: {len(refs)} days, "
                  f"{count['dry']} dry / {count['rain']} rain / {count['storm']} tropical storm")
    if cycle_counts != [55, 54, 52, 52, 54, 57, 54, 52]:
        raise ValueError(f"Weather cycle lengths changed: {cycle_counts}")


def capacity_fields(weapon, weapon_hash):
    definitions = [
        item for item in weapon.findall(".//Item[@type='CWeaponTypeData']")
        if item.findtext("Name") == weapon_hash
    ]
    if len(definitions) != 1:
        raise ValueError(f"Expected one weapon type for {weapon_hash}")
    clips = definitions[0].findall("hash_6D43951C/Item")
    if len(clips) != 1:
        raise ValueError(f"Expected one clip capacity for {weapon_hash}")

    overrides = []
    for attr in weapon.findall(".//Item[@type='hash_32F9BE13']"):
        if attr.findtext("Name") != "hash_DE83B1ED":
            continue
        if (attr.findtext("hash_9624A3B6"), attr.findtext("Operation")) != ("hash_E4DF46D5", "opSet"):
            raise ValueError(f"Unexpected capacity modifier for {weapon_hash}")
        overrides.append(attr.find("hash_F4E53011"))
    return clips[0], overrides


def read_xml(path):
    # The schema occasionally resolves a field hash to a name with an @ sign.
    # Restore those tag names to their numeric form before strict XML parsing.
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"(<\/?)([^<>\s/@]*@[^<>\s/]+)(?=[\s/>])",
                  lambda match: match[1] + name_hash(match[2]), text)
    text = text.replace("<>H9 ", f"<{name_hash('>H9')} ")
    return ET.fromstring(text)


def checksum(data):
    # GTA VI's zppp CHKS frame uses signed bytes and a seeded Jenkins hash.
    end = len(data)
    if data[-20:-8] != b"CHKS\x00\x00\x00\x14" + struct.pack(">I", end) or data[-4:] != b"zppp":
        raise ValueError("Unsupported PSO checksum frame")
    h = 0x3FAC7125
    for byte in data[:-12] + bytes(8) + data[-4:]:
        h = ((h + (byte if byte < 128 else byte - 256)) * 1025) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h * 9) & 0xFFFFFFFF
    return ((h ^ (h >> 11)) * 32769) & 0xFFFFFFFF


def change_weapon(cli, donor, target, scratch, weapon_hash, desired):
    scratch.mkdir(parents=True, exist_ok=True)
    baseline = scratch / (target.name + ".original.xml")
    subprocess.run([cli, "meta", "to-xml", str(donor), str(baseline), "--anyway"], check=True)
    xml = read_xml(baseline)
    clip, overrides = capacity_fields(xml, weapon_hash)
    fields = [clip.find("hash_D1E4788A"), *overrides]
    original = [int(field.attrib["value"]) for field in fields]
    data = bytearray(donor.read_bytes())
    if data[:4] != b"PSIN" or checksum(data) != struct.unpack_from(">I", data, len(data) - 8)[0]:
        raise ValueError(f"Resource did not match its original checksum: {donor}")
    payload = bytes(data[:struct.unpack_from(">I", data, 4)[0]])

    clip_record = struct.pack(
        "<ffIII",
        float(clip.find("hash_B87CF852").attrib["value"]),
        float(clip.find("hash_883D551B").attrib["value"]),
        int(clip.find("hash_4AA6B05C").attrib["value"]),
        original[0],
        int(clip.find("hash_82D85ACC").attrib["value"]),
    )
    bases = [match.start() + 12 for match in re.finditer(re.escape(clip_record), payload)]
    if len(bases) != 1:
        raise ValueError(f"Expected one original ClipInfo record for {weapon_hash}")
    # These are the opSet records for magazine capacity, including extended magazines.
    override_header = struct.pack("<6I", 0xDE83B1ED, 0xE4DF46D5, 0, 0, 0, 0)
    locations = [match.end() for match in re.finditer(re.escape(override_header), payload)]
    if Counter(struct.unpack_from("<I", payload, offset)[0] for offset in locations) != Counter(original[1:]):
        raise ValueError(f"Binary magazine records do not match the parsed component list: {weapon_hash}")
    for offset in bases + locations:
        struct.pack_into("<I", data, offset, desired)
    struct.pack_into(">I", data, len(data) - 8, checksum(data))

    candidate = scratch / (target.name + ".candidate")
    readback = scratch / (target.name + ".verified.xml")
    candidate.write_bytes(data)
    subprocess.run([cli, "meta", "to-xml", str(candidate), str(readback), "--anyway"], check=True)
    for field in fields:
        field.set("value", str(desired))
    if comparable(read_xml(readback)) != comparable(xml):
        raise ValueError(f"Unexpected weapon data changed: {weapon_hash}")
    target.parent.mkdir(parents=True, exist_ok=True)
    candidate.replace(target)
    return original


def compile_pso(cli, xml, donor, target, scratch):
    scratch.mkdir(parents=True, exist_ok=True)
    target.parent.mkdir(parents=True, exist_ok=True)
    xml_file = scratch / (target.name + ".edited.xml")
    readback = scratch / (target.name + ".verified.xml")
    candidate = scratch / (target.name + ".candidate")
    ET.ElementTree(xml).write(xml_file, encoding="UTF-8", xml_declaration=True)
    subprocess.run([cli, "meta", "from-xml", str(xml_file), str(candidate), "--like", str(donor)], check=True)
    if donor.stat().st_size != candidate.stat().st_size:
        raise ValueError(f"Rebuilt resource size does not match its original: {donor}")
    subprocess.run([cli, "meta", "to-xml", str(candidate), str(readback), "--anyway"], check=True)
    tree = read_xml(readback)
    if comparable(tree) != comparable(xml):
        raise ValueError(f"The binary readback differs from the intended values: {target}")
    candidate.replace(target)
    return tree


def comparable(element):
    value = element.get("value")
    attrs = dict(element.attrib)
    if value and "." in value:
        try:
            attrs["value"] = round(float(value), 5)
        except ValueError:
            pass
    return element.tag, (element.text or "").strip(), attrs, list(map(comparable, element))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", type=Path, required=True)
    parser.add_argument("--extracted", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--weapon", nargs=2, action="append", metavar=("WEAPON_TYPE", "CAPACITY"), default=[])
    args = parser.parse_args()
    source, out = args.extracted, args.out
    weather = ET.parse(source / "weatherlists.xml").getroot()
    types = ET.parse(source / "base/data/levels/americas/weather.xml").getroot()
    categories = weather_plan(types, weather)
    verified = compile_pso(
        args.cli, weather, source / "weather-native/data/weatherlists",
        out / "data.rpf" / "data/weatherlists", source / "work",
    )
    verify_weather(verified, categories)

    weapon_dir = source / "weapons-export/weapon_metadata"
    for weapon_name, desired in args.weapon:
        weapon_hash = name_hash(weapon_name)
        files = [
            path for path in weapon_dir.glob("*.xml")
            if f"<Name>{weapon_hash}</Name>" in path.read_text(encoding="utf-8")
        ]
        if len(files) != 1:
            raise ValueError(f"Expected one resource defining {weapon_name}, found {len(files)}")
        path = files[0]
        entry = path.name.split(".")[0]
        donor = next((source / "weapon-native").rglob(entry))
        target = out / "packs.rpf/packs/base/data/weapons/weapon_metadata" / entry
        current = change_weapon(args.cli, donor, target, source / "work", weapon_hash, int(desired))
        print(f"{weapon_name}: {current} -> {desired}")


if __name__ == "__main__":
    main()
