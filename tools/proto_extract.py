#!/usr/bin/env python3
"""Clean-room protocol mapping table extractor for OptiCraft Heritage.

Reads:
  - Native block/item definitions from src/net/minecraft/src/{Block.cpp,Item.cpp,NewFeaturesData.h}
  - Protocol mapping data assets (JSON/NBT) from /home/user/Descargas/Via-Plugins-Latest

Emits:
  - src/net/minecraft/src/protocol/PreFlatteningMappings.h / .cpp
  - resources/proto/*.ocproto (compact per-version tables for 1.13..26.3 + Bedrock)
  - resources/proto/proto.pak (MCPK archive readable by PakArchive on PC/PS2/Wii/3DS)

Zero Java source code is copied; only observable ID/name mapping data is extracted
and mapped into OptiCraft Heritage's native + NewFeatures ID space without collisions.
"""

from __future__ import annotations

import argparse
import gzip
import io
import json
import os
import re
import struct
import sys
import zipfile
import zlib
from pathlib import Path
from typing import Dict, List, Optional, Tuple

ROOT = Path(__file__).resolve().parent.parent
VIA_DIR = Path(os.environ.get("VIA_PLUGINS_DIR", "/home/user/Descargas/Via-Plugins-Latest"))
PROTO_SRC_DIR = ROOT / "src" / "net" / "minecraft" / "src" / "protocol"
PROTO_RES_DIR = ROOT / "resources" / "proto"

COLOR_ORDER = [
    "white", "orange", "magenta", "light_blue",
    "yellow", "lime", "pink", "gray",
    "light_gray", "cyan", "purple", "blue",
    "brown", "green", "red", "black",
]


# ---------------------------------------------------------------------------
# 1. Parse OptiCraft Heritage native + NewFeatures registry
# ---------------------------------------------------------------------------

def parse_opticraft_registry() -> Tuple[set[int], set[int], Dict[str, int], Dict[str, int]]:
    block_cpp = (ROOT / "src" / "net" / "minecraft" / "src" / "Block.cpp").read_text(encoding="utf-8")
    item_cpp = (ROOT / "src" / "net" / "minecraft" / "src" / "Item.cpp").read_text(encoding="utf-8")
    nf_hdr = (ROOT / "src" / "net" / "minecraft" / "src" / "NewFeaturesData.h").read_text(encoding="utf-8")

    valid_blocks = {0}
    for m in re.finditer(r"new\s+Block\w*\(\s*(\d+)", block_cpp):
        bid = int(m.group(1))
        if 0 <= bid < 4096:
            valid_blocks.add(bid)
    if "new BlockCloth()" in block_cpp:
        valid_blocks.add(35)

    valid_items = set(valid_blocks)
    for m in re.finditer(r"new\s+Item\w*\(\s*(\d+)", item_cpp):
        iid = int(m.group(1))
        valid_items.add(256 + iid)

    nf_blocks_by_key: Dict[str, int] = {}
    nf_items_by_key: Dict[str, int] = {}

    # Parse kNewFeatureDefs: {id, tile, ..., key, ...}
    in_defs = False
    for line in nf_hdr.splitlines():
        if "kNewFeatureDefs[]" in line:
            in_defs = True
            continue
        if in_defs and line.strip().startswith("};"):
            in_defs = False
            continue
        if in_defs:
            m = re.match(
                r'\s*\{(\d+),\s*-?\d+,\s*-?\d+,\s*-?\d+,\s*(\d+),\s*\d+,\s*(\d+),\s*\d+,\s*-?\d+,\s*-?\d+,\s*[^,]+,\s*[^,]+,\s*[^,]+,\s*"([^"]+)"',
                line,
            )
            if m:
                bid = int(m.group(1))
                tex_set = int(m.group(3))
                key = m.group(4)
                valid_blocks.add(bid)
                nf_blocks_by_key[key] = bid
                if bid < 256 or tex_set == 3:
                    valid_items.add(bid)
                    nf_items_by_key[key] = bid

    # Stair display items (166..169)
    for m in re.finditer(r"kNewFeatureStairDisplayIds\[\]\s*=\s*\{([^}]+)\}", nf_hdr):
        for tok in m.group(1).split(","):
            tok = tok.strip()
            if tok:
                valid_items.add(int(tok))

    # Bed and Sign items (2000..2027 -> shifted 2256..2283)
    in_items = False
    for line in nf_hdr.splitlines():
        if "kNewFeatureItemDefs[]" in line:
            in_items = True
            continue
        if in_items and line.strip().startswith("};"):
            in_items = False
            continue
        if in_items:
            m = re.match(r'\s*\{(\d+),\s*\d+,\s*-?\d+,\s*\d+,\s*\d+,\s*"([^"]+)"\}', line)
            if m:
                shifted = 256 + int(m.group(1))
                valid_items.add(shifted)
                nf_items_by_key[m.group(2)] = shifted

    # Copper / Netherite craft items (2030..2054 -> shifted 2286..2310)
    in_craft = False
    for line in nf_hdr.splitlines():
        if "kNewFeatureCraftItemDefs[]" in line:
            in_craft = True
            continue
        if in_craft and line.strip().startswith("};"):
            in_craft = False
            continue
        if in_craft:
            m = re.match(r'\s*\{(\d+),\s*\d+,\s*\d+,\s*\d+,\s*"([^"]+)"', line)
            if m:
                shifted = 256 + int(m.group(1))
                valid_items.add(shifted)
                nf_items_by_key[m.group(2)] = shifted

    return valid_blocks, valid_items, nf_blocks_by_key, nf_items_by_key


# ---------------------------------------------------------------------------
# 2. NBT + ViaVersion MappingDataLoader decoders
# ---------------------------------------------------------------------------

def read_nbt_be(buf: bytes):
    if buf[:2] == b"\x1f\x8b":
        buf = gzip.decompress(buf)
    f = io.BytesIO(buf)

    def u8() -> int:
        return f.read(1)[0]

    def i16() -> int:
        return struct.unpack(">h", f.read(2))[0]

    def u16() -> int:
        return struct.unpack(">H", f.read(2))[0]

    def i32() -> int:
        return struct.unpack(">i", f.read(4))[0]

    def i64() -> int:
        return struct.unpack(">q", f.read(8))[0]

    def f32() -> float:
        return struct.unpack(">f", f.read(4))[0]

    def f64() -> float:
        return struct.unpack(">d", f.read(8))[0]

    def s() -> str:
        return f.read(u16()).decode("utf-8", "replace")

    def rp(t: int):
        if t == 1:
            return struct.unpack(">b", f.read(1))[0]
        if t == 2:
            return i16()
        if t == 3:
            return i32()
        if t == 4:
            return i64()
        if t == 5:
            return f32()
        if t == 6:
            return f64()
        if t == 7:
            return f.read(i32())
        if t == 8:
            return s()
        if t == 9:
            et = u8()
            n = i32()
            return [rp(et) for _ in range(n)]
        if t == 10:
            d = {}
            while True:
                ct = u8()
                if ct == 0:
                    break
                cn = s()
                d[cn] = rp(ct)
            return d
        if t == 11:
            n = i32()
            return list(struct.unpack(f">{n}i", f.read(4 * n)))
        if t == 12:
            n = i32()
            return list(struct.unpack(f">{n}q", f.read(8 * n)))
        raise ValueError(f"Unknown NBT tag {t}")

    root_tag = u8()
    _ = s()
    return rp(root_tag)


def read_varint(buf: bytes, pos: int) -> Tuple[int, int]:
    v = 0
    shift = 0
    while True:
        b = buf[pos]
        pos += 1
        v |= (b & 0x7F) << shift
        if not (b & 0x80):
            return v, pos
        shift += 7


def read_zigzag(buf: bytes, pos: int) -> Tuple[int, int]:
    v, pos = read_varint(buf, pos)
    return (v >> 1) ^ -(v & 1), pos


def decode_via_mappings(tag: dict) -> List[int]:
    mid = tag["id"]
    size = tag["size"]
    if mid == 3:
        return list(range(size))
    val = tag["val"]
    pos = 0
    if mid == 0:
        out: List[int] = []
        acc = 0
        for _ in range(size):
            d, pos = read_zigzag(val, pos)
            acc += d
            out.append(acc)
        return out
    nofill = tag.get("nofill", 0) == 1
    out = [-1] * size
    if mid in (1, 2):
        cur_at = -1
        cur_val = 0
        while pos < len(val):
            gap, pos = read_varint(val, pos)
            dv, pos = read_zigzag(val, pos)
            next_at = cur_at + 1 + gap
            if not nofill:
                fill_val = 0 if cur_at < 0 else cur_val + 1
                for k in range(cur_at + 1, next_at):
                    out[k] = fill_val
                    fill_val += 1
            cur_val += dv
            out[next_at] = cur_val
            cur_at = next_at
        if not nofill:
            fill_val = 0 if cur_at < 0 else cur_val + 1
            for k in range(cur_at + 1, size):
                out[k] = fill_val
                fill_val += 1
        return out
    raise ValueError(f"Unsupported mapping id {mid}")


def fnv1a_32(text: str) -> int:
    h = 0x811C9DC5
    for b in text.encode("utf-8"):
        h ^= b
        h = (h * 0x01000193) & 0xFFFFFFFF
    return h


# ---------------------------------------------------------------------------
# 3. Pre-Flattening (1.7 - 1.12.2) -> OptiCraft Heritage tables
# ---------------------------------------------------------------------------

