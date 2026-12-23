"""Checks that the bridge, CONTRACT.md and the Homey app agree on entity names.

Loads esphome/test/multi-split.yaml (every package and extra) with ESPHome itself, lists
each entity as (unit kind, domain, name) and compares that with the entity tables of
CONTRACT.md and the role tables of homey-app/lib/contract.js. The non-NASA packages
(esphome/test/non-nasa.yaml) offer other entities: those only have to be in CONTRACT.md.

Run from the repository root:  python esphome/test/check_contract.py
"""

import re
import sys
from pathlib import Path

from esphome import config as esp_config
from esphome.core import CORE

ROOT = Path(__file__).resolve().parents[2]
CONFIG = ROOT / "esphome" / "test" / "multi-split.yaml"
NON_NASA_CONFIG = ROOT / "esphome" / "test" / "non-nasa.yaml"
DOMAINS = ["climate", "sensor", "binary_sensor", "text_sensor", "switch", "button"]
SECTIONS = {"Indoor unit": "indoor", "Outdoor unit": "outdoor", "Bridge": "bridge"}

# Domain of the entities that samsung_ac creates per device key (anything else: sensor).
SAMSUNG_AC_DOMAINS = {
    "climate": "climate",
    "automatic_cleaning": "switch",
    "silence_mode": "switch",
    "display_light": "switch",
    "state_valid": "binary_sensor",
    "refresh": "button",
    "filter_reset": "button",
    "filter_warning": "binary_sensor",
    "defrosting": "binary_sensor",
    "outdoor_operation_odu_mode": "text_sensor",
    "outdoor_operation_heatcool": "text_sensor",
}


def ident(value):
    return None if value is None else str(getattr(value, "id", value))


def visible(conf):
    return isinstance(conf, dict) and conf.get("name") and not conf.get("internal", False)


def bridge_entities(conf):
    """(device_id, domain, name) of every entity the bridge exposes."""
    found = []
    for domain in DOMAINS:
        for item in conf.get(domain, []) or []:
            # Platforms like wifi_info put their entities one level down (ip_address: ...)
            for entity in [item, *[v for v in item.values() if isinstance(v, dict)]]:
                if visible(entity):
                    found.append((ident(entity.get("device_id")), domain, entity["name"]))
    for device in conf["samsung_ac"]["devices"]:
        for key, value in device.items():
            items = value if key == "custom_sensor" else [value]
            for item in items:
                if not visible(item):
                    continue
                if key == "custom_sensor":
                    domain = "binary_sensor" if item.get("type") == "binary" else "sensor"
                else:
                    domain = SAMSUNG_AC_DOMAINS.get(key, "sensor")
                found.append((ident(item.get("device_id")), domain, item["name"]))
                for sub_key, sub in item.items():  # e.g. display_light.state_valid
                    if visible(sub):
                        found.append((ident(sub.get("device_id")), SAMSUNG_AC_DOMAINS[sub_key], sub["name"]))
    return found


def unit_kinds(entities):
    """device_id -> indoor / outdoor / bridge, by the contract's rules."""
    kinds = {None: "bridge"}
    for dev, domain, name in entities:
        if dev is None:
            continue
        if domain == "climate" and name == "Climate":
            kinds[dev] = "indoor"
        elif domain == "sensor" and name == "Outdoor temperature":
            kinds.setdefault(dev, "outdoor")
    return kinds


def contract_entities():
    text = (ROOT / "CONTRACT.md").read_text(encoding="utf-8")
    found, kind = set(), None
    for line in text.splitlines():
        heading = re.match(r"###\s+(.*?)(\s*\(.*)?$", line)
        if heading:
            kind = SECTIONS.get(heading.group(1).strip())
            continue
        if line.startswith("## "):
            kind = None
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if kind and len(cells) >= 2 and cells[0] in DOMAINS:
            names = re.sub(r"\(`[^`]*`\)", "", cells[1])
            for name in re.findall(r"`([^`]+)`", names):
                found.add((kind, cells[0], name))
    return found


def homey_entities():
    text = (ROOT / "homey-app" / "lib" / "contract.js").read_text(encoding="utf-8")
    found = set()
    for table, kind in (("INDOOR_ROLES", "indoor"), ("OUTDOOR_ROLES", "outdoor"), ("BRIDGE_ROLES", "bridge")):
        body = re.search(table + r" = \{(.*?)\};", text, re.S).group(1)
        for domain, name in re.findall(r"'(\w+)/([^']+)'\s*:", body):
            found.add((kind, domain, name))
    return found


def load_entities(path):
    """{(unit kind, domain, name)} of a test config, None if it does not validate."""
    CORE.reset()
    CORE.config_path = path
    conf = esp_config.read_config({})
    if conf is None:
        return None
    raw = bridge_entities(conf)
    kinds = unit_kinds(raw)
    return {(kinds.get(dev, "?"), domain, name) for dev, domain, name in raw}


def main():
    bridge = load_entities(CONFIG)
    non_nasa = load_entities(NON_NASA_CONFIG)
    if bridge is None or non_nasa is None:
        print("FAIL: a test config does not validate")
        return 1
    contract = contract_entities()
    homey = homey_entities()

    problems = []
    for e in sorted(bridge - contract):
        problems.append(f"bridge entity missing in CONTRACT.md: {e}")
    for e in sorted(non_nasa - contract):
        problems.append(f"non-NASA entity missing in CONTRACT.md: {e}")
    for e in sorted(contract - bridge - non_nasa):
        problems.append(f"CONTRACT.md entity the bridge does not create: {e}")
    for e in sorted(homey - contract):
        problems.append(f"Homey role not in CONTRACT.md: {e}")
    for e in sorted(homey - bridge):
        problems.append(f"Homey role the bridge does not create: {e}")

    print(f"{len(bridge)} bridge entities, {len(non_nasa)} non-NASA, {len(contract)} in CONTRACT.md, {len(homey)} Homey roles")
    for p in problems:
        print("FAIL:", p)
    if not problems:
        print("contract consistent")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
