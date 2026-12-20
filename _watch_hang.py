"""Vigila LACGame.exe y, si la ventana se cuelga (IsHungAppWindow), vuelca la pila del hilo principal.

Usos:
  python.exe -I _watch_hang.py --launch [ruta\\LAC.exe]   lanza el juego y lo vigila
  python.exe -I _watch_hang.py [pid]                      vigila un proceso ya lanzado
  python.exe -I _watch_hang.py                            busca la ventana de LAC y la vigila

El volcado se escribe en logs\\hang_stack_<pid>_<hora>.txt con varias muestras del
hilo principal (RIP + pila + nombres de metodo C# si estan en GameAssembly.map).
"""
import ctypes, glob, os, subprocess, sys, time
from ctypes import wintypes

ROOT = os.path.dirname(os.path.abspath(__file__))
DEFAULT_EXE = os.path.join(ROOT, 'dist', 'LosAngelesCrimes-PC', 'LAC.exe')
STACK = os.path.join(ROOT, '_stack_dump.py')
LOGS = os.path.join(ROOT, 'logs')

u = ctypes.windll.user32
u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
k32 = ctypes.windll.kernel32
k32.OpenProcess.restype = wintypes.HANDLE
k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
k32.CloseHandle.argtypes = [wintypes.HANDLE]
EnumProcT = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)


def find_unity_window(pid=None):
    out = []
    def cb(h, l):
        q = wintypes.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(q))
        if q.value and (pid is None or q.value == pid) and u.IsWindowVisible(h):
            b = ctypes.create_unicode_buffer(64)
            u.GetClassNameW(h, b, 64)
            if b.value == 'UnityWndClass':
                out.append((h, q.value))
        return True
    u.EnumWindows(EnumProcT(cb), 0)
    return out[0] if out else (None, None)


def alive(pid):
    h = k32.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
    if not h:
        return False
    code = wintypes.DWORD()
    ok = k32.GetExitCodeProcess(h, ctypes.byref(code))
    k32.CloseHandle(h)
    return bool(ok and code.value == 259)  # STILL_ACTIVE


def take_dump(pid, tag):
    os.makedirs(LOGS, exist_ok=True)
    out = os.path.join(LOGS, 'hang_stack_%d_%s.txt' % (pid, tag))
    cmd = [sys.executable, '-I', STACK, str(pid), '--samples', '10', '--interval-ms', '150', '--raw']
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=90)
        text = r.stdout + ('\n' + r.stderr if r.stderr else '')
    except Exception as e:
        text = 'error taking dump: %r\n' % (e,)
    with open(out, 'w', encoding='utf-8') as f:
        f.write(text)
    print('volcado guardado en', out, flush=True)
    # resumen corto en consola
    lines = text.splitlines()
    show = [l for l in lines if l.startswith('RIP ->') or l.startswith('  #') or l.startswith('--- muestra')]
    for l in show[:40]:
        print('  ' + l, flush=True)
    return out


def main():
    args = sys.argv[1:]
    pid = None
    exe = DEFAULT_EXE
    extra = []
    if args and args[0] == '--launch':
        if len(args) > 1:
            exe = args[1]
            extra = args[2:]
        pid = None
    elif args and args[0].isdigit():
        pid = int(args[0])

    if args and args[0] == '--launch':
        if not os.path.exists(exe):
            print('no existe', exe, flush=True)
            return 1
        print('lanzando', exe, extra, flush=True)
        subprocess.Popen([exe] + extra, cwd=os.path.dirname(exe))
        deadline = time.time() + 120
        while time.time() < deadline:
            h, wpid = find_unity_window()
            if h and wpid:
                pid = wpid
                break
            time.sleep(0.5)
        if not pid:
            print('no aparecio la ventana UnityWndClass', flush=True)
            return 1
        print('ventana detectada pid=%d' % pid, flush=True)
    elif pid is None:
        h, pid = find_unity_window()
        if not pid:
            print('ventana de LAC no encontrada', flush=True)
            return 1

    print('vigilando pid', pid, flush=True)
    n = 0
    dumps = 0
    last_dump = 0.0
    tag = time.strftime('%Y%m%d_%H%M%S')
    while alive(pid):
        h = find_unity_window(pid)[0]
        if h and u.IsHungAppWindow(h):
            n += 1
            if n == 1:
                print('ventana sin responder; esperando 8 s para confirmar...', flush=True)
            if n >= 16 and (dumps == 0 or time.time() - last_dump >= 30.0) and dumps < 3:
                print('HUNG confirmado; tomando volcado...', flush=True)
                take_dump(pid, tag if dumps == 0 else '%s_%d' % (tag, dumps + 1))
                dumps += 1
                last_dump = time.time()
        else:
            if n >= 16:
                print('la ventana vuelve a responder', flush=True)
            n = 0
        time.sleep(0.5)
    print('proceso terminado', flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main())