def build_preflattening_block_table(nf_blocks: Dict[str, int]) -> List[int]:
    """Returns 4096 uint16 values indexed by ((blockId & 0xFF) << 4) | (meta & 0xF).
    Value is ((nativeBlockId & 0xFFF) << 4) | (nativeMeta & 0xF).
    """
    # Start with air (0) for everything >= 125 so NO unmapped id ever hits NewFeatures!
    table = [0] * 4096
    for bid in range(125):
        for meta in range(16):
            table[(bid << 4) | meta] = (bid << 4) | meta

    def set_all(bid: int, nat_id: int, keep_meta: bool = False, fixed_meta: int = 0) -> None:
        for meta in range(16):
            m = meta if keep_meta else fixed_meta
            table[(bid << 4) | meta] = ((nat_id & 0xFFF) << 4) | (m & 0xF)

    def set_one(bid: int, meta: int, nat_id: int, nat_meta: int = 0) -> None:
        table[(bid << 4) | (meta & 0xF)] = ((nat_id & 0xFFF) << 4) | (nat_meta & 0xF)

    # Stone variants (1.8+): 1:1..1:6 -> NewFeatures granite/diorite/andesite
    set_one(1, 1, nf_blocks["granite"], 0)
    set_one(1, 2, nf_blocks["polished_granite"], 0)
    set_one(1, 3, nf_blocks["diorite"], 0)
    set_one(1, 4, nf_blocks["polished_diorite"], 0)
    set_one(1, 5, nf_blocks["andesite"], 0)
    set_one(1, 6, nf_blocks["polished_andesite"], 0)

    # Dirt variants: 3:1 coarse_dirt, 3:2 podzol
    set_one(3, 1, nf_blocks["coarse_dirt"], 0)
    set_one(3, 2, nf_blocks["podzol"], 0)

    # Planks variants: 5:4 acacia_planks, 5:5 dark_oak_planks
    set_one(5, 4, nf_blocks["acacia_planks"], 0)
    set_one(5, 5, nf_blocks["dark_oak_planks"], 0)

    # Sapling 6:4/6:5 -> oak sapling (6:0)
    set_one(6, 4, 6, 0)
    set_one(6, 5, 6, 0)

    # Sand 12:1 -> red_sand
    set_one(12, 1, nf_blocks["red_sand"], 0)

    # Sponge 19:1 -> sponge 19:0
    set_one(19, 1, 19, 0)

    # Tallgrass 31:3 -> fern (31:2)
    set_one(31, 3, 31, 2)

    # Red flowers 38:1..8 -> rose (38:0)
    for m in range(1, 16):
        set_one(38, m, 38, 0)

    # Stained glass (95:0..15) -> white..black_stained_glass (239..254)
    for idx, cname in enumerate(COLOR_ORDER):
        set_one(95, idx, nf_blocks[f"{cname}_stained_glass"], 0)

    # 125 double wooden slab -> planks (preserve wood type 0..3; 4,5 -> NewFeatures planks)
    for meta in range(16):
        wt = meta & 0x7
        if wt == 4:
            set_one(125, meta, nf_blocks["acacia_planks"], 0)
        elif wt == 5:
            set_one(125, meta, nf_blocks["dark_oak_planks"], 0)
        else:
            set_one(125, meta, 5, wt & 0x3)

    # 126 wooden slab -> native slab (44:2 oak, preserve upper-half bit 8)
    for meta in range(16):
        wt = meta & 0x7
        top = meta & 0x8
        if wt in (0, 1, 2, 3):
            set_one(126, meta, 44, 2 | top)
        else:
            set_one(126, meta, 44, 2 | top)

    # 127 cocoa -> air (0)
    set_all(127, 0)
    # 128 sandstone_stairs -> NewFeatures sandstone_stairs (keep stair facing bits 0..7)
    set_all(128, nf_blocks["sandstone_stairs"], keep_meta=True)
    # 129 emerald_ore -> NewFeatures emerald_ore
    set_all(129, nf_blocks["emerald_ore"])
    # 130 ender_chest -> chest (54)
    set_all(130, 54, keep_meta=True)
    # 131 tripwire_hook, 132 tripwire -> air
    set_all(131, 0)
    set_all(132, 0)
    # 133 emerald_block -> NewFeatures emerald_block
    set_all(133, nf_blocks["emerald_block"])
    # 134 spruce_stairs, 135 birch_stairs, 136 jungle_stairs
    set_all(134, nf_blocks["spruce_stairs"], keep_meta=True)
    set_all(135, nf_blocks["birch_stairs"], keep_meta=True)
    set_all(136, nf_blocks["jungle_stairs"], keep_meta=True)
    # 137 command_block -> stonebrick (98)
    set_all(137, 98)
    # 138 beacon -> glass (20)
    set_all(138, 20)
    # 139 cobblestone_wall -> fence (85)
    set_all(139, 85)
    # 140 flower_pot -> air
    set_all(140, 0)
    # 141 carrots, 142 potatoes -> crops (59)
    set_all(141, 59, keep_meta=True)
    set_all(142, 59, keep_meta=True)
    # 143 wooden_button -> stone button (77)
    for meta in range(16):
        facing = meta & 0x7
        pressed = meta & 0x8
        if facing in (1, 2, 3, 4):
            set_one(143, meta, 77, facing | pressed)
        else:
            set_one(143, meta, 69, (0 if facing == 0 else 6) | pressed)
    # 144 skull -> air
    set_all(144, 0)
    # 145 anvil -> iron block (42)
    set_all(145, 42)
    # 146 trapped_chest -> chest (54)
    set_all(146, 54, keep_meta=True)
    # 147, 148 weighted pressure plates -> stone pressure plate (70)
    set_all(147, 70)
    set_all(148, 70)
    # 149, 150 comparators -> repeaters (93/94)
    set_all(149, 93, keep_meta=True)
    set_all(150, 94, keep_meta=True)
    # 151 daylight_detector, 178 inverted -> stone slab (44:0)
    set_all(151, 44, fixed_meta=0)
    set_all(178, 44, fixed_meta=0)
    # 152 redstone_block -> red wool (35:14)
    set_all(152, 35, fixed_meta=14)
    # 153 quartz_ore -> NewFeatures nether_quartz_ore
    set_all(153, nf_blocks["nether_quartz_ore"])
    # 154 hopper -> cauldron (118)
    set_all(154, 118)
    # 155 quartz_block
    set_all(155, nf_blocks["quartz_block"])
    set_one(155, 1, nf_blocks["chiseled_quartz_block"], 0)
    set_one(155, 2, nf_blocks["quartz_pillar"], 0)
    set_one(155, 3, nf_blocks["quartz_pillar"], 0)
    set_one(155, 4, nf_blocks["quartz_pillar"], 0)
    # 156 quartz_stairs
    set_all(156, nf_blocks["quartz_stairs"], keep_meta=True)
    # 157 activator_rail -> powered_rail (27)
    set_all(157, 27, keep_meta=True)
    # 158 dropper -> dispenser (23)
    set_all(158, 23, keep_meta=True)
    # 159 stained_hardened_clay -> terracotta colors
    for idx, cname in enumerate(COLOR_ORDER):
        set_one(159, idx, nf_blocks[f"{cname}_terracotta"], 0)
    # 160 stained_glass_pane -> thinGlass (102)
    set_all(160, 102)
    # 161 leaves2 (acacia / dark_oak)
    for meta in range(16):
        if (meta & 0x3) == 1:
            set_one(161, meta, nf_blocks["dark_oak_leaves"], 0)
        else:
            set_one(161, meta, nf_blocks["acacia_leaves"], 0)
    # 162 log2 (acacia / dark_oak)
    for meta in range(16):
        if (meta & 0x3) == 1:
            set_one(162, meta, nf_blocks["dark_oak_log"], 0)
        else:
            set_one(162, meta, nf_blocks["acacia_log"], 0)
    # 163 acacia_stairs, 164 dark_oak_stairs
    set_all(163, nf_blocks["acacia_stairs"], keep_meta=True)
    set_all(164, nf_blocks["dark_oak_stairs"], keep_meta=True)
    # 165 slime -> lime_stained_glass
    set_all(165, nf_blocks["lime_stained_glass"])
    # 166 barrier -> glass (20)
    set_all(166, 20)
    # 167 iron_trapdoor -> trapdoor (96)
    set_all(167, 96, keep_meta=True)
    # 168 prismarine
    set_one(168, 0, nf_blocks["prismarine"], 0)
    set_one(168, 1, nf_blocks["prismarine_bricks"], 0)
    set_one(168, 2, nf_blocks["dark_prismarine"], 0)
    # 169 sea_lantern
    set_all(169, nf_blocks["sea_lantern"])
    # 170 hay_block
    set_all(170, nf_blocks["hay_block"])
    # 171 carpet -> snow layer (78:0) for non-blocking walkability, or wool
    set_all(171, 78, fixed_meta=0)
    # 172 hardened_clay -> terracotta
    set_all(172, nf_blocks["terracotta"])
    # 173 coal_block
    set_all(173, nf_blocks["coal_block"])
    # 174 packed_ice -> ice (79)
    set_all(174, 79)
    # 175 double_plant -> tallgrass (31:1)
    set_all(175, 31, fixed_meta=1)
    # 176 standing_banner -> signPost (63), 177 wall_banner -> signWall (68)
    set_all(176, 63, keep_meta=True)
    set_all(177, 68, keep_meta=True)
    # 179 red_sandstone
    set_one(179, 0, nf_blocks["red_sandstone"], 0)
    set_one(179, 1, nf_blocks["chiseled_red_sandstone"], 0)
    set_one(179, 2, nf_blocks["cut_red_sandstone"], 0)
    # 180 red_sandstone_stairs
    set_all(180, nf_blocks["red_sandstone_stairs"], keep_meta=True)
    # 181, 182 red sandstone slabs -> sandstone slab (43:1 / 44:1)
    for meta in range(16):
        set_one(181, meta, 43, 1)
        set_one(182, meta, 44, 1 | (meta & 0x8))
    # 183..187 fence gates -> fenceGate (107)
    for bid in range(183, 188):
        set_all(bid, 107, keep_meta=True)
    # 188..192 fences -> fence (85)
    for bid in range(188, 193):
        set_all(bid, 85)
    # 193..197 wood doors -> doorWood (64)
    for bid in range(193, 198):
        set_all(bid, 64, keep_meta=True)

    # 1.9 - 1.12.2 additions (198..255)
    set_all(198, 50, fixed_meta=5)  # end_rod -> torch
    set_all(199, 98)                # chorus_plant -> stonebrick
    set_all(200, 38)                # chorus_flower -> rose
    set_all(201, nf_blocks["purpur_block"])
    set_all(202, nf_blocks["purpur_pillar"])
    set_all(203, nf_blocks["purpur_stairs"], keep_meta=True)
    set_all(204, 43, fixed_meta=0)  # purpur_double_slab
    for meta in range(16):
        set_one(205, meta, 44, meta & 0x8)
    set_all(206, nf_blocks["end_stone_bricks"])
    set_all(207, 59, keep_meta=True)  # beetroots -> crops
    set_all(208, 3)                   # grass_path -> dirt
    set_all(209, 119)                 # end_gateway -> endPortal
    set_all(210, 98)                  # repeating_command_block
    set_all(211, 98)                  # chain_command_block
    set_all(212, 79)                  # frosted_ice -> ice
    set_all(213, nf_blocks["magma_block"])
    set_all(214, nf_blocks["nether_wart_block"])
    set_all(215, nf_blocks["red_nether_bricks"])
    set_all(216, nf_blocks["bone_block"])
    set_all(217, 0)                   # structure_void -> air
    set_all(218, 23, keep_meta=True)  # observer -> dispenser
    for bid in range(219, 235):       # shulker_box -> chest (54)
        set_all(bid, 54, fixed_meta=2)
    for idx, cname in enumerate(COLOR_ORDER):
        set_all(235 + idx, nf_blocks[f"{cname}_glazed_terracotta"], fixed_meta=0)
        set_one(251, idx, nf_blocks[f"{cname}_concrete"], 0)
        set_one(252, idx, nf_blocks[f"{cname}_concrete"], 0)
    set_all(255, 7)                   # structure_block -> bedrock

    return table


