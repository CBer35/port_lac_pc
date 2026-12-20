"""Parchea UnityPlayer.dll (Unity 6000.3.18f1) para el port PC de LAC.

1) Tabla de preferencia de tipos de dispositivo Vulkan (offset 0x1f6be20):
   Unity ordena los tipos de dispositivo Vulkan con la tabla {2,1,3,0}
   (discrete, integrated, virtual, other) y descarta los dispositivos de tipo 4
   (CPU), que es lo que reporta SwiftShader. Cambiando el cuarto valor 0 -> 4 la
   tabla queda {2,1,3,4}: se sigue prefiriendo cualquier GPU hardware (2,1,3)
   antes que SwiftShader (4), pero SwiftShader pasa la deteccion cuando no hay GPU.

2) Red de seguridad en la espera de presentacion (offset 0x8db52f):
   GfxDeviceVK::WaitForPresentationImpl llama vkWaitForFences con timeout
   infinito (mov QWORD PTR [rsp+0x20], -1 en RVA 0x8dc12f, justo antes del
   call en RVA 0x8dc13b) y no comprueba el retorno. Si el driver Intel
   (igvk64) nunca senaliza esa fence, el hilo principal queda colgado para
   siempre. Se sustituye el -1 por 2.000.000.000 ns (2 s, 0x77359400): es el
   mayor valor positivo que cabe en el inmediato con signo de la instruccion
   (mov qword [rsp+0x20], imm32).

   IMPORTANTE: no usar timeouts cortos (la version anterior uso 100 ms y
   provoco texturas negras/ruido y parpadeo). La espera es la sincronizacion
   de frames en vuelo: si vence mientras la GPU aun usa los recursos del frame
   anterior, Unity los reutiliza y corrompe texturas/geometria. Con 2 s solo
   se dispara ante un cuelgue real del driver, no en hitches normales de carga
   o compilacion de shaders; convierte el cuelgue infinito en un corte acotado.

Uso:
    python patch_unityplayer.py <ruta\\UnityPlayer.dll>
    python patch_unityplayer.py --check <ruta\\UnityPlayer.dll>
"""
import struct
import sys

TABLE_KNOWN = 0x1F6BE20
TABLE_ORIGINAL = struct.pack("<4I", 2, 1, 3, 0)
TABLE_PATCHED = struct.pack("<4I", 2, 1, 3, 4)

FENCE_KNOWN = 0x8DB52F
FENCE_TIMEOUT_OLD_NS = 100_000_000   # parche anterior (2026-12-20): corrupto
FENCE_TIMEOUT_NS = 2_000_000_000     # maximo imm32 positivo: 2 s
FENCE_PREFIX = bytes.fromhex("48c7442420")
FENCE_ORIGINAL = FENCE_PREFIX + b"\xff\xff\xff\xff"
FENCE_LEGACY = FENCE_PREFIX + struct.pack("<i", FENCE_TIMEOUT_OLD_NS)
FENCE_PATCHED = FENCE_PREFIX + struct.pack("<i", FENCE_TIMEOUT_NS)


def find_all(data, needle):
    out = []
    i = 0
    while True:
        i = data.find(needle, i)
        if i < 0:
            return out
        out.append(i)
        i += 1


def main():
    args = sys.argv[1:]
    check = False
    if args and args[0] == "--check":
        check = True
        args = args[1:]
    if len(args) != 1:
        raise SystemExit(__doc__)
    path = args[0]
    original = open(path, "rb").read()
    data = bytearray(original)
    changed = []

    # --- 1) Tabla de dispositivos Vulkan ---
    if data[TABLE_KNOWN:TABLE_KNOWN + 16] == TABLE_PATCHED:
        table_state = "tabla Vulkan ya parcheada en 0x%x" % TABLE_KNOWN
    else:
        offs = find_all(bytes(data), TABLE_ORIGINAL)
        if len(offs) != 1:
            raise SystemExit("ERROR: se esperaba 1 patron {2,1,3,0}, encontrados %d: %s" %
                             (len(offs), [hex(x) for x in offs]))
        off = offs[0]
        if check:
            table_state = "tabla Vulkan SIN parchear (patron en 0x%x)" % off
        else:
            data[off:off + 16] = TABLE_PATCHED
            changed.append("tabla Vulkan 0x%x: {2,1,3,0} -> {2,1,3,4}" % off)
            table_state = changed[-1]

    # --- 2) Timeout de vkWaitForFences en WaitForPresentationImpl ---
    current = bytes(data[FENCE_KNOWN:FENCE_KNOWN + len(FENCE_PATCHED)])
    if current == FENCE_PATCHED:
        fence_state = "timeout de presentacion ya parcheado (2000 ms) en 0x%x" % FENCE_KNOWN
    elif current in (FENCE_ORIGINAL, FENCE_LEGACY):
        # La llamada a vkWaitForFences debe seguir justo despues (call [rip+...]):
        # 9 B del mov + 3 B de mov edx,r9d + ff 15.
        if data[FENCE_KNOWN + len(FENCE_PREFIX) + 4 + 3:FENCE_KNOWN + len(FENCE_PREFIX) + 4 + 5] != b"\xff\x15":
            raise SystemExit("ERROR: no se encontro el call a vkWaitForFences tras 0x%x" % FENCE_KNOWN)
        if check:
            if current == FENCE_ORIGINAL:
                fence_state = "timeout de presentacion SIN parchear (-1) en 0x%x" % FENCE_KNOWN
            else:
                fence_state = ("timeout de presentacion OBSOLETO (100 ms, corrompe texturas) "
                               "en 0x%x; ejecutar sin --check para poner 2000 ms" % FENCE_KNOWN)
        else:
            data[FENCE_KNOWN:FENCE_KNOWN + len(FENCE_PATCHED)] = FENCE_PATCHED
            if current == FENCE_ORIGINAL:
                what = "-1 -> 2000000000 ns (2000 ms)"
            else:
                what = "100 ms -> 2000000000 ns (2000 ms)"
            changed.append("timeout presentacion 0x%x: %s" % (FENCE_KNOWN, what))
            fence_state = changed[-1]
    elif current.startswith(FENCE_PREFIX):
        imm = struct.unpack_from("<i", current, len(FENCE_PREFIX))[0]
        raise SystemExit("ERROR: timeout inesperado en 0x%x: %d ns (%s); no se modifica" %
                         (FENCE_KNOWN, imm, current.hex()))
    else:
        raise SystemExit("ERROR: bytes inesperados en 0x%x: %s" %
                         (FENCE_KNOWN, data[FENCE_KNOWN:FENCE_KNOWN + 16].hex()))

    if check:
        print("UnityPlayer: " + table_state)
        print("UnityPlayer: " + fence_state)
        ok = "SIN parchear" not in table_state and "OBSOLETO" not in fence_state
        return 0 if ok else 1

    if changed:
        open(path, "wb").write(data)
    for line in changed:
        print("Parcheado UnityPlayer.dll: " + line)
    if not changed:
        print("UnityPlayer.dll ya estaba parcheado (tabla Vulkan + timeout 2000 ms)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
