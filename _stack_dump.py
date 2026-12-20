"""Vuelca RIP/RSP y la pila del hilo principal de LACGame.exe (para diagnosticar cuelgues).

Uso: python.exe -I _stack_dump.py [pid] [--samples N] [--interval-ms M] [--raw]

- Sin pid: busca la ventana UnityWndClass visible y usa el proceso que la posee.
- --samples N: toma N muestras del hilo principal (util si el bloqueo cambia de sitio).
- --raw: ademas del StackWalk64, escanea la pila en busca de direcciones de modulos
  (solo en la primera muestra).
- Los simbolos de GameAssembly.map se traducen a nombre C# usando methods.json
  (cache en logs/recomp_names.json).
"""
import sys, os, ctypes, bisect, json, re, struct, time
from ctypes import wintypes

ROOT = os.path.dirname(os.path.abspath(__file__))
RUN = os.path.join(ROOT, 'UnityRecomp', 'run', 'LAC')
BUILD = os.path.join(ROOT, 'UnityRecomp', 'build', 'LAC')
MAP = os.path.join(BUILD, 'GameAssembly.map')
METHODS = os.path.join(ROOT, 'UnityRecomp', 'jogos', 'LAC', 'methods.json')
NAMES_CACHE = os.path.join(ROOT, 'logs', 'recomp_names.json')

k32 = ctypes.WinDLL('kernel32', use_last_error=True)
k32.OpenProcess.restype = wintypes.HANDLE
k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
k32.CloseHandle.argtypes = [wintypes.HANDLE]
k32.ReadProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p,
                                  ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
k32.ReadProcessMemory.restype = wintypes.BOOL
user32 = ctypes.WinDLL('user32', use_last_error=True)
user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
user32.GetWindowThreadProcessId.restype = wintypes.DWORD
user32.IsHungAppWindow.argtypes = [wintypes.HWND]

class THREADENTRY32(ctypes.Structure):
    _fields_ = [('dwSize', wintypes.DWORD), ('cntUsage', wintypes.DWORD), ('th32ThreadID', wintypes.DWORD),
                ('th32OwnerProcessID', wintypes.DWORD), ('tpBasePri', wintypes.LONG),
                ('tpDeltaPri', wintypes.LONG), ('dwFlags', wintypes.DWORD)]

class MODULEENTRY32W(ctypes.Structure):
    _fields_ = [('dwSize', wintypes.DWORD), ('th32ModuleID', wintypes.DWORD), ('th32ProcessID', wintypes.DWORD),
                ('GlblcntUsage', wintypes.DWORD), ('ProccntUsage', wintypes.DWORD),
                ('modBaseAddr', ctypes.c_void_p), ('modBaseSize', wintypes.DWORD),
                ('hModule', wintypes.HMODULE), ('szModule', wintypes.WCHAR * 256),
                ('szExePath', wintypes.WCHAR * 260)]

k32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
k32.Thread32First.argtypes = [wintypes.HANDLE, ctypes.POINTER(THREADENTRY32)]
k32.Thread32Next.argtypes = [wintypes.HANDLE, ctypes.POINTER(THREADENTRY32)]
k32.Module32FirstW.argtypes = [wintypes.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
k32.Module32NextW.argtypes = [wintypes.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
k32.OpenThread.restype = wintypes.HANDLE
k32.OpenThread.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
k32.SuspendThread.argtypes = [wintypes.HANDLE]
k32.ResumeThread.argtypes = [wintypes.HANDLE]
k32.GetThreadContext.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
k32.GetThreadTimes.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p,
                               ctypes.POINTER(ctypes.c_uint64), ctypes.POINTER(ctypes.c_uint64)]


def load_recomp_names():
    """f_<rva> -> firma C# (p.ej. 'PlayerOrbitCamera::LateUpdate()')."""
    try:
        if os.path.exists(NAMES_CACHE) and os.path.getmtime(NAMES_CACHE) >= os.path.getmtime(METHODS):
            with open(NAMES_CACHE, encoding='utf-8') as f:
                return json.load(f)
        with open(METHODS, encoding='utf-8') as f:
            methods = json.load(f)
        names = {}
        for m in methods:
            try:
                names['f_%x' % int(m['addr'])] = m.get('sig') or m.get('name') or ''
            except (KeyError, TypeError, ValueError):
                continue
        os.makedirs(os.path.dirname(NAMES_CACHE), exist_ok=True)
        with open(NAMES_CACHE, 'w', encoding='utf-8') as f:
            json.dump(names, f)
        return names
    except Exception as e:
        print('names error', e)
        return {}


def load_map():
    syms = []
    try:
        with open(MAP, encoding='utf-8', errors='replace') as f:
            for line in f:
                p = line.split()
                if len(p) >= 4 and p[2].startswith('000000018'):
                    try:
                        addr = int(p[2], 16) - 0x180000000
                    except ValueError:
                        continue
                    m = re.match(r'\?([^@]+)@', p[1])
                    nm = m.group(1) if m else p[1].lstrip('?')
                    syms.append((addr, nm))
    except OSError as e:
        print('map error', e)
    syms.sort()
    return syms


def sym_for(syms, addrs, rva):
    i = bisect.bisect_right(addrs, rva) - 1
    if i < 0:
        return None
    a, name = syms[i]
    if rva - a > 0x200000:
        return None
    return '%s+0x%x' % (name, rva - a) if rva != a else name


def describe(v, mods, syms, saddrs, names):
    for base, size, name, path in mods:
        if base <= v < base + size:
            if name.lower() == 'gameassembly.dll':
                sym = sym_for(syms, saddrs, v - base)
                if not sym:
                    return 'GameAssembly+rva 0x%x' % (v - base)
                fname = sym.split('+')[0]
                label = names.get(fname)
                return 'GameAssembly!%s%s' % (sym, ' (%s)' % label if label else '')
            return '%s+0x%x' % (name, v - base)
    return None


def get_unity_window(pid=None):
    """Devuelve (hwnd, pid) de la ventana UnityWndClass visible (de pid si se Indica)."""
    found = []
    EnumProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    u = ctypes.windll.user32
    def cb(h, l):
        q = wintypes.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(q))
        if q.value and (pid is None or q.value == pid) and u.IsWindowVisible(h):
            b = ctypes.create_unicode_buffer(64)
            u.GetClassNameW(h, b, 64)
            if b.value == 'UnityWndClass':
                found.append((h, q.value))
        return True
    u.EnumWindows(EnumProc(cb), 0)
    return found[0] if found else (None, None)