def build_preflattening_item_rules(
    valid_items: set[int],
    nf_blocks: Dict[str, int],
    nf_items: Dict[str, int],
) -> List[Tuple[int, int, int, int]]:
    """Returns exact rules (srcId, srcDmg (-1 = any), dstId, dstDmg (-1 = preserve))."""
    rules: List[Tuple[int, int, int, int]] = []

    # Block variants with damage -> NewFeatures ItemBlock
    rules.extend([
        (1, 1, nf_items["granite"], 0),
        (1, 2, nf_items["polished_granite"], 0),
        (1, 3, nf_items["diorite"], 0),
        (1, 4, nf_items["polished_diorite"], 0),
        (1, 5, nf_items["andesite"], 0),
        (1, 6, nf_items["polished_andesite"], 0),
        (3, 1, nf_items["coarse_dirt"], 0),
        (3, 2, nf_items["podzol"], 0),
        (5, 4, nf_items["acacia_planks"], 0),
        (5, 5, nf_items["dark_oak_planks"], 0),
        (12, 1, nf_items["red_sand"], 0),
    ])

    for idx, cname in enumerate(COLOR_ORDER):
        rules.append((95, idx, nf_items[f"{cname}_stained_glass"], 0))
        rules.append((159, idx, nf_items[f"{cname}_terracotta"], 0))
        rules.append((251, idx, nf_items[f"{cname}_concrete"], 0))
        rules.append((252, idx, nf_items[f"{cname}_concrete"], 0))
        # 1.12 colored beds (355:0..15) -> NewFeatures bed items (2256..2271)
        rules.append((355, idx, nf_items[f"bed_{cname}"], 0))

    # Block items 125..255
    rules.extend([
        (125, -1, 5, 0),
        (126, -1, 44, 2),
        (127, -1, 351, 3),  # cocoa beans
        (128, -1, 168, 11),  # sandstone_stairs display item
        (129, -1, nf_items["emerald_ore"], 0),
        (130, -1, 54, 0),
        (131, -1, 69, 0),
        (133, -1, nf_items["emerald_block"], 0),
        (134, -1, 166, 11),  # spruce_stairs
        (135, -1, 166, 3),   # birch_stairs
        (136, -1, 166, 7),   # jungle_stairs
        (137, -1, 98, 0),
        (138, -1, 20, 0),
        (139, -1, 85, 0),
        (140, -1, 337, 0),
        (143, -1, 77, 0),
        (145, -1, 42, 0),
        (146, -1, 54, 0),
        (147, -1, 70, 0),
        (148, -1, 70, 0),
        (149, -1, 356, 0),
        (150, -1, 356, 0),
        (151, -1, 44, 0),
        (152, -1, 35, 14),
        (153, -1, nf_items["nether_quartz_ore"], 0),
        (154, -1, 380, 0),
        (155, 0, nf_items["quartz_block"], 0),
        (155, 1, nf_items["chiseled_quartz_block"], 0),
        (155, 2, nf_items["quartz_pillar"], 0),
        (155, -1, nf_items["quartz_block"], 0),
        (156, -1, 168, 7),  # quartz_stairs
        (157, -1, 27, 0),
        (158, -1, 23, 0),
        (160, -1, 102, 0),
        (161, 0, nf_items["acacia_leaves"], 0),
        (161, 1, nf_items["dark_oak_leaves"], 0),
        (161, -1, nf_items["acacia_leaves"], 0),
        (162, 0, nf_items["acacia_log"], 0),
        (162, 1, nf_items["dark_oak_log"], 0),
        (162, -1, nf_items["acacia_log"], 0),
        (163, -1, 166, 0),  # acacia_stairs
        (164, -1, 166, 6),  # dark_oak_stairs
        (165, -1, nf_items["lime_stained_glass"], 0),
        (166, -1, 20, 0),
        (167, -1, 96, 0),
        (168, 0, nf_items["prismarine"], 0),
        (168, 1, nf_items["prismarine_bricks"], 0),
        (168, 2, nf_items["dark_prismarine"], 0),
        (168, -1, nf_items["prismarine"], 0),
        (169, -1, nf_items["sea_lantern"], 0),
        (170, -1, nf_items["hay_block"], 0),
        (171, -1, 35, -1),
        (172, -1, nf_items["terracotta"], 0),
        (173, -1, nf_items["coal_block"], 0),
        (174, -1, 79, 0),
        (175, -1, 31, 1),
        (179, 0, nf_items["red_sandstone"], 0),
        (179, 1, nf_items["chiseled_red_sandstone"], 0),
        (179, 2, nf_items["cut_red_sandstone"], 0),
        (179, -1, nf_items["red_sandstone"], 0),
        (180, -1, 168, 9),  # red_sandstone_stairs
        (182, -1, 44, 1),
    ])
    for bid in range(183, 188):
        rules.append((bid, -1, 107, 0))
    for bid in range(188, 193):
        rules.append((bid, -1, 85, 0))
    rules.extend([
        (198, -1, 50, 0),
        (199, -1, 98, 0),
        (200, -1, 38, 0),
        (201, -1, nf_items["purpur_block"], 0),
        (202, -1, nf_items["purpur_pillar"], 0),
        (203, -1, 168, 6),  # purpur_stairs
        (205, -1, 44, 0),
        (206, -1, nf_items["end_stone_bricks"], 0),
        (208, -1, 3, 0),
        (210, -1, 98, 0),
        (211, -1, 98, 0),
        (212, -1, 79, 0),
        (213, -1, nf_items["magma_block"], 0),
        (214, -1, nf_items["nether_wart_block"], 0),
        (215, -1, nf_items["red_nether_bricks"], 0),
        (216, -1, nf_items["bone_block"], 0),
        (218, -1, 23, 0),
    ])
    for bid in range(219, 235):
        rules.append((bid, -1, 54, 0))
    for idx, cname in enumerate(COLOR_ORDER):
        rules.append((235 + idx, -1, nf_items[f"{cname}_glazed_terracotta"], 0))
    rules.append((255, -1, 7, 0))

    # Items 386..455 (1.3 - 1.12.2)
    rules.extend([
        (386, -1, 340, 0),  # writable_book -> book
        (387, -1, 340, 0),  # written_book -> book
        (388, -1, 264, 0),  # emerald -> diamond
        (389, -1, 323, 0),  # item_frame -> sign
        (390, -1, 337, 0),  # flower_pot -> clay_ball
        (391, -1, 260, 0),  # carrot -> apple
        (392, -1, 297, 0),  # potato -> bread
        (393, -1, 297, 0),  # baked_potato -> bread
        (394, -1, 367, 0),  # poisonous_potato -> rotten_flesh
        (395, -1, 339, 0),  # map -> paper
        (396, -1, 322, 0),  # golden_carrot -> golden_apple
        (397, -1, 86, 0),   # skull -> pumpkin
        (398, -1, 346, 0),  # carrot_on_a_stick -> fishing_rod
        (399, -1, 264, 0),  # nether_star -> diamond
        (400, -1, 357, 0),  # pumpkin_pie -> cookie
        (401, -1, 289, 0),  # fireworks -> gunpowder
        (402, -1, 289, 0),  # firework_charge
        (403, -1, 340, 0),  # enchanted_book -> book
        (404, -1, 356, 0),  # comparator -> repeater
        (405, -1, 336, 0),  # netherbrick -> brick
        (406, -1, 353, 0),  # quartz -> sugar
        (407, -1, 328, 0),  # tnt_minecart -> minecart
        (408, -1, 328, 0),  # hopper_minecart
        (409, -1, 318, 0),  # prismarine_shard -> flint
        (410, -1, 348, 0),  # prismarine_crystals -> glowstone_dust
        (411, -1, 365, 0),  # rabbit -> chicken
        (412, -1, 366, 0),  # cooked_rabbit -> cooked_chicken
        (413, -1, 282, 0),  # rabbit_stew -> mushroom_stew
        (414, -1, 375, 0),  # rabbit_foot -> spider_eye
        (415, -1, 334, 0),  # rabbit_hide -> leather
        (416, -1, 280, 0),  # armor_stand -> stick
        (417, -1, 265, 0),  # iron_horse_armor
        (418, -1, 266, 0),  # golden_horse_armor
        (419, -1, 264, 0),  # diamond_horse_armor
        (420, -1, 287, 0),  # lead -> string
        (421, -1, 339, 0),  # name_tag -> paper
        (422, -1, 328, 0),  # command_block_minecart
        (423, -1, 363, 0),  # mutton -> beef
        (424, -1, 364, 0),  # cooked_mutton -> cooked_beef
        (425, -1, 323, 0),  # banner -> sign
        (426, -1, 264, 0),  # end_crystal
        (427, -1, 324, 0),  # spruce_door -> wooden_door
        (428, -1, 324, 0),  # birch_door
        (429, -1, 324, 0),  # jungle_door
        (430, -1, 324, 0),  # acacia_door
        (431, -1, 324, 0),  # dark_oak_door
        (432, -1, 260, 0),  # chorus_fruit
        (433, -1, 260, 0),  # chorus_fruit_popped
        (434, -1, 260, 0),  # beetroot
        (435, -1, 295, 0),  # beetroot_seeds
        (436, -1, 282, 0),  # beetroot_soup
        (437, -1, 373, 0),  # dragon_breath
        (438, -1, 373, -1), # splash_potion -> potion
        (439, -1, 262, 0),  # spectral_arrow -> arrow
        (440, -1, 262, 0),  # tipped_arrow -> arrow
        (441, -1, 373, -1), # lingering_potion -> potion
        (442, -1, 324, 0),  # shield -> wooden_door (visual fallback)
        (443, -1, 288, 0),  # elytra -> feather
        (444, -1, 333, 0),  # spruce_boat -> boat
        (445, -1, 333, 0),
        (446, -1, 333, 0),
        (447, -1, 333, 0),
        (448, -1, 333, 0),
        (449, -1, 266, 0),  # totem_of_undying -> gold_ingot
        (450, -1, 334, 0),  # shulker_shell
        (452, -1, 371, 0),  # iron_nugget -> gold_nugget
        (453, -1, 340, 0),  # knowledge_book -> book
    ])
    # Music discs (2256..2267): NewFeatures overwrote itemsList[2256..2271] with NewFeatureBedItem!
    # Map discs safely to gold_nugget (371) so they do not show as colored beds.
    for disc in range(2256, 2268):
        rules.append((disc, -1, 371, 0))

    # Validate every rule target exists in valid_items
    for src_id, src_dmg, dst_id, dst_dmg in rules:
        assert dst_id in valid_items, f"Invalid dst item {dst_id} for src {src_id}:{src_dmg}"

    return rules


