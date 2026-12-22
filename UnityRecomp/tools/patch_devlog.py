#!/usr/bin/env python3
"""T33: Insert reproducible developer-console hooks into generated LAC sources.

Adds calls to lac_devlog_chat() and lac_devlog_connect() (implemented in
recomp/winbuild/pc_input.cpp) without touching recomp_bridge.h so only the
four affected translation units are recompiled.

Targets:
  - recomp_001.cpp: PlayerKillFeed::ShowChat (f_1678f0c)      -> IN chat
  - recomp_047.cpp: PlayerKillFeed::SendChat (f_1679dac)      -> OUT chat
  - recomp_088.cpp: kcp2k.KcpClient::Connect (f_247b994)      -> KCP ip:port
  - recomp_093.cpp: MenuCommunity::JoinServer (f_153b0c8)     -> JOIN ip:port

Usage:
  python3 tools/patch_devlog.py          # apply patches (idempotent)
  python3 tools/patch_devlog.py --check  # exit 0 if all patches are present
"""
from __future__ import annotations

import argparse
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1] / "build" / "LAC" / "recomp_gen"

PATCHES = [
    {
        "file": "recomp_001.cpp",
        "name": "PlayerKillFeed::ShowChat",
        "decl": 'extern "C" void lac_devlog_chat(const char* kind, uint64_t il2cppStr);',
        "old": (
            "// PlayerKillFeed::ShowChat\n"
            "void f_1678f0c(Ctx& c)\n"
            "{\n"
            "    // 1678f0c: sub sp, sp, #0x80\n"
        ),
        "new": (
            'extern "C" void lac_devlog_chat(const char* kind, uint64_t il2cppStr);\n'
            "// PlayerKillFeed::ShowChat\n"
            "void f_1678f0c(Ctx& c)\n"
            "{\n"
            '    lac_devlog_chat("IN", c.x[1]);\n'
            "    // 1678f0c: sub sp, sp, #0x80\n"
        ),
        "marker": 'lac_devlog_chat("IN", c.x[1]);',
    },
    {
        "file": "recomp_047.cpp",
        "name": "PlayerKillFeed::SendChat",
        "old": (
            "// PlayerKillFeed::SendChat\n"
            "void f_1679dac(Ctx& c)\n"
            "{\n"
            "    // 1679dac: sub sp, sp, #0x60\n"
        ),
        "new": (
            'extern "C" void lac_devlog_chat(const char* kind, uint64_t il2cppStr);\n'
            "// PlayerKillFeed::SendChat\n"
            "void f_1679dac(Ctx& c)\n"
            "{\n"
            '    lac_devlog_chat("OUT", c.x[1]);\n'
            "    // 1679dac: sub sp, sp, #0x60\n"
        ),
        "marker": 'lac_devlog_chat("OUT", c.x[1]);',
    },
    {
        "file": "recomp_088.cpp",
        "name": "kcp2k.KcpClient::Connect",
        "decl_target": "// kcp2k.KcpClient::Connect\nvoid f_247b994(Ctx& c)\n{\n",
        "decl_repl": (
            'extern "C" void lac_devlog_connect(const char* proto, uint64_t il2cppStr, uint32_t port);\n'
            "// kcp2k.KcpClient::Connect\n"
            "void f_247b994(Ctx& c)\n"
            "{\n"
            '    lac_devlog_connect("KCP", c.x[1], uint32_t(c.x[2]));\n'
        ),
        "marker": 'lac_devlog_connect("KCP", c.x[1], uint32_t(c.x[2]));',
    },
    {
        "file": "recomp_093.cpp",
        "name": "MenuCommunity::JoinServer",
        "old": (
            "// MenuCommunity::JoinServer\n"
            "void f_153b0c8(Ctx& c)\n"
            "{\n"
            "    // 153b0c8: stp x30, x23, [sp, #-0x30]!\n"
        ),
        "new": (
            'extern "C" void lac_devlog_connect(const char* proto, uint64_t il2cppStr, uint32_t port);\n'
            "// MenuCommunity::JoinServer\n"
            "void f_153b0c8(Ctx& c)\n"
            "{\n"
            '    lac_devlog_connect("JOIN", c.x[1], uint32_t(c.x[2]));\n'
            "    // 153b0c8: stp x30, x23, [sp, #-0x30]!\n"
        ),
        "marker": 'lac_devlog_connect("JOIN", c.x[1], uint32_t(c.x[2]));',
    },
]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true", help="only verify patches")
    args = parser.parse_args()

    missing = 0
    changed = 0
    for patch in PATCHES:
        path = ROOT / patch["file"]
        raw = path.read_bytes()
        newline = b"\r\n" if b"\r\n" in raw else b"\n"
        text = raw.decode("utf-8").replace("\r\n", "\n")

        if patch["marker"] in text:
            print(f"OK (already patched): {patch['file']} ({patch['name']})")
            continue

        if args.check:
            print(f"MISSING: {patch['file']} ({patch['name']})")
            missing += 1
            continue

        old = patch.get("old") or patch["decl_target"]
        new = patch.get("new") or patch["decl_repl"]
        count = text.count(old)
        if count != 1:
            print(
                f"ERROR: expected 1 match for {patch['name']} in {patch['file']}, found {count}",
                file=sys.stderr,
            )
            return 1

        updated = text.replace(old, new, 1)
        out = updated.encode("utf-8")
        if newline == b"\r\n":
            out = out.replace(b"\n", b"\r\n")
        path.write_bytes(out)
        print(f"PATCHED: {patch['file']} ({patch['name']})")
        changed += 1

    if args.check:
        return 1 if missing else 0
    print(f"Done: {changed} file(s) patched.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
