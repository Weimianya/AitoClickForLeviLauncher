#!/usr/bin/env python3
"""Structural checks for an autoclick .levipack; uses only the standard library."""

from __future__ import annotations

import json
import struct
import sys
import zipfile
from pathlib import Path, PurePosixPath


def fail(message: str) -> None:
    raise SystemExit(f"FAIL: {message}")


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {Path(sys.argv[0]).name} <autoclick.levipack>")
        return 2
    archive = Path(sys.argv[1])
    if not archive.is_file():
        fail(f"not a file: {archive}")

    with zipfile.ZipFile(archive) as bundle:
        names = bundle.namelist()
        if not names:
            fail("archive is empty")
        for name in names:
            if "\\" in name or name.startswith("/") or ".." in PurePosixPath(name).parts:
                fail(f"unsafe/non-portable ZIP entry name: {name!r}")
            if not name.startswith("autoclick/"):
                fail(f"unexpected top-level entry: {name}")

        file_names = {name for name in names if not name.endswith("/")}
        expected = {
            "autoclick/manifest.json",
            "autoclick/libautoclick.so",
            "autoclick/icon.png",
            "autoclick/resources/attack_bridge.dex",
            "autoclick/config/config.json",
            "autoclick/config/config.schema.json",
        }
        if file_names != expected:
            fail(f"unexpected file set: {sorted(file_names ^ expected)}")

        manifest = json.loads(bundle.read("autoclick/manifest.json"))
        if manifest.get("type") != "preload-native":
            fail("manifest type is not preload-native")
        if manifest.get("name") != "autoclick":
            fail("manifest name must be exactly 'autoclick'")
        if manifest.get("minecraft_versions") != ["*"]:
            fail("manifest must use the all-version wildcard minecraft_versions=[\"*\"]")
        if manifest.get("entry") != "libautoclick.so":
            fail("manifest entry mismatch")
        if manifest.get("icon") != "icon.png":
            fail("manifest icon mismatch")
        if "autoclick/" + manifest["entry"] not in file_names:
            fail("manifest entry missing from archive")
        if "autoclick/" + manifest["icon"] not in file_names:
            fail("manifest icon missing from archive")

        elf = bundle.read("autoclick/libautoclick.so")
        if elf[:4] != b"\x7fELF" or elf[4:6] != b"\x02\x01":
            fail("library is not ELF64 little-endian")
        if struct.unpack_from("<H", elf, 18)[0] != 183:
            fail("library is not AArch64")
        if b"libpreloader.so" not in elf:
            fail("library must record the libpreloader.so runtime dependency")

        dex = bundle.read("autoclick/resources/attack_bridge.dex")
        if dex[:4] != b"dex\n" or dex[7:8] != b"\x00":
            fail("resources/attack_bridge.dex is not a DEX file")
        for descriptor in (
            b"Lorg/autoclick/AttackBridge;",
    b"Lorg/autoclick/AttackBridge$1;",
    b"Lorg/autoclick/AttackBridge$2;",
    b"Lorg/autoclick/AttackBridge$3;",
    b"Lorg/autoclick/AttackBridge$4;",
    b"Lorg/autoclick/AttackBridge$5;",
    b"Lorg/autoclick/AttackBridge$6;",
    b"Lorg/autoclick/AttackBridge$ButtonVisual;",
        ):
            if descriptor not in dex:
                fail(f"bridge DEX is missing class {descriptor.decode()}")

        config = json.loads(bundle.read("autoclick/config/config.json"))
        expected_keys = {"version", "cps", "continuousLeft", "continuousRight",
                         "useMouseInput", "hudX", "hudY", "hudScale"}
        if set(config) != expected_keys:
            fail("config.json keys changed")
        if (config["version"] != 1 or type(config["cps"]) is not int
                or type(config["continuousLeft"]) is not bool
                or type(config["continuousRight"]) is not bool
                or type(config["useMouseInput"]) is not bool
                or any(type(config[key]) is not int
                       for key in ("hudX", "hudY", "hudScale"))):
            fail("config.json has unexpected types")
        if not 1 <= config["cps"] <= 20:
            fail("default CPS out of range")
        if not 50 <= config["hudScale"] <= 200:
            fail("default HUD scale out of range")

        schema = json.loads(bundle.read("autoclick/config/config.schema.json"))
        props = schema.get("properties", {})
        if set(props) != expected_keys:
            fail("config schema properties changed")
        if props["cps"].get("type") != "integer" or props["cps"].get("minimum") != 1 or props["cps"].get("maximum") != 20:
            fail("CPS schema bounds wrong")
        if props["continuousLeft"].get("type") != "boolean":
            fail("continuousLeft schema type wrong")
        if props["continuousRight"].get("type") != "boolean":
            fail("continuousRight schema type wrong")
        if props["useMouseInput"].get("type") != "boolean":
            fail("useMouseInput schema type wrong")
        for key in ("cps", "continuousLeft", "continuousRight", "useMouseInput",
                    "hudX", "hudY", "hudScale"):
            if not props[key].get("title") or not props[key].get("description"):
                fail(f"schema lacks Chinese title/description for {key}")

    print(
        "OK:",
        archive.name,
        f"entries={len(file_names)}",
        f"size={archive.stat().st_size}",
        "target=all-minecraft/arm64-v8a",
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