def build_reverse_item_rules(
    nf_items: Dict[str, int],
) -> List[Tuple[int, int, int, int]]:
    """Native OptiCraft/NewFeatures item -> 1.8.9/1.12.2 server wire item."""
    rules: List[Tuple[int, int, int, int]] = [
        (nf_items["granite"], -1, 1, 1),
        (nf_items["polished_granite"], -1, 1, 2),
        (nf_items["diorite"], -1, 1, 3),
        (nf_items["polished_diorite"], -1, 1, 4),
        (nf_items["andesite"], -1, 1, 5),
        (nf_items["polished_andesite"], -1, 1, 6),
        (nf_items["coarse_dirt"], -1, 3, 1),
        (nf_items["podzol"], -1, 3, 2),
        (nf_items["acacia_planks"], -1, 5, 4),
        (nf_items["dark_oak_planks"], -1, 5, 5),
        (nf_items["red_sand"], -1, 12, 1),
        (nf_items["emerald_ore"], -1, 129, 0),
        (nf_items["emerald_block"], -1, 133, 0),
        (nf_items["nether_quartz_ore"], -1, 153, 0),
        (nf_items["quartz_block"], -1, 155, 0),
        (nf_items["chiseled_quartz_block"], -1, 155, 1),
        (nf_items["quartz_pillar"], -1, 155, 2),
        (nf_items["acacia_leaves"], -1, 161, 0),
        (nf_items["dark_oak_leaves"], -1, 161, 1),
        (nf_items["acacia_log"], -1, 162, 0),
        (nf_items["dark_oak_log"], -1, 162, 1),
        (nf_items["prismarine"], -1, 168, 0),
        (nf_items["prismarine_bricks"], -1, 168, 1),
        (nf_items["dark_prismarine"], -1, 168, 2),
        (nf_items["sea_lantern"], -1, 169, 0),
        (nf_items["hay_block"], -1, 170, 0),
        (nf_items["terracotta"], -1, 172, 0),
        (nf_items["coal_block"], -1, 173, 0),
        (nf_items["red_sandstone"], -1, 179, 0),
        (nf_items["chiseled_red_sandstone"], -1, 179, 1),
        (nf_items["cut_red_sandstone"], -1, 179, 2),
        (166, 0, 163, 0),   # acacia_stairs
        (166, 3, 135, 0),   # birch_stairs
        (166, 6, 164, 0),   # dark_oak_stairs
        (166, 7, 136, 0),   # jungle_stairs
        (166, 11, 134, 0),  # spruce_stairs
        (168, 7, 156, 0),   # quartz_stairs
        (168, 9, 180, 0),   # red_sandstone_stairs
        (168, 11, 128, 0),  # sandstone_stairs
    ]
    for idx, cname in enumerate(COLOR_ORDER):
        rules.append((nf_items[f"{cname}_stained_glass"], -1, 95, idx))
        rules.append((nf_items[f"{cname}_terracotta"], -1, 159, idx))
        rules.append((nf_items[f"{cname}_concrete"], -1, 251, idx))
        rules.append((nf_items[f"bed_{cname}"], -1, 355, idx))
    return rules


def emit_preflattening_cpp(
    block_table: List[int],
    item_rules: List[Tuple[int, int, int, int]],
    rev_rules: List[Tuple[int, int, int, int]],
) -> None:
    PROTO_SRC_DIR.mkdir(parents=True, exist_ok=True)
    hdr = PROTO_SRC_DIR / "PreFlatteningMappings.h"
    cpp = PROTO_SRC_DIR / "PreFlatteningMappings.cpp"

    hdr.write_text(
        """#pragma once

// Generated by tools/proto_extract.py. Do not edit manually.
// Compact pre-Flattening (1.7.10 - 1.12.2) <-> OptiCraft 105.0 mappings.

#include <cstdint>

namespace protocol
{

struct MappedBlock
{
\tuint16_t id;
\tuint8_t meta;
};

struct MappedItem
{
\tint16_t id;
\tint16_t damage;
};

// O(1) lookup for pre-Flattening block ids 0..255 and metadata 0..15.
// Guarantees zero collisions with OptiCraft NewFeatures (125..254, 300+, 2000+).
MappedBlock mapPreFlatteningBlock(uint16_t srcId, uint8_t srcMeta);

// Server -> native item mapping for pre-Flattening protocols (1.7 - 1.12.2).
MappedItem mapPreFlatteningItemToNative(int16_t srcId, int16_t srcDamage, bool (*nativeExists)(int16_t));

// Native -> server item mapping for Place / WindowClick / CreativeSetSlot.
MappedItem mapNativeItemToPreFlattening(int16_t nativeId, int16_t nativeDamage, int targetProtocol);

// 1.7 - 1.12 biome id -> native 1.2.5 biome id (0..22).
uint8_t mapBiomeTo125(int32_t srcBiome);

} // namespace protocol
""",
        encoding="utf-8",
    )

    lines = [
        '// Generated by tools/proto_extract.py. Do not edit manually.',
        '#include "PreFlatteningMappings.h"',
        '',
        '#include <cstddef>',
        '',
        'namespace protocol',
        '{',
        'namespace',
        '{',
        '',
        '// 4096 packed entries: ((nativeBlockId & 0xFFF) << 4) | (nativeMeta & 0xF).',
        'const uint16_t kPreFlatteningBlocks[4096] = {',
    ]
    for i in range(0, 4096, 16):
        chunk = ", ".join(f"0x{v:04X}" for v in block_table[i : i + 16])
        lines.append(f"\t{chunk},")
    lines.append("};")
    lines.append("")
    lines.append("struct ItemRule { int16_t srcId; int16_t srcDmg; int16_t dstId; int16_t dstDmg; };")
    lines.append("")
    lines.append("const ItemRule kItemToNative[] = {")
    for s_id, s_dmg, d_id, d_dmg in item_rules:
        lines.append(f"\t{{{s_id}, {s_dmg}, {d_id}, {d_dmg}}},")
    lines.append("};")
    lines.append("")
    lines.append("const ItemRule kNativeToServer[] = {")
    for s_id, s_dmg, d_id, d_dmg in rev_rules:
        lines.append(f"\t{{{s_id}, {s_dmg}, {d_id}, {d_dmg}}},")
    lines.append("};")
    lines.append("")
    lines.append("// Biome remap (1.7-1.12 id 0..255 -> 1.2.5 id 0..22).")
    lines.append("uint8_t mapBiomeRaw(int32_t b)")
    lines.append("{")
    lines.append("\tif (b >= 0 && b <= 22) return static_cast<uint8_t>(b);")
    lines.append("\tswitch (b)")
    lines.append("\t{")
    biome_overrides = {
        23: 21, 24: 0, 25: 3, 26: 12, 27: 4, 28: 18, 29: 4, 30: 5,
        31: 19, 32: 5, 33: 19, 34: 3, 35: 1, 36: 17, 37: 2, 38: 2,
        39: 17, 127: 9, 129: 1, 130: 2, 131: 3, 132: 4, 133: 5, 134: 6,
        140: 12, 149: 21, 151: 22, 155: 4, 156: 4, 157: 4, 158: 5,
        160: 5, 161: 5, 162: 3, 163: 2, 164: 2, 165: 2, 166: 2, 167: 2,
    }
    for src_b, dst_b in sorted(biome_overrides.items()):
        lines.append(f"\tcase {src_b}: return {dst_b};")
    lines.append("\tdefault: return 1; // Plains")
    lines.append("\t}")
    lines.append("}")
    lines.append("")
    lines.append("} // namespace")
    lines.append("")
    lines.extend([
        "MappedBlock mapPreFlatteningBlock(uint16_t srcId, uint8_t srcMeta)",
        "{",
        "\tif (srcId >= 256)",
        "\t\treturn {0, 0};",
        "\tconst uint16_t packed = kPreFlatteningBlocks[(srcId << 4) | (srcMeta & 0xF)];",
        "\treturn {static_cast<uint16_t>(packed >> 4), static_cast<uint8_t>(packed & 0xF)};",
        "}",
        "",
        "MappedItem mapPreFlatteningItemToNative(int16_t srcId, int16_t srcDamage, bool (*nativeExists)(int16_t))",
        "{",
        "\tif (srcId < 0)",
        "\t\treturn {-1, 0};",
        "\tfor (const ItemRule &r : kItemToNative)",
        "\t{",
        "\t\tif (r.srcId == srcId && (r.srcDmg < 0 || r.srcDmg == srcDamage))",
        "\t\t{",
        "\t\t\tconst int16_t dmg = r.dstDmg < 0 ? srcDamage : r.dstDmg;",
        "\t\t\tif (nativeExists == nullptr || nativeExists(r.dstId))",
        "\t\t\t\treturn {r.dstId, dmg};",
        "\t\t\tbreak;",
        "\t\t}",
        "\t}",
        "\t// Strict boundary: never leak unmapped 125..254 or >= 2000 into NewFeatures.",
        "\tif ((srcId >= 125 && srcId < 256) || srcId >= 386)",
        "\t\treturn {-1, 0};",
        "\tif (nativeExists != nullptr && !nativeExists(srcId))",
        "\t\treturn {-1, 0};",
        "\treturn {srcId, srcDamage};",
        "}",
        "",
        "MappedItem mapNativeItemToPreFlattening(int16_t nativeId, int16_t nativeDamage, int targetProtocol)",
        "{",
        "\tif (nativeId < 0)",
        "\t\treturn {-1, 0};",
        "\tfor (const ItemRule &r : kNativeToServer)",
        "\t{",
        "\t\tif (r.srcId == nativeId && (r.srcDmg < 0 || r.srcDmg == nativeDamage))",
        "\t\t{",
        "\t\t\tint16_t dstId = r.dstId;",
        "\t\t\tint16_t dstDmg = r.dstDmg < 0 ? nativeDamage : r.dstDmg;",
        "\t\t\tif (targetProtocol < 47 && dstId == 168)",
        "\t\t\t{",
        "\t\t\t\tdstId = 98; dstDmg = 0;",
        "\t\t\t}",
        "\t\t\telse if (targetProtocol < 335 && dstId == 251)",
        "\t\t\t{",
        "\t\t\t\tdstId = 159;",
        "\t\t\t}",
        "\t\t\telse if (targetProtocol < 335 && dstId == 355)",
        "\t\t\t{",
        "\t\t\t\tdstDmg = 0;",
        "\t\t\t}",
        "\t\t\treturn {dstId, dstDmg};",
        "\t\t}",
        "\t}",
        "\treturn {nativeId, nativeDamage};",
        "}",
        "",
        "uint8_t mapBiomeTo125(int32_t srcBiome)",
        "{",
        "\treturn mapBiomeRaw(srcBiome);",
        "}",
        "",
        "} // namespace protocol",
    ])
    cpp.write_text("\n".join(lines) + "\n", encoding="utf-8")


