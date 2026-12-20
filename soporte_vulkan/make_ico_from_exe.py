"""Extrae el primer grupo de iconos de un EXE a un .ico (para el lanzador)."""
import ctypes, struct, sys
from ctypes import wintypes

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
ENUMNAME = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HMODULE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)
k32.LoadLibraryExW.restype = wintypes.HMODULE
k32.LoadLibraryExW.argtypes = [wintypes.LPCWSTR, wintypes.HANDLE, wintypes.DWORD]
k32.EnumResourceNamesW.argtypes = [wintypes.HMODULE, ctypes.c_void_p, ENUMNAME, ctypes.c_void_p]
k32.FindResourceExW.restype = ctypes.c_void_p
k32.FindResourceExW.argtypes = [wintypes.HMODULE, ctypes.c_void_p, ctypes.c_void_p, wintypes.WORD]
k32.LoadResource.restype = ctypes.c_void_p
k32.LoadResource.argtypes = [wintypes.HMODULE, ctypes.c_void_p]
k32.LockResource.restype = ctypes.c_void_p
k32.LockResource.argtypes = [ctypes.c_void_p]
k32.SizeofResource.restype = wintypes.DWORD
k32.SizeofResource.argtypes = [wintypes.HMODULE, ctypes.c_void_p]
k32.FreeLibrary.argtypes = [wintypes.HMODULE]

exe, out = sys.argv[1], sys.argv[2]
h = k32.LoadLibraryExW(exe, None, 0x2 | 0x20)
if not h: raise SystemExit("LoadLibraryEx fallo")
groups = []
def on_name(mod, typ, name, _):
    groups.append(name)
    return False
k32.EnumResourceNamesW(h, ctypes.c_void_p(14), ENUMNAME(on_name), None)
if not groups: raise SystemExit("sin RT_GROUP_ICON")
name = groups[0]
def load(typ, nm):
    res = k32.FindResourceExW(h, ctypes.c_void_p(typ), ctypes.c_void_p(nm), 0x409)
    if not res: raise SystemExit("FindResourceEx fallo %s %s" % (typ, nm))
    size = k32.SizeofResource(h, res)
    ptr = k32.LockResource(k32.LoadResource(h, res))
    return ctypes.string_at(ptr, size)
grp = load(14, name)
count = struct.unpack_from("<H", grp, 4)[0]
entries = []
images = []
for i in range(count):
    w, hh, colors, res, planes, bpp, size, rid = struct.unpack_from("<BBBBHHIH", grp, 6 + 14 * i)
    if len(entries) == 0:
        # cabecera ICO + directorio de una entrada (se rellena luego)
        pass
    entries.append([w, hh, colors, res, planes, bpp, size, rid])
    images.append(load(3, rid))
k32.FreeLibrary(h)
head = struct.pack("<HHH", 0, 1, count)
off = 6 + 16 * count
dirs = b""; data = b""
for e, img in zip(entries, images):
    w, hh, colors, res, planes, bpp, size, rid = e
    dirs += struct.pack("<BBBBHHII", w, hh, colors, res, planes, bpp, len(img), off + len(data))
    data += img
open(out, "wb").write(head + dirs + data)
print("ico escrito:", out, "entradas:", count)