def get_hung_hwnd(pid):
    return get_unity_window(pid)[0]


def modules(pid):
    out = []
    snap = k32.CreateToolhelp32Snapshot(0x8 | 0x10, pid)
    if snap == wintypes.HANDLE(-1).value:
        return out
    me = MODULEENTRY32W(); me.dwSize = ctypes.sizeof(me)
    ok = k32.Module32FirstW(snap, ctypes.byref(me))
    while ok:
        out.append((me.modBaseAddr or 0, me.modBaseSize or 0, me.szModule, me.szExePath))
        ok = k32.Module32NextW(snap, ctypes.byref(me))
    k32.CloseHandle(snap)
    return out


def pick_thread(pid, hwnd):
    if hwnd:
        tid = user32.GetWindowThreadProcessId(hwnd, None)
        if tid:
            return tid
    # Fallback: first thread in the process (main thread is created first).
    snap = k32.CreateToolhelp32Snapshot(0x4, pid)
    best = None
    if snap != wintypes.HANDLE(-1).value:
        te = THREADENTRY32(); te.dwSize = ctypes.sizeof(te)
        ok = k32.Thread32First(snap, ctypes.byref(te))
        if ok:
            best = te.th32ThreadID
        k32.CloseHandle(snap)
    return best


class StackWalker:
    """Envuelve dbghelp; inicializa una sola vez y camina la pila N veces."""

    def __init__(self, hproc):
        self.hproc = hproc
        self.dbg = None
        try:
            self.dbg = ctypes.WinDLL('dbghelp', use_last_error=True)
        except OSError as e:
            print('dbghelp unavailable:', e)
            return
        dbg = self.dbg
        self.READCB = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HANDLE, ctypes.c_uint64,
                                         ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD))
        self.FUNCCB = ctypes.WINFUNCTYPE(ctypes.c_void_p, wintypes.HANDLE, ctypes.c_uint64)
        self.BASECB = ctypes.WINFUNCTYPE(ctypes.c_uint64, wintypes.HANDLE, ctypes.c_uint64)
        k32_ = k32
        def read_cb(h, addr, buf, size, nread):
            got = ctypes.c_size_t(0)
            ok = k32_.ReadProcessMemory(h, ctypes.c_void_p(addr), buf, size, ctypes.byref(got))
            if nread:
                try: nread[0] = got.value
                except Exception: pass
            return 1 if ok else 0
        def func_cb(h, addr):
            try:
                fn = dbg.SymFunctionTableAccess64
                fn.restype = ctypes.c_void_p
                fn.argtypes = [wintypes.HANDLE, ctypes.c_uint64]
                ptr = fn(h, addr)
                return ptr
            except Exception as e:
                print('SymFunctionTableAccess64 error:', e)
                return None
        def base_cb(h, addr):
            try:
                fn = dbg.SymGetModuleBase64
                fn.restype = ctypes.c_uint64
                fn.argtypes = [wintypes.HANDLE, ctypes.c_uint64]
                return fn(h, addr)
            except Exception as e:
                print('SymGetModuleBase64 error:', e)
                return 0
        self.rcb = self.READCB(read_cb)
        self.fcb = self.FUNCCB(func_cb)
        self.bcb = self.BASECB(base_cb)
        try:
            dbg.SymSetOptions(0x00000002 | 0x00000010 | 0x00000001)  # UNDNAME|LOAD_LINES|DEFERRED
            dbg.SymInitializeW.argtypes = [wintypes.HANDLE, wintypes.LPCWSTR, wintypes.BOOL]
            dbg.SymInitializeW.restype = wintypes.BOOL
            path = RUN + os.pathsep + BUILD
            ok = dbg.SymInitializeW(hproc, path, True)
            if not ok:
                ok = dbg.SymInitializeW(hproc, path, False)
            print('SymInitialize ->', bool(ok), 'err', ctypes.get_last_error())
        except Exception as e:
            print('SymInitialize failed', e)
        class SYMBOL_INFOW(ctypes.Structure):
            _fields_ = [('SizeOfStruct', wintypes.DWORD), ('TypeIndex', wintypes.DWORD),
                        ('Reserved', ctypes.c_uint64 * 2), ('Index', wintypes.DWORD),
                        ('Size', wintypes.DWORD), ('ModBase', ctypes.c_uint64),
                        ('Flags', wintypes.DWORD), ('Value', ctypes.c_uint64),
                        ('Address', ctypes.c_uint64), ('Register', wintypes.DWORD),
                        ('Scope', wintypes.DWORD), ('Tag', wintypes.DWORD),
                        ('NameLen', wintypes.DWORD), ('MaxNameLen', wintypes.DWORD),
                        ('Name', wintypes.WCHAR * 512)]
        self.SYMBOL_INFOW = SYMBOL_INFOW
        try:
            dbg.SymFromAddrW.restype = wintypes.BOOL
            dbg.SymFromAddrW.argtypes = [wintypes.HANDLE, ctypes.c_uint64, ctypes.POINTER(ctypes.c_uint64),
                                         ctypes.c_void_p]
            dbg.StackWalk64.restype = wintypes.BOOL
            dbg.StackWalk64.argtypes = [wintypes.DWORD, wintypes.HANDLE, wintypes.HANDLE, ctypes.c_void_p,
                                        ctypes.c_void_p, self.READCB, self.FUNCCB, self.BASECB, ctypes.c_void_p]
        except Exception as e:
            print('dbghelp bind failed', e)

    def sym_name(self, addr):
        if not self.dbg:
            return None
        si = self.SYMBOL_INFOW(); si.SizeOfStruct = ctypes.sizeof(si); si.MaxNameLen = 511
        disp = ctypes.c_uint64(0)
        try:
            if self.dbg.SymFromAddrW(self.hproc, addr, ctypes.byref(disp), ctypes.byref(si)):
                return '%s+0x%x' % (si.Name, disp.value)
        except Exception:
            pass
        return None

    def walk(self, hthread, ctx_addr, mods, syms, saddrs, names):
        if not self.dbg:
            return
        sf = (ctypes.c_ubyte * 0x400)()
        raw = (ctypes.c_ubyte * 1232).from_address(ctx_addr)
        ctx_rip = struct.unpack_from('<Q', raw, 0xf8)[0]
        ctx_rsp = struct.unpack_from('<Q', raw, 0x98)[0]
        ctx_rbp = struct.unpack_from('<Q', raw, 0xa0)[0]
        # STACKFRAME64 (x64): AddrPC @0x00, AddrFrame @0x20, AddrStack @0x30;
        # cada ADDRESS64 mide 16 bytes y Mode (AddrModeFlat=3) va en +0x0c.
        struct.pack_into('<Q', sf, 0x00, ctx_rip)
        struct.pack_into('<Q', sf, 0x20, ctx_rbp)
        struct.pack_into('<Q', sf, 0x30, ctx_rsp)
        struct.pack_into('<I', sf, 0x0c, 3)
        struct.pack_into('<I', sf, 0x2c, 3)
        struct.pack_into('<I', sf, 0x3c, 3)
        print('--- StackWalk64 ---')
        for i in range(48):
            ok = self.dbg.StackWalk64(0x8664, self.hproc, hthread, ctypes.byref(sf),
                                      ctypes.c_void_p(ctx_addr), self.rcb, self.fcb, self.bcb, None)
            if not ok:
                print('  (StackWalk64 stop at frame %d, err %d)' % (i, ctypes.get_last_error()))
                break
            pc = struct.unpack_from('<Q', sf, 0)[0]
            ret = struct.unpack_from('<Q', sf, 0x10)[0]
            sp = struct.unpack_from('<Q', sf, 0x30)[0]
            desc = describe(pc, mods, syms, saddrs, names) or ('0x%x' % pc)
            nm = self.sym_name(pc)
            if nm and nm.split('+0x')[0] not in desc:
                desc = desc + ' [' + nm + ']'
            print('  #%02d pc=0x%016x sp=0x%016x ret=0x%016x %s' % (i, pc, sp, ret, desc))