# ---------------------------------------------------------------------------
# 4. Post-Flattening (1.13..26.3) + Bedrock .ocproto builders
# ---------------------------------------------------------------------------

# Ordered protocol chain matching ViaVersion/ViaBackwards data assets
POST_FLATTENING_CHAIN = [
    ("1.13",   393, None),
    ("1.13.2", 404, "1.13.2to1.13"),
    ("1.14",   477, "1.14to1.13.2"),
    ("1.15",   573, "1.15to1.14"),
    ("1.16",   735, "1.16to1.15"),
    ("1.16.2", 751, "1.16.2to1.16"),
    ("1.17",   755, "1.17to1.16.2"),
    ("1.18",   757, "1.18to1.17"),
    ("1.19",   759, "1.19to1.18"),
    ("1.19.3", 761, "1.19.3to1.19"),
    ("1.19.4", 762, "1.19.4to1.19.3"),
    ("1.20",   763, "1.20to1.19.4"),
    ("1.20.2", 764, "1.20.2to1.20"),
    ("1.20.3", 765, "1.20.3to1.20.2"),
    ("1.20.5", 766, "1.20.5to1.20.3"),
    ("1.21",   767, "1.21to1.20.5"),
    ("1.21.2", 768, "1.21.2to1.21"),
    ("1.21.4", 769, "1.21.4to1.21.2"),
    ("1.21.5", 770, "1.21.5to1.21.4"),
    ("1.21.6", 771, "1.21.6to1.21.5"),
    ("1.21.7", 772, "1.21.7to1.21.6"),
    ("1.21.9", 773, "1.21.9to1.21.7"),
    ("1.21.11", 774, "1.21.11to1.21.9"),
    ("26.1",   775, "26.1to1.21.11"),
    ("26.2",   776, "26.2to26.1"),
    ("26.3",   777, "26.3to26.2"),
]

# Aliases where multiple protocol IDs share identical registries/blockstates
PROTOCOL_ALIASES = {
    401: "1.13.2",  # 1.13.1
    480: "1.14", 485: "1.14", 490: "1.14", 498: "1.14",  # 1.14.1..1.14.4
    575: "1.15", 578: "1.15",  # 1.15.1..1.15.2
    736: "1.16",  # 1.16.1
    753: "1.16.2", 754: "1.16.2",  # 1.16.3..1.16.5
    756: "1.17",  # 1.17.1
    758: "1.18",  # 1.18.2
    760: "1.19",  # 1.19.1/1.19.2
}


def parse_blockstate_str(bs_str: str) -> Tuple[str, Dict[str, str]]:
    if bs_str.startswith("minecraft:"):
        bs_str = bs_str[10:]
    if "[" in bs_str and bs_str.endswith("]"):
        name, prop_str = bs_str[:-1].split("[", 1)
        props: Dict[str, str] = {}
        for part in prop_str.split(","):
            if "=" in part:
                k, v = part.split("=", 1)
                props[k.strip()] = v.strip()
        return name, props
    return bs_str, {}


def _stair_meta(props: Dict[str, str]) -> int:
    facing = {"east": 0, "west": 1, "south": 2, "north": 3}.get(props.get("facing", "east"), 0)
    top = 4 if props.get("half") == "top" else 0
    return facing | top


