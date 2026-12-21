#!/usr/bin/env python3
"""T31: Quita el limite de ping (<=300 ms) y la ocultacion inicial del boton
JOIN en la lista de servidores de MenuCommunity (codigo recompilado).

Dos puntos exactos en UnityRecomp/build/LAC/recomp_gen:
1. MenuCommunity::ShowServerPing (f_153ac28, recomp_003.cpp):
   153ae60/153ae64 calculan `(unsigned)ping < 301` para GameObject::SetActive
   del boton JOIN, ocultandolo si ping > 300 o ping < 0 ("X"). Se cambia a 1.
2. MenuCommunity/<GetServers>d__78::MoveNext (f_153f5f4, recomp_000.cpp):
   15407b4 llama a GameObject::SetActive(false) en el boton JOIN de cada
   servidor normal mientras espera el primer ping. Se cambia a 1.

Uso:
    python3 UnityRecomp/tools/patch_server_list.py [--check]
"""
from __future__ import annotations

import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
GEN = HERE.parent / "build" / "LAC" / "recomp_gen"

PATCHES = [
    (
        "recomp_003.cpp",
        "MenuCommunity::ShowServerPing (ping < 301 gate)",
        (
            "    // 153ae64: cset w1, lo\r\n"
            "    c.x[1] = uint32_t(!c.c ? 1 : 0);"
        ),
        (
            "    // 153ae64: cset w1, lo  [T31: always show JOIN regardless of ping]\r\n"
            "    c.x[1] = uint32_t(1u);"
        ),
    ),
    (
        "recomp_000.cpp",
        "MenuCommunity/<GetServers>d__78::MoveNext (initial JOIN SetActive(false))",
        (
            "    // 15407b4: mov w1, wzr\r\n"
            "    c.x[1] = uint32_t(0u);\r\n"
            "    // 15407b8: mov x2, xzr\r\n"
            "    c.x[2] = uint64_t(0ull);\r\n"
            "    // 15407bc: bl #0x2a0bca8"
        ),
        (
            "    // 15407b4: mov w1, wzr  [T31: show JOIN immediately before ping]\r\n"
            "    c.x[1] = uint32_t(1u);\r\n"
            "    // 15407b8: mov x2, xzr\r\n"
            "    c.x[2] = uint64_t(0ull);\r\n"
            "    // 15407bc: bl #0x2a0bca8"
        ),
    ),
]


def main() -> int:
    check_only = "--check" in sys.argv[1:]
    status = 0
    for filename, desc, old, new in PATCHES:
        path = GEN / filename
        if not path.is_file():
            print(f"MISSING: {path}")
            return 2
        raw = path.read_bytes().decode("utf-8")
        # Support LF files just in case
        old_use, new_use = old, new
        if "\r\n" not in raw:
            old_use = old.replace("\r\n", "\n")
            new_use = new.replace("\r\n", "\n")
        if new_use in raw:
            print(f"ALREADY PATCHED: {filename} ({desc})")
            continue
        count = raw.count(old_use)
        if count != 1:
            print(f"ERROR: expected 1 match in {filename} ({desc}), got {count}")
            status = 1
            continue
        if check_only:
            print(f"UNPATCHED: {filename} ({desc})")
            status = 1
            continue
        updated = raw.replace(old_use, new_use, 1)
        path.write_bytes(updated.encode("utf-8"))
        print(f"PATCHED: {filename} ({desc})")
    return status


if __name__ == "__main__":
    raise SystemExit(main())