def sample(hproc, hthread, walker, mods, syms, saddrs, names, idx, total, raw):
    print('--- muestra %d/%d t=%.3f ---' % (idx + 1, total, time.time()))
    k32.SuspendThread(hthread)
    try:
        buf = ctypes.create_string_buffer(1232 + 16)
        addr = (ctypes.addressof(buf) + 15) & ~15
        ctypes.memset(addr, 0, 1232)
        struct.pack_into('<I', buf, addr - ctypes.addressof(buf) + 48, 0x0010000F)
        ok = k32.GetThreadContext(hthread, ctypes.c_void_p(addr))
        if not ok:
            print('GetThreadContext failed', ctypes.get_last_error())
            return False
        off = addr - ctypes.addressof(buf)
        regs = struct.unpack_from('<17Q', buf, off + 120)
        rnames = ['rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi',
                  'r8', 'r9', 'r10', 'r11', 'r12', 'r13', 'r14', 'r15', 'rip']
        d = dict(zip(rnames, regs))
        for nm in ('rip', 'rsp', 'rbp', 'rax', 'rcx', 'rdx', 'rbx', 'rsi', 'rdi'):
            print('%s=0x%016x' % (nm, d[nm]))
        rip = d['rip']; rsp = d['rsp']
        desc = describe(rip, mods, syms, saddrs, names)
        print('RIP ->', desc or 'modulo no listado')
        walker.walk(hthread, addr, mods, syms, saddrs, names)
        if raw:
            print('--- pila (direcciones en modulos) ---')
            seen = 0
            for i in range(0, 0x4000, 8):
                q = (ctypes.c_uint64 * 1)()
                got = ctypes.c_size_t(0)
                if not k32.ReadProcessMemory(hproc, ctypes.c_void_p(rsp + i), q, 8, ctypes.byref(got)):
                    break
                v = q[0]
                dsc = describe(v, mods, syms, saddrs, names)
                if dsc:
                    print('[rsp+0x%04x] 0x%016x %s' % (i, v, dsc))
                    seen += 1
                    if seen >= 80:
                        break
    finally:
        k32.ResumeThread(hthread)
    return True