def map_modern_name_to_native_block(
    bs_str: str,
    nf_blocks: Dict[str, int],
    props_override: Optional[Dict[str, str]] = None,
) -> Optional[Tuple[int, int]]:
    name, props = parse_blockstate_str(bs_str)
    if props_override:
        props = {str(k): str(v) for k, v in props_override.items()}

    if name in ("air", "cave_air", "void_air", "structure_void"):
        return (0, 0)
    if name == "water" or name == "flowing_water":
        lvl = props.get("level", "0")
        try:
            li = int(lvl)
        except ValueError:
            li = 0
        return (9, 0) if li == 0 else (8, li & 0xF)
    if name == "lava" or name == "flowing_lava":
        lvl = props.get("level", "0")
        try:
            li = int(lvl)
        except ValueError:
            li = 0
        return (11, 0) if li == 0 else (10, li & 0xF)
    if name == "snow" or name == "snow_layer":
        layers = props.get("layers", props.get("height", "1"))
        try:
            li = max(0, min(7, int(layers) - 1))
        except ValueError:
            li = 0
        return (78, li)

    # Bedrock / Java stair aliases with directional meta
    stair_aliases = {
        "oak_stairs": 53,
        "cobblestone_stairs": 67,
        "stone_brick_stairs": 109,
        "brick_stairs": 108,
        "nether_brick_stairs": 114,
    }
    if name in stair_aliases:
        return (stair_aliases[name], _stair_meta(props))
    if name.endswith("_stairs") and name in nf_blocks:
        return (nf_blocks[name], _stair_meta(props))

    # Native 1.2.5 single slabs & NewFeatures slabs
    slab_aliases = {
        "smooth_stone_slab": 0,
        "stone_slab": 0,
        "sandstone_slab": 1,
        "oak_slab": 2,
        "cobblestone_slab": 3,
        "brick_slab": 4,
        "stone_brick_slab": 5,
    }
    if name in slab_aliases:
        stype = props.get("type", "bottom")
        sub = slab_aliases[name]
        if stype == "double":
            return (43, sub)
        return (44, sub | (8 if stype == "top" else 0))

    if name in nf_blocks:
        return (nf_blocks[name], 0)
    aliases = {
        "stone": (1, 0),
        "grass": (2, 0),  # Bedrock name
        "grass_block": (2, 0),
        "dirt": (3, 0),
        "cobblestone": (4, 0),
        "planks": (5, 0),
        "bedrock": (7, 0),
        "sand": (12, 0),
        "gravel": (13, 0),
        "gold_ore": (14, 0),
        "iron_ore": (15, 0),
        "coal_ore": (16, 0),
        "sponge": (19, 0),
        "wet_sponge": (19, 0),
        "glass": (20, 0),
        "lapis_ore": (21, 0),
        "lapis_block": (22, 0),
        "dispenser": (23, 0),
        "sandstone": (24, 0),
        "note_block": (25, 0),
        "noteblock": (25, 0),
        "powered_rail": (27, 0),
        "detector_rail": (28, 0),
        "sticky_piston": (29, 0),
        "cobweb": (30, 0),
        "short_grass": (31, 1),
        "tall_grass": (31, 1),
        "tallgrass": (31, 1),
        "fern": (31, 2),
        "large_fern": (31, 2),
        "dead_bush": (32, 0),
        "piston": (33, 0),
        "dandelion": (37, 0),
        "poppy": (38, 0),
        "brown_mushroom": (39, 0),
        "red_mushroom": (40, 0),
        "gold_block": (41, 0),
        "iron_block": (42, 0),
        "bricks": (45, 0),
        "tnt": (46, 0),
        "bookshelf": (47, 0),
        "mossy_cobblestone": (48, 0),
        "obsidian": (49, 0),
        "torch": (50, 5),
        "fire": (51, 0),
        "spawner": (52, 0),
        "chest": (54, 2),
        "trapped_chest": (54, 2),
        "ender_chest": (54, 2),
        "redstone_wire": (55, 0),
        "diamond_ore": (56, 0),
        "diamond_block": (57, 0),
        "crafting_table": (58, 0),
        "wheat": (59, 0),
        "farmland": (60, 0),
        "furnace": (61, 2),
        "ladder": (65, 2),
        "rail": (66, 0),
        "lever": (69, 0),
        "stone_pressure_plate": (70, 0),
        "oak_pressure_plate": (72, 0),
        "redstone_ore": (73, 0),
        "redstone_torch": (76, 5),
        "stone_button": (77, 1),
        "ice": (79, 0),
        "packed_ice": (79, 0),
        "blue_ice": (79, 0),
        "cactus": (81, 0),
        "jukebox": (84, 0),
        "pumpkin": (86, 0),
        "carved_pumpkin": (86, 0),
        "soul_soil": (88, 0),
        "repeater": (93, 0),
        "red_mushroom_block": (100, 0),
        "brown_mushroom_block": (99, 0),
        "mushroom_stem": (99, 10),
        "melon": (103, 0),
        "vine": (106, 0),
        "mycelium": (110, 0),
        "nether_brick_fence": (113, 0),
        "enchanting_table": (116, 0),
        "brewing_stand": (117, 0),
        "cauldron": (118, 0),
        "end_portal": (119, 0),
        "end_portal_frame": (120, 0),
        "dragon_egg": (122, 0),
        "redstone_lamp": (124 if props.get("lit") == "true" else 123, 0),
        "redstone_block": (35, 14),
        "oak_planks": (5, 0),
        "spruce_planks": (5, 1),
        "birch_planks": (5, 2),
        "jungle_planks": (5, 3),
        "oak_log": (17, 0),
        "spruce_log": (17, 1),
        "birch_log": (17, 2),
        "jungle_log": (17, 3),
        "oak_wood": (17, 0),
        "spruce_wood": (17, 1),
        "birch_wood": (17, 2),
        "jungle_wood": (17, 3),
        "oak_leaves": (18, 0),
        "spruce_leaves": (18, 1),
        "birch_leaves": (18, 2),
        "jungle_leaves": (18, 3),
        "oak_sapling": (6, 0),
        "spruce_sapling": (6, 1),
        "birch_sapling": (6, 2),
        "jungle_sapling": (6, 3),
        "stone_bricks": (98, 0),
        "chiseled_stone_bricks": (nf_blocks["chiseled_stone_bricks"], 0),
        "cracked_stone_bricks": (nf_blocks["cracked_stone_bricks"], 0),
        "mossy_stone_bricks": (nf_blocks["mossy_stone_bricks"], 0),
        "nether_bricks": (112, 0),
        "jack_o_lantern": (91, 0),
        "lit_pumpkin": (91, 0),
        "snow_block": (80, 0),
        "clay": (82, 0),
        "sugar_cane": (83, 0),
        "netherrack": (87, 0),
        "soul_sand": (88, 0),
        "glowstone": (89, 0),
        "nether_portal": (90, 0),
        "end_stone": (121, 0),
        "oak_fence": (85, 0),
        "oak_fence_gate": (107, 0),
        "iron_bars": (101, 0),
        "glass_pane": (102, 0),
        "lily_pad": (111, 0),
        "waterlily": (111, 0),
        "oak_door": (64, 0),
        "iron_door": (71, 0),
        "oak_trapdoor": (96, 0),
        "oak_sign": (63, 0),
        "oak_wall_sign": (68, 0),
        "dirt_path": (2, 0),
        "grass_path": (2, 0),
        "deepslate_gold_ore": (14, 0),
        "deepslate_iron_ore": (15, 0),
        "deepslate_coal_ore": (16, 0),
        "deepslate_lapis_ore": (21, 0),
        "deepslate_diamond_ore": (56, 0),
        "deepslate_redstone_ore": (73, 0),
        "deepslate_emerald_ore": (nf_blocks["emerald_ore"], 0),
        "deepslate_copper_ore": (nf_blocks["copper_ore"], 0),
        "bedrock_slate": (nf_blocks["deepslate"], 0),
        "infested_deepslate": (nf_blocks["deepslate"], 0),
        "infested_stone": (1, 0),
        "infested_cobblestone": (4, 0),
        "infested_stone_bricks": (98, 0),
        "cobbled_deepslate_stairs": (nf_blocks["cobbled_deepslate"], 0),
        "polished_deepslate_stairs": (nf_blocks["polished_deepslate"], 0),
        "deepslate_brick_stairs": (nf_blocks["deepslate_bricks"], 0),
        "deepslate_tile_stairs": (nf_blocks["deepslate_tiles"], 0),
        "blackstone_stairs": (nf_blocks["blackstone"], 0),
        "polished_blackstone_stairs": (nf_blocks["polished_blackstone"], 0),
        "polished_blackstone_brick_stairs": (nf_blocks["polished_blackstone_bricks"], 0),
        "mud_brick_stairs": (nf_blocks["mud_bricks"], 0),
        "waxed_copper_block": (nf_blocks["copper_block"], 0),
        "waxed_exposed_copper": (nf_blocks["exposed_copper"], 0),
        "waxed_weathered_copper": (nf_blocks["weathered_copper"], 0),
        "waxed_oxidized_copper": (nf_blocks["oxidized_copper"], 0),
        "waxed_cut_copper": (nf_blocks["cut_copper"], 0),
        "waxed_exposed_cut_copper": (nf_blocks["exposed_cut_copper"], 0),
        "waxed_weathered_cut_copper": (nf_blocks["weathered_cut_copper"], 0),
        "waxed_oxidized_cut_copper": (nf_blocks["oxidized_cut_copper"], 0),
        "waxed_chiseled_copper": (nf_blocks["chiseled_copper"], 0),
        "waxed_exposed_chiseled_copper": (nf_blocks["exposed_chiseled_copper"], 0),
        "waxed_weathered_chiseled_copper": (nf_blocks["weathered_chiseled_copper"], 0),
        "waxed_oxidized_chiseled_copper": (nf_blocks["oxidized_chiseled_copper"], 0),
        "waxed_copper_grate": (nf_blocks["copper_grate"], 0),
        "waxed_exposed_copper_grate": (nf_blocks["exposed_copper_grate"], 0),
        "waxed_weathered_copper_grate": (nf_blocks["weathered_copper_grate"], 0),
        "waxed_oxidized_copper_grate": (nf_blocks["oxidized_copper_grate"], 0),
        "waxed_copper_bulb": (nf_blocks["copper_bulb"], 0),
        "waxed_exposed_copper_bulb": (nf_blocks["copper_bulb"], 0),
        "waxed_weathered_copper_bulb": (nf_blocks["copper_bulb"], 0),
        "waxed_oxidized_copper_bulb": (nf_blocks["copper_bulb"], 0),
        "hardened_clay": (nf_blocks["terracotta"], 0),
        "quartz_ore": (nf_blocks["nether_quartz_ore"], 0),
    }
    if name in aliases:
        return aliases[name]
    for idx, cname in enumerate(COLOR_ORDER):
        if name == f"{cname}_wool":
            return (35, idx)
        if name == f"{cname}_carpet":
            return (78, 0)
        if name == f"{cname}_bed":
            return (nf_blocks[f"bed_{cname}"], 0)
        if name == f"{cname}_concrete_powder":
            return (nf_blocks[f"{cname}_concrete"], 0)
        if name == f"{cname}_stained_glass_pane":
            return (102, 0)
        if name == f"{cname}_shulker_box":
            return (54, 2)
    return None


def map_modern_name_to_native_item(
    name: str,
    nf_blocks: Dict[str, int],
    nf_items: Dict[str, int],
) -> Optional[Tuple[int, int]]:
    if name.startswith("minecraft:"):
        name = name[10:]
    if name == "air":
        return (-1, 0)
    if name in nf_items:
        return (nf_items[name], 0)
    # Check beds (white_bed -> bed_white) and signs (birch_sign -> sign_birch)
    for idx, cname in enumerate(COLOR_ORDER):
        if name == f"{cname}_bed":
            return (nf_items[f"bed_{cname}"], 0)
        if name == f"{cname}_wool":
            return (35, idx)
        if name == f"{cname}_concrete_powder":
            return (nf_items[f"{cname}_concrete"], 0)
        if name == f"{cname}_carpet":
            return (78, 0)
    for wood in ("acacia", "bamboo", "birch", "cherry", "crimson", "dark_oak", "jungle", "mangrove", "pale_oak", "warped"):
        if name == f"{wood}_sign":
            return (nf_items[f"sign_{wood}"], 0)
    # Modern item aliases -> NewFeatures or vanilla items
    item_aliases = {
        "netherite_sword": (nf_items.get("netherite_sword", 276), 0),
        "netherite_pickaxe": (nf_items.get("netherite_pickaxe", 278), 0),
        "netherite_axe": (nf_items.get("netherite_axe", 279), 0),
        "netherite_shovel": (nf_items.get("netherite_shovel", 277), 0),
        "netherite_hoe": (nf_items.get("netherite_hoe", 293), 0),
        "netherite_helmet": (nf_items.get("netherite_helmet", 310), 0),
        "netherite_chestplate": (nf_items.get("netherite_chestplate", 311), 0),
        "netherite_leggings": (nf_items.get("netherite_leggings", 312), 0),
        "netherite_boots": (nf_items.get("netherite_boots", 313), 0),
        "copper_sword": (nf_items.get("copper_sword", 267), 0),
        "copper_pickaxe": (nf_items.get("copper_pickaxe", 257), 0),
        "copper_axe": (nf_items.get("copper_axe", 258), 0),
        "copper_shovel": (nf_items.get("copper_shovel", 256), 0),
        "copper_hoe": (nf_items.get("copper_hoe", 292), 0),
        "copper_helmet": (nf_items.get("copper_helmet", 306), 0),
        "copper_chestplate": (nf_items.get("copper_chestplate", 307), 0),
        "copper_leggings": (nf_items.get("copper_leggings", 308), 0),
        "copper_boots": (nf_items.get("copper_boots", 309), 0),
        "nautilus_shell": (348, 0),
        "totem_of_undying": (266, 0),
        "shield": (324, 0),
        "elytra": (288, 0),
        "trident": (276, 0),
        "crossbow": (261, 0),
        "spyglass": (280, 0),
    }
    if name in item_aliases:
        return item_aliases[name]
    if name.endswith("_spawn_egg"):
        return (383, 90)
    # Try mapping block-items (deepslate, copper_block, cherry_planks, etc.) via block mapper
    blk = map_modern_name_to_native_block(name, nf_blocks)
    if blk is not None and blk[0] > 0:
        bid, meta = blk
        if bid < 256 or nf_items.get(name) == bid:
            return (bid, meta)
    return None


def write_ocproto(
    out_path: Path,
    proto_id: int,
    block_states: List[int],
    items: List[Tuple[int, int]],
    name_hashes: Optional[List[Tuple[int, int]]] = None,
) -> None:
    """Writes compact binary .ocproto file:
       Header: magic 'OCPR' (4), version u16 (1), protoId u32,
               bsCount u32, itemCount u32, hashCount u32
       Body:   bsCount * u16 ((nativeBlockId << 4) | nativeMeta)
               itemCount * (i16 nativeItemId, i16 nativeDamage)
               hashCount * (u32 fnv1a_32, u16 packedBlockState) sorted by hash
    """
    hashes = sorted(name_hashes or [], key=lambda x: x[0])
    buf = bytearray()
    buf += struct.pack("<4sHIIII", b"OCPR", 1, proto_id, len(block_states), len(items), len(hashes))
    if block_states:
        buf += struct.pack(f"<{len(block_states)}H", *block_states)
    for nid, ndmg in items:
        buf += struct.pack("<hh", nid, ndmg)
    for h, packed in hashes:
        buf += struct.pack("<IH", h, packed)
    out_path.write_bytes(bytes(buf))


def write_pak_archive(out_pak: Path, files: Dict[str, bytes]) -> None:
    """Writes an MCPK v1 archive compatible with PakArchive (big-endian u32 header/table)."""
    align = 16
    keys = sorted((k.lower(), k) for k in files.keys())
    entries_meta = []
    names_buf = bytearray()
    for norm_key, orig_key in keys:
        h = 0x811C9DC5
        for ch in norm_key.encode("utf-8"):
            h ^= ch
            h = (h * 0x01000193) & 0xFFFFFFFF
        name_off = len(names_buf)
        names_buf += norm_key.encode("utf-8") + b"\x00"
        entries_meta.append([h, name_off, 0, len(files[orig_key]), orig_key])

    table_off = 32
    names_off = table_off + len(entries_meta) * 16
    data_off = ((names_off + len(names_buf)) + align - 1) & ~(align - 1)

    data_buf = bytearray()
    for em in entries_meta:
        cur_off = data_off + len(data_buf)
        em[2] = cur_off
        payload = files[em[4]]
        data_buf += payload
        pad = (align - (len(payload) % align)) % align
        if pad:
            data_buf += b"\x00" * pad

    hdr = struct.pack(
        ">4sIIIIIII",
        b"MCPK", 1, len(entries_meta), table_off, names_off, len(names_buf), align, 0
    )
    table_buf = bytearray()
    for h, name_off, d_off, sz, _ in entries_meta:
        table_buf += struct.pack(">IIII", h, name_off, d_off, sz)

    out_pak.write_bytes(hdr + bytes(table_buf) + bytes(names_buf) + b"\x00" * (data_off - (names_off + len(names_buf))) + bytes(data_buf))