def main():
    args = sys.argv[1:]
    pid = None
    samples = 1
    interval_ms = 200
    raw = False
    i = 0
    while i < len(args):
        a = args[i]
        if a == '--samples' and i + 1 < len(args):
            samples = max(1, int(args[i + 1])); i += 2; continue
        if a == '--interval-ms' and i + 1 < len(args):
            interval_ms = max(0, int(args[i + 1])); i += 2; continue
        if a == '--raw':
            raw = True; i += 1; continue
        if a.isdigit():
            pid = int(a)
        i += 1
    u = ctypes.windll.user32
    if pid is None:
        hwnd, pid = get_unity_window()
        if not pid:
            print('LAC window not found')
            return 1
    else:
        hwnd = get_hung_hwnd(pid)
    tid = pick_thread(pid, hwnd)
    print('pid=%d hwnd=%s tid=%s hung=%s' % (pid, hwnd, tid, bool(hwnd) and bool(u.IsHungAppWindow(hwnd))))
    hproc = k32.OpenProcess(0x1F0FFF, False, pid)
    if not hproc:
        print('OpenProcess failed', ctypes.get_last_error())
        return 1
    mods = modules(pid)
    base = size = 0
    for b, s, name, path in mods:
        if name.lower() == 'gameassembly.dll':
            base = b; size = s
            break
    print('GameAssembly base=0x%x size=0x%x (%d modules)' % (base, size, len(mods)))
    hthread = k32.OpenThread(0x1FFF, False, tid) if tid else None
    if not hthread:
        print('OpenThread failed', ctypes.get_last_error())
        return 1
    syms = load_map(); saddrs = [x[0] for x in syms]
    names = load_recomp_names()
    walker = StackWalker(hproc)
    try:
        for n in range(samples):
            if n and interval_ms:
                time.sleep(interval_ms / 1000.0)
            if not sample(hproc, hthread, walker, mods, syms, saddrs, names, n, samples, raw and n == 0):
                return 1
    finally:
        k32.CloseHandle(hthread)
        k32.CloseHandle(hproc)
    return 0


if __name__ == '__main__':
    sys.exit(main())