def generate_post_flattening_and_bedrock(
    preflat_blocks: List[int],
    preflat_item_rules: List[Tuple[int, int, int, int]],
    valid_items: set[int],
    nf_blocks: Dict[str, int],
    nf_items: Dict[str, int],
) -> None:
    PROTO_RES_DIR.mkdir(parents=True, exist_ok=True)
    vv_zip = zipfile.ZipFile(VIA_DIR / "plugins" / "ViaVersion-5.12.3.jar")
    vb_zip = zipfile.ZipFile(VIA_DIR / "plugins" / "ViaBackwards-5.12.3.jar")
    vp_zip = zipfile.ZipFile(VIA_DIR / "extras" / "ViaProxy-3.4.14.jar")

    id_table = read_nbt_be(vv_zip.read("assets/viaversion/data/identifier-table.nbt"))
    bs13_nbt = read_nbt_be(vv_zip.read("assets/viaversion/data/blockstates-1.13.nbt"))["blockstates"]
    num_to_name_12 = json.loads(vv_zip.read("assets/viaversion/data/blockNumberToString1.12.json"))
    id12_to_13_names = json.loads(vv_zip.read("assets/viaversion/data/blockIds1.12to1.13.json"))

    # 1.13->1.12 ViaBackwards base mappings
    m13to12 = read_nbt_be(vb_zip.read("assets/viabackwards/data/mappings-1.13to1.12.nbt"))
    bs_13_to_12 = decode_via_mappings(m13to12["blockstates"])
    it_13_to_12 = decode_via_mappings(m13to12["items"])

    # 1.12 blockstate -> 1.13 name using ViaVersion's 1.12->1.13 mapping
    m12to13 = read_nbt_be(vv_zip.read("assets/viaversion/data/mappings-1.12to1.13.nbt"))
    bs_12_to_13 = decode_via_mappings(m12to13["blockstates"])

    # Build 1.13 blockstate id -> base block name
    bs_name_13: List[str] = [""] * len(bs_13_to_12)
    # First from 1.12->1.13 direct mappings + blockNumberToString1.12
    for s12, s13 in enumerate(bs_12_to_13):
        if s13 >= 0 and s13 < len(bs_name_13):
            b12 = str(s12 >> 4)
            n12 = num_to_name_12.get(b12, "")
            if n12 and not bs_name_13[s13]:
                cand = id12_to_13_names.get(n12, n12)
                if isinstance(cand, list):
                    cand = cand[0]
                bs_name_13[s13] = cand
    # Also from 1.13->1.12 fallback
    for s13, s12 in enumerate(bs_13_to_12):
        if not bs_name_13[s13] and s12 >= 0:
            n12 = num_to_name_12.get(str(s12 >> 4), "")
            if n12:
                cand = id12_to_13_names.get(n12, n12)
                if isinstance(cand, list):
                    cand = cand[0]
                bs_name_13[s13] = cand

    def map_12_item_to_native(item12_id: int, dmg12: int = 0) -> Tuple[int, int]:
        for s_id, s_dmg, d_id, d_dmg in preflat_item_rules:
            if s_id == item12_id and (s_dmg < 0 or s_dmg == dmg12):
                return (d_id, dmg12 if d_dmg < 0 else d_dmg)
        if ((item12_id >= 125 and item12_id < 256) or item12_id >= 386) or (item12_id not in valid_items):
            return (-1, 0)
        return (item12_id, dmg12)

    # Walk the ViaBackwards chain forward from 1.13 -> 26.3
    # Keep per-version:
    #   bs_to_12[sid], bs_name[sid], item_to_12[iid], item_name[iid]
    def load_ident_names(ver: str, kind: str) -> List[str]:
        fn = f"assets/viaversion/data/identifiers-{ver}.nbt"
        d = read_nbt_be(vv_zip.read(fn))
        if kind not in d:
            return []
        idxs = decode_via_mappings(d[kind])
        tbl = id_table[kind]
        return [tbl[i] if 0 <= i < len(tbl) else "" for i in idxs]

    # Build true blockstate strings for every version from 26.3 backward using ViaVersion forward mappings
    via_mappings_json = json.loads(vp_zip.read("assets/viabedrock/data/java/via_mappings.json"))
    exact_bs_strs: Dict[str, List[str]] = {"26.3": via_mappings_json["blockstates"]}
    for idx in range(len(POST_FLATTENING_CHAIN) - 1, 0, -1):
        cur_ver = POST_FLATTENING_CHAIN[idx][0]
        prev_ver = POST_FLATTENING_CHAIN[idx - 1][0]
        mv = read_nbt_be(vv_zip.read(f"assets/viaversion/data/mappings-{prev_ver}to{cur_ver}.nbt"))
        fwd_bs = decode_via_mappings(mv["blockstates"])
        cur_strs = exact_bs_strs[cur_ver]
        exact_bs_strs[prev_ver] = [
            cur_strs[t] if 0 <= t < len(cur_strs) else ""
            for t in fwd_bs
        ]

    cur_bs_12 = list(bs_13_to_12)
    cur_bs_names = list(bs_name_13)
    cur_it_12 = list(it_13_to_12)

    pak_entries: Dict[str, bytes] = {}

    for ver, proto_id, vb_name in POST_FLATTENING_CHAIN:
        if vb_name is not None:
            mb = read_nbt_be(vb_zip.read(f"assets/viabackwards/data/mappings-{vb_name}.nbt"))
            if "blockstates" in mb:
                m_bs = decode_via_mappings(mb["blockstates"])
                new_bs_12 = []
                new_bs_names = []
                for prev_id in m_bs:
                    if 0 <= prev_id < len(cur_bs_12):
                        new_bs_12.append(cur_bs_12[prev_id])
                        new_bs_names.append(cur_bs_names[prev_id])
                    else:
                        new_bs_12.append(-1)
                        new_bs_names.append("")
                cur_bs_12 = new_bs_12
                cur_bs_names = new_bs_names
            if "items" in mb:
                m_it = decode_via_mappings(mb["items"])
                new_it_12 = []
                for prev_id in m_it:
                    if 0 <= prev_id < len(cur_it_12):
                        new_it_12.append(cur_it_12[prev_id])
                    else:
                        new_it_12.append(-1)
                cur_it_12 = new_it_12

        ver_exact_strs = exact_bs_strs[ver]
        ver_block_names = load_ident_names(ver, "blocks")
        ver_item_names = load_ident_names(ver, "items")

        # Build fast 1.13+ -> native blockstate array (uint16 packed)
        # Prefer exact canonical blockstate string (resolves deepslate, copper, cherry, slabs/stairs, etc.)
        # and fall back to ViaBackwards 1.12 block id/meta mapping for vanilla blocks without exact aliases.
        out_bs: List[int] = []
        n_states = max(len(cur_bs_12), len(ver_exact_strs))
        for sid in range(n_states):
            bstr = ver_exact_strs[sid] if sid < len(ver_exact_strs) else ""
            direct = map_modern_name_to_native_block(bstr, nf_blocks) if bstr else None
            if direct is None and sid < len(cur_bs_names) and cur_bs_names[sid]:
                direct = map_modern_name_to_native_block(cur_bs_names[sid], nf_blocks)
            if direct is not None:
                packed = ((direct[0] & 0xFFF) << 4) | (direct[1] & 0xF)
            else:
                s12 = cur_bs_12[sid] if sid < len(cur_bs_12) else -1
                if 0 <= s12 < 4096:
                    packed = preflat_blocks[s12]
                else:
                    packed = 0  # air fallback
            assert (packed >> 4) in valid_items or (packed >> 4) < 4096
            out_bs.append(packed)

        # Build item array (nativeId, nativeDamage)
        out_items: List[Tuple[int, int]] = []
        for iid in range(max(len(cur_it_12), len(ver_item_names))):
            iname = ver_item_names[iid] if iid < len(ver_item_names) else ""
            direct_it = map_modern_name_to_native_item(iname, nf_blocks, nf_items) if iname else None
            if direct_it is not None:
                mapped_it = direct_it
            else:
                i12 = cur_it_12[iid] if iid < len(cur_it_12) else -1
                if i12 >= 0:
                    mapped_it = map_12_item_to_native(i12 >> 4, i12 & 0xF)
                else:
                    mapped_it = (1, 0) if iname else (-1, 0)
            if mapped_it[0] >= 0 and mapped_it[0] not in valid_items:
                mapped_it = (1, 0)
            out_items.append(mapped_it)

        # Also store block-name hash table for runtime Bedrock / modern name lookup
        name_hashes: List[Tuple[int, int]] = []
        seen_hashes = set()
        for bname in ver_block_names:
            m = map_modern_name_to_native_block(bname, nf_blocks)
            if m is not None:
                h = fnv1a_32("minecraft:" + bname)
                if h not in seen_hashes:
                    seen_hashes.add(h)
                    name_hashes.append((h, ((m[0] & 0xFFF) << 4) | (m[1] & 0xF)))

        oc_path = PROTO_RES_DIR / f"java_{proto_id}.ocproto"
        write_ocproto(oc_path, proto_id, out_bs, out_items, name_hashes if ver == "26.3" else None)
        pak_entries[f"proto/java_{proto_id}.ocproto"] = oc_path.read_bytes()

    # Bedrock .ocproto:
    # - block_states: palette table (from ViaBedrock block_palette.nbt, falling back to 4096 legacy base)
    # - items: 4096 entries indexed by (bedrockRuntimeItemId + 2048)
    # - name_hashes: sorted (uint32 network_id OR fnv1a_32("minecraft:name")) -> packedBlockState
    gs_zip = zipfile.ZipFile(VIA_DIR / "plugins" / "Geyser-Spigot.jar")
    bedrock_legacy_map = json.loads(vp_zip.read("assets/viabedrock/data/bedrock/block_legacy_id_map.json"))
    vb_palette = read_nbt_be(vp_zip.read("assets/viabedrock/data/bedrock/block_palette.nbt"))["blocks"]
    gs_palette = read_nbt_be(gs_zip.read("bedrock/block_palette.26_60.nbt"))["blocks"]

    bedrock_bs_table: List[int] = []
    bedrock_hashes: List[Tuple[int, int]] = []
    seen_bh = set()

    def resolve_bedrock_entry(entry: dict) -> int:
        bname = entry.get("name", "")
        states = entry.get("states", {})
        # Map Bedrock numeric/string state conventions to normalized keys
        norm_props: Dict[str, str] = {}
        for k, v in states.items():
            if k == "weirdo_direction" and isinstance(v, int):
                norm_props["facing"] = {0: "east", 1: "west", 2: "south", 3: "north"}.get(v & 3, "east")
            elif k == "upside_down_bit":
                norm_props["half"] = "top" if v else "bottom"
            elif k == "liquid_depth" and isinstance(v, int):
                norm_props["level"] = str(v & 0xF)
            elif k == "height" and isinstance(v, int):
                norm_props["layers"] = str(max(1, v + 1))
            else:
                norm_props[str(k)] = str(v)
        m = map_modern_name_to_native_block(bname, nf_blocks, norm_props)
        if m is not None:
            return ((m[0] & 0xFFF) << 4) | (m[1] & 0xF)
        short = bname[10:] if bname.startswith("minecraft:") else bname
        if short in bedrock_legacy_map:
            leg = bedrock_legacy_map[short]
            if 0 <= leg < 256:
                return preflat_blocks[leg << 4]
        return 0

    for entry in vb_palette:
        packed = resolve_bedrock_entry(entry)
        bedrock_bs_table.append(packed)
        net_id = entry.get("network_id", 0) & 0xFFFFFFFF
        if net_id not in seen_bh:
            seen_bh.add(net_id)
            bedrock_hashes.append((net_id, packed))
        bname = entry.get("name", "")
        if bname:
            if not bname.startswith("minecraft:"):
                bname = "minecraft:" + bname
            nh = fnv1a_32(bname)
            if nh not in seen_bh:
                seen_bh.add(nh)
                bedrock_hashes.append((nh, packed))

    # Add 1.26.60 palette network_ids as well so latest Bedrock servers resolve cleanly
    for entry in gs_palette:
        packed = resolve_bedrock_entry(entry)
        net_id = entry.get("network_id", 0) & 0xFFFFFFFF
        if net_id not in seen_bh:
            seen_bh.add(net_id)
            bedrock_hashes.append((net_id, packed))

    # Ensure legacy block IDs (< 256) and all NewFeatures names exist in Bedrock hashes
    for full_name, leg_id in bedrock_legacy_map.items():
        short_name = full_name[10:] if full_name.startswith("minecraft:") else full_name
        mapped = map_modern_name_to_native_block(short_name, nf_blocks)
        if mapped is None and 0 <= leg_id < 256:
            p = preflat_blocks[leg_id << 4]
            mapped = (p >> 4, p & 0xF)
        if mapped is not None:
            packed = ((mapped[0] & 0xFFF) << 4) | (mapped[1] & 0xF)
            h = fnv1a_32(full_name if full_name.startswith("minecraft:") else "minecraft:" + full_name)
            if h not in seen_bh:
                seen_bh.add(h)
                bedrock_hashes.append((h, packed))

    for bname, bid in nf_blocks.items():
        h = fnv1a_32(f"minecraft:{bname}")
        if h not in seen_bh:
            seen_bh.add(h)
            bedrock_hashes.append((h, ((bid & 0xFFF) << 4)))
    for bname in load_ident_names("26.3", "blocks"):
        m = map_modern_name_to_native_block(bname, nf_blocks)
        if m is not None:
            h = fnv1a_32(f"minecraft:{bname}")
            if h not in seen_bh:
                seen_bh.add(h)
                bedrock_hashes.append((h, ((m[0] & 0xFFF) << 4) | (m[1] & 0xF)))

    # Build Bedrock item table indexed by (item_id + 2048) within [0..4095]
    bedrock_items: List[Tuple[int, int]] = [(-1, 0)] * 4096
    for src_items_bytes in (
        vp_zip.read("assets/viabedrock/data/bedrock/runtime_item_states.json"),
        gs_zip.read("bedrock/runtime_item_states.26_60.json"),
    ):
        for ent in json.loads(src_items_bytes):
            bid = int(ent["id"])
            slot_idx = bid + 2048
            if 0 <= slot_idx < 4096 and bedrock_items[slot_idx][0] < 0:
                m_it = map_modern_name_to_native_item(ent["name"], nf_blocks, nf_items)
                if m_it is not None:
                    bedrock_items[slot_idx] = m_it if (m_it[0] < 0 or m_it[0] in valid_items) else (1, 0)
                else:
                    bedrock_items[slot_idx] = (1, 0)

    bedrock_path = PROTO_RES_DIR / "bedrock.ocproto"
    write_ocproto(bedrock_path, 0xBED20C00, bedrock_bs_table, bedrock_items, bedrock_hashes)
    pak_entries["proto/bedrock.ocproto"] = bedrock_path.read_bytes()

    write_pak_archive(PROTO_RES_DIR / "proto.pak", pak_entries)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--verify", action="store_true", help="Verify generated tables and check zero collisions")
    ap.add_argument("--verify-only", action="store_true", help="Skip asset regeneration and verify existing outputs")
    args = ap.parse_args()

    valid_blocks, valid_items, nf_blocks, nf_items = parse_opticraft_registry()
    print(f"OptiCraft registry: {len(valid_blocks)} blocks, {len(valid_items)} items, {len(nf_blocks)} NewFeatures blocks")

    preflat_blocks = build_preflattening_block_table(nf_blocks)
    preflat_item_rules = build_preflattening_item_rules(valid_items, nf_blocks, nf_items)
    rev_item_rules = build_reverse_item_rules(nf_items)

    # Collision check: every mapped preflat block must be in valid_blocks!
    for idx, packed in enumerate(preflat_blocks):
        nb = packed >> 4
        if nb not in valid_blocks:
            raise AssertionError(f"Unregistered native block id {nb} from src {idx>>4}:{idx&0xF}")
    # Check 1.8 collision blocks never leak raw into NewFeatures
    assert (preflat_blocks[166 << 4] >> 4) == 20, "Barrier (166) must not hit stair_display_0!"
    assert (preflat_blocks[170 << 4] >> 4) == nf_blocks["hay_block"], "Hay block (170) must not hit cinnabar!"
    assert (preflat_blocks[127 << 4] >> 4) == 0, "Cocoa (127) must not hit bed_orange!"

    if not args.verify_only:
        emit_preflattening_cpp(preflat_blocks, preflat_item_rules, rev_item_rules)
        print(f"Generated {PROTO_SRC_DIR / 'PreFlatteningMappings.h'} and .cpp")

        if VIA_DIR.exists():
            generate_post_flattening_and_bedrock(preflat_blocks, preflat_item_rules, valid_items, nf_blocks, nf_items)
            pak_sz = (PROTO_RES_DIR / "proto.pak").stat().st_size
            print(f"Generated {len(POST_FLATTENING_CHAIN)} Java .ocproto + bedrock.ocproto; proto.pak = {pak_sz} bytes")
        else:
            print(f"WARNING: VIA_PLUGINS_DIR {VIA_DIR} not found; skipped .ocproto generation")

    if args.verify or args.verify_only:
        # Verify proto.pak magic and sample .ocproto lookup
        pak_bytes = (PROTO_RES_DIR / "proto.pak").read_bytes()
        assert pak_bytes[:4] == b"MCPK"
        for proto_id in (393, 751, 755, 764, 767, 777):
            p = PROTO_RES_DIR / f"java_{proto_id}.ocproto"
            raw = p.read_bytes()
            magic, ver, pid, bsc, itc, hc = struct.unpack("<4sHIIII", raw[:22])
            assert magic == b"OCPR" and ver == 1 and pid == proto_id and bsc > 5000
            # Verify state 0 = air (0), state 1 = stone (1<<4 = 16)
            s0, s1 = struct.unpack("<HH", raw[22:26])
            assert s0 == 0 and s1 == (1 << 4), (proto_id, s0, s1)
            # Every mapped block/item must exist in valid_blocks / valid_items
            bs_vals = struct.unpack(f"<{bsc}H", raw[22 : 22 + 2 * bsc])
            for packed in bs_vals:
                assert (packed >> 4) in valid_blocks, f"Unregistered block {packed>>4} in java_{proto_id}"
        # Verify bedrock.ocproto + deepslate/copper hashes
        b_raw = (PROTO_RES_DIR / "bedrock.ocproto").read_bytes()
        magic, ver, pid, bsc, itc, hc = struct.unpack("<4sHIIII", b_raw[:22])
        assert magic == b"OCPR" and ver == 1 and pid == 0xBED20C00 and bsc > 5000 and hc > 1000
        hash_off = 22 + 2 * bsc + 4 * itc
        hash_map = {}
        for i in range(hc):
            h, pk = struct.unpack("<IH", b_raw[hash_off + 6 * i : hash_off + 6 * (i + 1)])
            hash_map[h] = pk >> 4
        for nf_name in ("deepslate", "copper_block", "blackstone", "cherry_planks"):
            assert hash_map.get(fnv1a_32(f"minecraft:{nf_name}")) == nf_blocks[nf_name], nf_name
        print("Verification PASS")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
