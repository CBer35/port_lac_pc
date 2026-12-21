//! Robust Win32 window host for the Los Angeles Crimes PC port.
//!
//! Replaces the fragile C++ `ResizeWindowProc` staging in `pc_input.cpp`
//! with a small, reentrancy-safe Win32 subclass written in Rust:
//!
//! * The window procedure never calls into managed/Unity code. Every
//!   swapchain resize (`Screen.SetResolution`) is requested from `tick()`,
//!   once per frame, after a short debounce (outside any window message).
//! * Nested messages (sent back to the window while Unity's own WndProc is
//!   running, e.g. by `DefWindowProcW`/uxtheme) are answered with
//!   `DefWindowProcW`/0 and never forwarded to Unity's WndProc, so
//!   `PlayerLoop` can no longer be re-entered recursively.
//! * Minimize/maximize/restore/close are handled natively by Windows (and
//!   never swallowed while minimized or during a drag).
//! * F11 is a real borderless fullscreen: the window becomes a `WS_POPUP`
//!   covering the whole monitor (no title bar, no taskbar), rendered at
//!   monitor resolution. Exit restores the exact previous frame/placement.
//! * Dragging a window border resizes the frame natively and only one
//!   `SetResolution` is issued when the drag ends (no swapchain storm).
//! * Closing works even when a previous frame stalled: this module adds no
//!   blocking wait at all, and the companion UnityPlayer presentation patch
//!   bounds the Intel Vulkan fence wait.

#![allow(non_snake_case, non_upper_case_globals, non_camel_case_types)]

use std::cell::Cell;
use std::sync::atomic::Ordering::SeqCst;
use std::sync::atomic::{
    AtomicBool, AtomicI32, AtomicI64, AtomicIsize, AtomicU32, AtomicUsize,
};

type HWND = isize;
type BOOL = i32;
type UINT = u32;
type WPARAM = usize;
type LPARAM = isize;
type LRESULT = isize;
type LONG_PTR = isize;
type DWORD = u32;
type WNDPROC = unsafe extern "system" fn(HWND, UINT, WPARAM, LPARAM) -> LRESULT;
type HMONITOR = isize;

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct RECT {
    left: i32,
    top: i32,
    right: i32,
    bottom: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct POINT {
    x: i32,
    y: i32,
}

#[repr(C)]
struct WINDOWPOS {
    hwnd: HWND,
    hwndInsertAfter: HWND,
    x: i32,
    y: i32,
    cx: i32,
    cy: i32,
    flags: UINT,
}

#[repr(C)]
struct MONITORINFO {
    cbSize: DWORD,
    rcMonitor: RECT,
    rcWork: RECT,
    dwFlags: DWORD,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct MINMAXINFO {
    ptReserved: POINT,
    ptMaxSize: POINT,
    ptMaxPosition: POINT,
    ptMinTrackSize: POINT,
    ptMaxTrackSize: POINT,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct WINDOWPLACEMENT {
    length: UINT,
    flags: UINT,
    showCmd: UINT,
    ptMinPosition: POINT,
    ptMaxPosition: POINT,
    rcNormalPosition: RECT,
}

#[link(name = "user32")]
extern "system" {
    fn EnumWindows(
        lpEnumFunc: Option<unsafe extern "system" fn(HWND, LPARAM) -> BOOL>,
        lParam: LPARAM,
    ) -> BOOL;
    fn GetWindowThreadProcessId(hWnd: HWND, lpdwProcessId: *mut DWORD) -> DWORD;
    fn GetClassNameW(hWnd: HWND, lpClassName: *mut u16, nMaxCount: i32) -> i32;
    fn GetCurrentProcessId() -> DWORD;
    fn IsWindow(hWnd: HWND) -> BOOL;
    fn IsIconic(hWnd: HWND) -> BOOL;
    fn IsZoomed(hWnd: HWND) -> BOOL;
    fn GetWindowLongPtrW(hWnd: HWND, nIndex: i32) -> LONG_PTR;
    fn SetWindowLongPtrW(hWnd: HWND, nIndex: i32, dwNewLong: LONG_PTR) -> LONG_PTR;
    fn CallWindowProcW(
        lpPrevWndFunc: isize,
        hWnd: HWND,
        Msg: UINT,
        wParam: WPARAM,
        lParam: LPARAM,
    ) -> LRESULT;
    fn DefWindowProcW(hWnd: HWND, Msg: UINT, wParam: WPARAM, lParam: LPARAM) -> LRESULT;
    fn PostQuitMessage(nExitCode: i32);
    fn GetClientRect(hWnd: HWND, lpRect: *mut RECT) -> BOOL;
    fn GetWindowRect(hWnd: HWND, lpRect: *mut RECT) -> BOOL;
    fn SetWindowPos(
        hWnd: HWND,
        hWndInsertAfter: HWND,
        X: i32,
        Y: i32,
        cx: i32,
        cy: i32,
        uFlags: UINT,
    ) -> BOOL;
    fn ShowWindow(hWnd: HWND, nCmdShow: i32) -> BOOL;
    fn GetMonitorInfoW(hMonitor: HMONITOR, lpmi: *mut MONITORINFO) -> BOOL;
    fn MonitorFromWindow(hwnd: HWND, dwFlags: DWORD) -> HMONITOR;
    fn AdjustWindowRectEx(
        lpRect: *mut RECT,
        dwStyle: DWORD,
        bMenu: BOOL,
        dwExStyle: DWORD,
    ) -> BOOL;
    fn GetWindowPlacement(hWnd: HWND, lpwndpl: *mut WINDOWPLACEMENT) -> BOOL;
    fn GetTickCount64() -> u64;
    fn SetWindowPlacement(hWnd: HWND, lpwndpl: *const WINDOWPLACEMENT) -> BOOL;
    fn SetForegroundWindow(hWnd: HWND) -> BOOL;
    fn PostMessageW(hWnd: HWND, Msg: UINT, wParam: WPARAM, lParam: LPARAM) -> BOOL;
}

// Window styles / long indices
const GWLP_WNDPROC: i32 = -4;
const GWL_STYLE: i32 = -16;
const GWL_EXSTYLE: i32 = -20;

const WS_OVERLAPPED: u32 = 0x00000000;
const WS_POPUP: u32 = 0x80000000;
const WS_CHILD: u32 = 0x40000000;
const WS_MINIMIZE: u32 = 0x20000000;
const WS_VISIBLE: u32 = 0x10000000;
const WS_MAXIMIZE: u32 = 0x01000000;
const WS_CAPTION: u32 = 0x00C00000;
const WS_THICKFRAME: u32 = 0x00040000;
const WS_MINIMIZEBOX: u32 = 0x00020000;
const WS_MAXIMIZEBOX: u32 = 0x00010000;
const WS_SYSMENU: u32 = 0x00080000;
const WS_BORDER: u32 = 0x00800000;
const WS_DLGFRAME: u32 = 0x00400000;

const WS_EX_DLGMODALFRAME: u32 = 0x00000001;
const WS_EX_WINDOWEDGE: u32 = 0x00000100;
const WS_EX_CLIENTEDGE: u32 = 0x00000200;

const SWP_NOSIZE: u32 = 0x0001;
const SWP_NOMOVE: u32 = 0x0002;
const SWP_NOZORDER: u32 = 0x0004;
const SWP_NOACTIVATE: u32 = 0x0010;
const SWP_FRAMECHANGED: u32 = 0x0020;
const SWP_SHOWWINDOW: u32 = 0x0040;
const SWP_NOSENDCHANGING: u32 = 0x0400;

const HWND_TOPMOST: HWND = -1;
const HWND_NOTOPMOST: HWND = -2;

const SW_MAXIMIZE: i32 = 3;
const SW_SHOWNORMAL: u32 = 1;
const SW_SHOWMAXIMIZED: u32 = 3;
const SW_RESTORE: i32 = 9;
const WPF_RESTORETOMAXIMIZED: u32 = 0x0002;

const MONITOR_DEFAULTTONEAREST: DWORD = 2;

const WM_GETMINMAXINFO: UINT = 0x0024;
const WM_WINDOWPOSCHANGING: UINT = 0x0046;
const WM_WINDOWPOSCHANGED: UINT = 0x0047;
const WM_MOVE: UINT = 0x0003;
const WM_DESTROY: UINT = 0x0002;
const WM_SIZE: UINT = 0x0005;
const WM_CLOSE: UINT = 0x0010;
const WM_SHOWWINDOW: UINT = 0x0018;
const WM_ACTIVATE: UINT = 0x0006;
const WM_NCDESTROY: UINT = 0x0082;
const WM_NCHITTEST: UINT = 0x0084;
const WM_NCCALCSIZE: UINT = 0x0083;
const WM_NCACTIVATE: UINT = 0x0086;
const WM_NCPAINT: UINT = 0x0085;
const WM_ERASEBKGND: UINT = 0x0014;
const WM_PAINT: UINT = 0x000F;
const WM_SETCURSOR: UINT = 0x0020;
const WM_SYNCPAINT: UINT = 0x0088;
const WM_SYSCOMMAND: UINT = 0x0112;
const WM_NCLBUTTONDBLCLK: UINT = 0x00A3;
const WM_ENTERSIZEMOVE: UINT = 0x0231;
const WM_EXITSIZEMOVE: UINT = 0x0232;

const SIZE_RESTORED: u32 = 0;
const SIZE_MINIMIZED: u32 = 1;
const SIZE_MAXIMIZED: u32 = 2;

const SC_MINIMIZE: u32 = 0xF020;
const SC_MAXIMIZE: u32 = 0xF030;
const SC_CLOSE: u32 = 0xF060;
const SC_RESTORE: u32 = 0xF120;

const HTCAPTION: i32 = 2;
const WA_INACTIVE: u32 = 0;

const WINDOW_CLASS_UNITY: [u16; 13] = [
    b'U' as u16, b'n' as u16, b'i' as u16, b't' as u16, b'y' as u16, b'W' as u16,
    b'n' as u16, b'd' as u16, b'C' as u16, b'l' as u16, b'a' as u16, b's' as u16,
    b's' as u16,
];

// ---------------------------------------------------------------------------
// Callbacks provided by the C++ glue (all invoked outside the WndProc, from
// tick()/toggle_fullscreen(), never from inside a window message handler).
// ---------------------------------------------------------------------------

#[repr(C)]
pub struct HostCallbacks {
    /// `Screen.SetResolution_Injected(w, h, mode, refresh)` native icall.
    pub set_resolution: Option<unsafe extern "C" fn(i32, i32, i32)>,
    /// `Screen.get_width()` native icall.
    pub get_engine_width: Option<unsafe extern "C" fn() -> i32>,
    /// `Screen.get_height()` native icall.
    pub get_engine_height: Option<unsafe extern "C" fn() -> i32>,
    /// Port log sink (UTF-8/ASCII bytes).
    pub log: Option<unsafe extern "C" fn(*const u8, usize)>,
}

static CB_SET_RES: AtomicUsize = AtomicUsize::new(0);
static CB_ENGINE_W: AtomicUsize = AtomicUsize::new(0);
static CB_ENGINE_H: AtomicUsize = AtomicUsize::new(0);
static CB_LOG: AtomicUsize = AtomicUsize::new(0);

fn log(msg: &str) {
    let p = CB_LOG.load(SeqCst);
    if p != 0 {
        let f: unsafe extern "C" fn(*const u8, usize) = unsafe { std::mem::transmute(p) };
        unsafe { f(msg.as_ptr(), msg.len()) };
    }
}

fn trace_enabled() -> bool {
    static ON: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
    *ON.get_or_init(|| std::env::var_os("LAC_WINDOW_TRACE").is_some())
}

fn trace(msg: &str) {
    if trace_enabled() {
        log(msg);
    }
}

fn call_set_resolution(w: i32, h: i32, mode: i32) -> bool {
    let p = CB_SET_RES.load(SeqCst);
    if p == 0 {
        return false;
    }
    let f: unsafe extern "C" fn(i32, i32, i32) = unsafe { std::mem::transmute(p) };
    unsafe { f(w, h, mode) };
    true
}

fn engine_width() -> i32 {
    let p = CB_ENGINE_W.load(SeqCst);
    if p == 0 {
        return 0;
    }
    let f: unsafe extern "C" fn() -> i32 = unsafe { std::mem::transmute(p) };
    unsafe { f() }
}

fn engine_height() -> i32 {
    let p = CB_ENGINE_H.load(SeqCst);
    if p == 0 {
        return 0;
    }
    let f: unsafe extern "C" fn() -> i32 = unsafe { std::mem::transmute(p) };
    unsafe { f() }
}

// ---------------------------------------------------------------------------
// Single-threaded state (main/UI thread). All fields are atomics so that the
// WndProc, tick() and toggle_fullscreen() can access them without creating
// aliasing references across Win32 calls that dispatch messages recursively.
// ---------------------------------------------------------------------------

static HWND: AtomicIsize = AtomicIsize::new(0);
static ORIG_PROC: AtomicIsize = AtomicIsize::new(0);
static SUBCLASSED: AtomicBool = AtomicBool::new(false);

static CFG_W: AtomicI32 = AtomicI32::new(1280);
static CFG_H: AtomicI32 = AtomicI32::new(720);
static CFG_FS: AtomicBool = AtomicBool::new(false);
static STARTED: AtomicBool = AtomicBool::new(false);
static APPLIED: AtomicBool = AtomicBool::new(false);

static FULLSCREEN: AtomicBool = AtomicBool::new(false);
static MINIMIZED: AtomicBool = AtomicBool::new(false);
static IN_SIZING: AtomicBool = AtomicBool::new(false);

static FRAME: AtomicI64 = AtomicI64::new(0);
static PENDING: AtomicBool = AtomicBool::new(false);
static PENDING_FRAME: AtomicI64 = AtomicI64::new(-1000);

static ENGINE_W: AtomicI32 = AtomicI32::new(0);
static ENGINE_H: AtomicI32 = AtomicI32::new(0);

static LAST_SET_W: AtomicI32 = AtomicI32::new(-1);
static LAST_SET_H: AtomicI32 = AtomicI32::new(-1);
static LAST_SET_FRAME: AtomicI64 = AtomicI64::new(-1000);

static SAVED_ZOOMED: AtomicBool = AtomicBool::new(false);
static SAVED_STYLE: AtomicU32 = AtomicU32::new(0);
static SAVED_EXSTYLE: AtomicU32 = AtomicU32::new(0);
static SAVED_L: AtomicI32 = AtomicI32::new(0);
static SAVED_T: AtomicI32 = AtomicI32::new(0);
static SAVED_R: AtomicI32 = AtomicI32::new(0);
static SAVED_B: AtomicI32 = AtomicI32::new(0);

// User-visible maximize state. Unity's native SetResolution applies its own
// window placement asynchronously (it strips WS_MAXIMIZE and shrinks the
// window back to a normal rect a few frames after the call), so a maximize
// has to be re-applied once the engine sync settles.
static WANT_ZOOMED: AtomicBool = AtomicBool::new(false);
static ZOOM_L: AtomicI32 = AtomicI32::new(0);
static ZOOM_T: AtomicI32 = AtomicI32::new(0);
static ZOOM_R: AtomicI32 = AtomicI32::new(0);
static ZOOM_B: AtomicI32 = AtomicI32::new(0);
static ZOOM_HOLD_UNTIL: AtomicI64 = AtomicI64::new(-1000);
static ZOOM_STABLE_SIZE: AtomicI64 = AtomicI64::new(-1);
static ZOOM_STABLE_FRAMES: AtomicI64 = AtomicI64::new(0);
static RESTORING: AtomicBool = AtomicBool::new(false);

// Optional frame pacing report (LAC_FPS_LOG=1): host tick() runs once per
// rendered frame, so its cadence is the game's real FPS.
static FPS_LAST_MS: AtomicI64 = AtomicI64::new(-1);
static FPS_FRAMES: AtomicI64 = AtomicI64::new(0);
static FPS_TIME_MS: AtomicI64 = AtomicI64::new(0);

fn fps_log_enabled() -> bool {
    static ON: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
    *ON.get_or_init(|| std::env::var_os("LAC_FPS_LOG").is_some())
}

fn track_fps() {
    if !fps_log_enabled() {
        return;
    }
    let now = unsafe { GetTickCount64() } as i64;
    let last = FPS_LAST_MS.swap(now, SeqCst);
    if last < 0 || now < last {
        return;
    }
    let dt = now - last;
    let n = FPS_FRAMES.fetch_add(1, SeqCst) + 1;
    let total = FPS_TIME_MS.fetch_add(dt, SeqCst) + dt;
    if n >= 120 {
        FPS_FRAMES.store(0, SeqCst);
        FPS_TIME_MS.store(0, SeqCst);
        log(&format!(
            "fps: {:.1} ({} frames in {} ms, avg {:.1} ms)",
            120000.0 / total.max(1) as f64,
            n,
            total,
            total as f64 / n as f64
        ));
    }
}

thread_local! {
    /// Re-entrancy depth of our subclass procedure on this thread. When a
    /// message arrives while we are already inside `CallWindowProcW(original
    /// Unity WndProc)` (depth > 0) it is a nested notification caused by
    /// DefWindowProcW/uxtheme and must not be forwarded back to Unity.
    static DEPTH: Cell<u32> = const { Cell::new(0) };
}

fn request_sync() {
    PENDING.store(true, SeqCst);
    PENDING_FRAME.store(FRAME.load(SeqCst), SeqCst);
}

fn send_sync(hwnd: HWND, force: bool) {
    if !PENDING.load(SeqCst) {
        return;
    }
    if IN_SIZING.load(SeqCst) {
        return;
    }
    if MINIMIZED.load(SeqCst) || unsafe { IsIconic(hwnd) != 0 } {
        return;
    }
    let frame = FRAME.load(SeqCst);
    if !force {
        let since = frame - PENDING_FRAME.load(SeqCst);
        if since < 2 {
            return;
        }
    }
    PENDING.store(false, SeqCst);

    let mut c = RECT::default();
    if unsafe { GetClientRect(hwnd, &mut c) } == 0 {
        return;
    }
    let cw = c.right - c.left;
    let ch = c.bottom - c.top;
    if cw < 320 || ch < 240 {
        return;
    }
    let ew = ENGINE_W.load(SeqCst);
    let eh = ENGINE_H.load(SeqCst);
    if cw == ew && ch == eh {
        return;
    }
    // Avoid a feedback loop if Unity reports the old engine size for a few
    // frames after applying a size we just requested.
    if LAST_SET_W.load(SeqCst) == cw
        && LAST_SET_H.load(SeqCst) == ch
        && frame - LAST_SET_FRAME.load(SeqCst) < 30
    {
        return;
    }
    LAST_SET_W.store(cw, SeqCst);
    LAST_SET_H.store(ch, SeqCst);
    LAST_SET_FRAME.store(frame, SeqCst);
    let fs = FULLSCREEN.load(SeqCst);
    log(&format!(
        "sync engine to client {}x{} (engine {}x{}, fullscreen={})",
        cw, ch, ew, eh, fs
    ));
    // Unity's native SetResolution re-applies its own windowed placement
    // (non-resizable style, unmaximizes the window). Remember a native
    // maximize so we can put the window back right after the engine resize.
    let was_zoomed = unsafe { IsZoomed(hwnd) != 0 };
    let mut saved_wp = WINDOWPLACEMENT {
        length: std::mem::size_of::<WINDOWPLACEMENT>() as UINT,
        ..Default::default()
    };
    let have_wp = was_zoomed && unsafe { GetWindowPlacement(hwnd, &mut saved_wp) } != 0;
    if have_wp {
        ZOOM_L.store(saved_wp.rcNormalPosition.left, SeqCst);
        ZOOM_T.store(saved_wp.rcNormalPosition.top, SeqCst);
        ZOOM_R.store(saved_wp.rcNormalPosition.right, SeqCst);
        ZOOM_B.store(saved_wp.rcNormalPosition.bottom, SeqCst);
        WANT_ZOOMED.store(true, SeqCst);
    }
    // Give Unity a few frames to apply its own (asynchronous) placement
    // before maybe_rezoom() puts a maximized window back.
    ZOOM_HOLD_UNTIL.store(FRAME.load(SeqCst) + 4, SeqCst);
    ZOOM_STABLE_SIZE.store(-1, SeqCst);
    ZOOM_STABLE_FRAMES.store(0, SeqCst);
    // Always Windowed (3): fullscreen is emulated by the window style/rect,
    // so the game cannot leave the window in a broken exclusive mode.
    if !call_set_resolution(cw, ch, 3) {
        log("set_resolution callback missing");
    }
    if trace_enabled() {
        let mut cr = RECT::default();
        unsafe { GetClientRect(hwnd, &mut cr) };
        trace(&format!(
            "sync post-set: was_zoomed={} zoomed={} iconic={} style=0x{:x} client={}x{}",
            was_zoomed,
            unsafe { IsZoomed(hwnd) },
            unsafe { IsIconic(hwnd) },
            unsafe { GetWindowLongPtrW(hwnd, GWL_STYLE) as u32 },
            cr.right - cr.left,
            cr.bottom - cr.top
        ));
    }
}

fn save_normal_placement(hwnd: HWND) {
    let mut wp = WINDOWPLACEMENT {
        length: std::mem::size_of::<WINDOWPLACEMENT>() as UINT,
        ..Default::default()
    };
    if unsafe { GetWindowPlacement(hwnd, &mut wp) } != 0 {
        ZOOM_L.store(wp.rcNormalPosition.left, SeqCst);
        ZOOM_T.store(wp.rcNormalPosition.top, SeqCst);
        ZOOM_R.store(wp.rcNormalPosition.right, SeqCst);
        ZOOM_B.store(wp.rcNormalPosition.bottom, SeqCst);
    }
}

/// Re-apply a maximize that Unity's deferred SetResolution undid. Runs from
/// tick() (outside any window procedure) once the client size and the engine
/// size have both settled, so the restore cannot trigger another engine sync.
fn maybe_rezoom(hwnd: HWND) {
    if !WANT_ZOOMED.load(SeqCst)
        || FULLSCREEN.load(SeqCst)
        || MINIMIZED.load(SeqCst)
        || IN_SIZING.load(SeqCst)
    {
        ZOOM_STABLE_FRAMES.store(0, SeqCst);
        ZOOM_STABLE_SIZE.store(-1, SeqCst);
        return;
    }
    unsafe {
        if IsIconic(hwnd) != 0 || IsZoomed(hwnd) != 0 {
            ZOOM_STABLE_FRAMES.store(0, SeqCst);
            ZOOM_STABLE_SIZE.store(-1, SeqCst);
            return;
        }
        let frame = FRAME.load(SeqCst);
        if frame < ZOOM_HOLD_UNTIL.load(SeqCst) {
            return;
        }
        let mut c = RECT::default();
        if GetClientRect(hwnd, &mut c) == 0 {
            return;
        }
        let cw = c.right - c.left;
        let ch = c.bottom - c.top;
        let packed = ((cw as i64) << 32) | (ch as i64 & 0xffff_ffff);
        if packed == ZOOM_STABLE_SIZE.load(SeqCst) {
            ZOOM_STABLE_FRAMES.fetch_add(1, SeqCst);
        } else {
            ZOOM_STABLE_SIZE.store(packed, SeqCst);
            ZOOM_STABLE_FRAMES.store(0, SeqCst);
            return;
        }
        // Wait for both the window and the engine to stop changing size.
        if ZOOM_STABLE_FRAMES.load(SeqCst) < 3
            || ENGINE_W.load(SeqCst) != cw
            || ENGINE_H.load(SeqCst) != ch
        {
            return;
        }
        let l = ZOOM_L.load(SeqCst);
        let t = ZOOM_T.load(SeqCst);
        let r = ZOOM_R.load(SeqCst);
        let b = ZOOM_B.load(SeqCst);
        if r - l < 200 || b - t < 150 {
            return;
        }
        let wp = WINDOWPLACEMENT {
            length: std::mem::size_of::<WINDOWPLACEMENT>() as UINT,
            flags: 0,
            showCmd: SW_SHOWMAXIMIZED,
            ptMinPosition: POINT::default(),
            ptMaxPosition: POINT::default(),
            rcNormalPosition: RECT {
                left: l,
                top: t,
                right: r,
                bottom: b,
            },
        };
        RESTORING.store(true, SeqCst);
        let ok = SetWindowPlacement(hwnd, &wp);
        RESTORING.store(false, SeqCst);
        log(&format!(
            "window re-maximized after engine sync: ok={} zoomed={} client={}x{} normal=({},{} {}x{})",
            ok,
            IsZoomed(hwnd),
            cw,
            ch,
            l,
            t,
            r - l,
            b - t
        ));
        ZOOM_HOLD_UNTIL.store(frame + 20, SeqCst);
        ZOOM_STABLE_FRAMES.store(0, SeqCst);
        ZOOM_STABLE_SIZE.store(-1, SeqCst);
    }
}

fn clamp_minmax(hwnd: HWND, lparam: LPARAM) {
    if lparam == 0 {
        return;
    }
    let style = unsafe { GetWindowLongPtrW(hwnd, GWL_STYLE) as u32 };
    if (style & WS_THICKFRAME) != 0 && (style & (WS_POPUP | WS_CHILD)) == 0 {
        let info = unsafe { &mut *(lparam as *mut MINMAXINFO) };
        if info.ptMinTrackSize.x < 640 {
            info.ptMinTrackSize.x = 640;
        }
        if info.ptMinTrackSize.y < 480 {
            info.ptMinTrackSize.y = 480;
        }
    }
}

fn note_size(wparam: WPARAM, lparam: LPARAM) {
    let kind = (wparam & 0xFFFF) as u32;
    if trace_enabled() {
        trace(&format!(
            "note_size kind={} client={}x{}",
            kind,
            (lparam & 0xFFFF) as i32,
            ((lparam >> 16) & 0xFFFF) as i32
        ));
    }
    if kind == SIZE_MINIMIZED {
        let was = MINIMIZED.swap(true, SeqCst);
        if !was {
            log("window minimized");
        }
    } else if kind == SIZE_RESTORED || kind == SIZE_MAXIMIZED {
        let was = MINIMIZED.swap(false, SeqCst);
        if was {
            let cw = (lparam & 0xFFFF) as i32;
            let ch = ((lparam >> 16) & 0xFFFF) as i32;
            log(&format!(
                "window restored (kind {}, client {}x{})",
                if kind == SIZE_MAXIMIZED { "maximized" } else { "normal" },
                cw,
                ch
            ));
        }
        if !FULLSCREEN.load(SeqCst) && !IN_SIZING.load(SeqCst) {
            request_sync();
        }
    }
}

unsafe extern "system" fn find_unity_window(hwnd: HWND, lparam: LPARAM) -> BOOL {
    let mut pid: DWORD = 0;
    GetWindowThreadProcessId(hwnd, &mut pid);
    if pid == GetCurrentProcessId() {
        let mut buf = [0u16; 32];
        let n = GetClassNameW(hwnd, buf.as_mut_ptr(), 32);
        if n == WINDOW_CLASS_UNITY.len() as i32 {
            let mut equal = true;
            for i in 0..WINDOW_CLASS_UNITY.len() {
                if buf[i] != WINDOW_CLASS_UNITY[i] {
                    equal = false;
                    break;
                }
            }
            if equal {
                *(lparam as *mut HWND) = hwnd;
                return 0;
            }
        }
    }
    1
}

fn find_window() -> HWND {
    let mut hwnd: HWND = 0;
    unsafe {
        EnumWindows(
            Some(find_unity_window),
            &mut hwnd as *mut HWND as LPARAM,
        );
    }
    hwnd
}

fn ensure_subclass(hwnd: HWND) {
    if SUBCLASSED.load(SeqCst) && HWND.load(SeqCst) == hwnd {
        return;
    }
    let proc_ptr = wndproc as WNDPROC as usize as LONG_PTR;
    let prev = unsafe { SetWindowLongPtrW(hwnd, GWLP_WNDPROC, proc_ptr) };
    if prev != 0 {
        ORIG_PROC.store(prev, SeqCst);
        HWND.store(hwnd, SeqCst);
        SUBCLASSED.store(true, SeqCst);
        log(&format!(
            "subclass installed on hwnd 0x{:x} (orig 0x{:x})",
            hwnd, prev
        ));
    } else {
        log("SetWindowLongPtrW(GWLP_WNDPROC) failed");
    }
}

fn ensure_style(hwnd: HWND) {
    if FULLSCREEN.load(SeqCst) {
        return;
    }
    let style = unsafe { GetWindowLongPtrW(hwnd, GWL_STYLE) as u32 };
    if (style & (WS_CHILD | WS_POPUP)) != 0 {
        return;
    }
    let wanted = style | WS_THICKFRAME | WS_MAXIMIZEBOX | WS_MINIMIZEBOX;
    if wanted != style {
        unsafe {
            SetWindowLongPtrW(hwnd, GWL_STYLE, wanted as LONG_PTR);
            SetWindowPos(
                hwnd,
                0,
                0,
                0,
                0,
                0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED,
            );
        }
        log(&format!(
            "window style made resizable: 0x{:x} -> 0x{:x}",
            style, wanted
        ));
    }
}

fn ensure_window() -> HWND {
    let mut hwnd = HWND.load(SeqCst);
    if hwnd != 0 && unsafe { IsWindow(hwnd) } != 0 {
        ensure_subclass(hwnd);
        ensure_style(hwnd);
        return hwnd;
    }
    hwnd = find_window();
    if hwnd == 0 {
        return 0;
    }
    ensure_subclass(hwnd);
    ensure_style(hwnd);
    hwnd
}

// ---------------------------------------------------------------------------
// Window subclass procedure
// ---------------------------------------------------------------------------

unsafe extern "system" fn wndproc(
    hwnd: HWND,
    msg: UINT,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    DEPTH.with(|d| {
        let nested = d.get() > 0;
        if trace_enabled()
            && matches!(
                msg,
                WM_SYSCOMMAND
                    | WM_SIZE
                    | WM_SHOWWINDOW
                    | WM_ACTIVATE
                    | WM_CLOSE
                    | WM_DESTROY
                    | WM_NCDESTROY
                    | WM_WINDOWPOSCHANGED
            )
        {
            trace(&format!(
                "trace msg 0x{:x} wp 0x{:x} lp 0x{:x} nested={} depth={} iconic={} zoomed={}",
                msg,
                wparam,
                lparam,
                nested,
                d.get(),
                IsIconic(hwnd),
                IsZoomed(hwnd)
            ));
        }
        d.set(d.get() + 1);
        let result = handle_message(hwnd, msg, wparam, lparam, nested);
        d.set(d.get() - 1);
        result
    })
}

unsafe fn handle_message(
    hwnd: HWND,
    msg: UINT,
    wparam: WPARAM,
    lparam: LPARAM,
    nested: bool,
) -> LRESULT {
    let orig = ORIG_PROC.load(SeqCst);

    if nested {
        // Notification sent back to this HWND while we are already inside
        // Unity's WndProc (DefWindowProcW/uxtheme/DWM). Never call Unity's
        // WndProc again from here; just answer the message ourselves.
        return match msg {
            WM_GETMINMAXINFO => {
                let r = DefWindowProcW(hwnd, msg, wparam, lparam);
                clamp_minmax(hwnd, lparam);
                r
            }
            WM_SIZE => {
                note_size(wparam, lparam);
                0
            }
            WM_DESTROY => {
                // Unity destroys its main window from inside WM_CLOSE; the
                // resulting WM_DESTROY/WM_NCDESTROY arrive re-entrantly here
                // and never reach Unity's own WndProc. Post WM_QUIT so the
                // player's message loop (PeekMessageW + WM_QUIT check) can
                // finish its shutdown and exit instead of spinning forever.
                let r = DefWindowProcW(hwnd, msg, wparam, lparam);
                if HWND.load(SeqCst) == hwnd {
                    trace("nested WM_DESTROY -> PostQuitMessage(0)");
                    PostQuitMessage(0);
                }
                r
            }
            WM_SYSCOMMAND | WM_CLOSE => {
                // Caption buttons (minimize/maximize/close) and Alt+F4 are
                // carried out by DefWindowProcW with a *nested* WM_SYSCOMMAND
                // (or WM_CLOSE) sent back to this HWND while Unity's WndProc
                // is still on the stack. Do not swallow them and do not call
                // Unity recursively: re-post so the normal message loop
                // handles them at depth 0 (SC_CLOSE still reaches Unity's
                // own quit path).
                if msg == WM_SYSCOMMAND {
                    log(&format!(
                        "nested WM_SYSCOMMAND 0x{:x} deferred",
                        (wparam & 0xFFFF) as u32
                    ));
                } else {
                    log("nested WM_CLOSE deferred");
                }
                PostMessageW(hwnd, msg, wparam, lparam);
                0
            }
            // Everything else (window pos/paint/activation/focus/IME
            // notifications) must reach DefWindowProcW. When we call
            // ShowWindow/SetWindowPlacement from inside a WM_SYSCOMMAND
            // handler, Windows sends these re-entrantly and a zero answer
            // makes the restore a silent no-op.
            _ => DefWindowProcW(hwnd, msg, wparam, lparam),
        };
    }

    match msg {
        WM_GETMINMAXINFO => {
            let r = DefWindowProcW(hwnd, msg, wparam, lparam);
            clamp_minmax(hwnd, lparam);
            r
        }
        WM_ENTERSIZEMOVE => {
            IN_SIZING.store(true, SeqCst);
            0
        }
        WM_EXITSIZEMOVE => {
            IN_SIZING.store(false, SeqCst);
            if !FULLSCREEN.load(SeqCst) {
                // Dragging a maximized window off the title bar / resizing it
                // is a user restore: stop re-applying the maximize.
                if WANT_ZOOMED.load(SeqCst)
                    && unsafe { IsZoomed(hwnd) } == 0
                    && FRAME.load(SeqCst) > ZOOM_HOLD_UNTIL.load(SeqCst)
                {
                    WANT_ZOOMED.store(false, SeqCst);
                }
                request_sync();
            }
            0
        }
        WM_SIZE => {
            let kind = (wparam & 0xFFFF) as u32;
            if kind == SIZE_MAXIMIZED {
                if !RESTORING.load(SeqCst) {
                    save_normal_placement(hwnd);
                    WANT_ZOOMED.store(true, SeqCst);
                }
            } else if kind == SIZE_RESTORED {
                // User-driven unmaximize (or drag restore); Unity's own
                // deferred SetResolution unmaximize arrives nested and never
                // reaches this path.
                if WANT_ZOOMED.load(SeqCst)
                    && !RESTORING.load(SeqCst)
                    && FRAME.load(SeqCst) > ZOOM_HOLD_UNTIL.load(SeqCst)
                    && unsafe { IsZoomed(hwnd) } == 0
                {
                    WANT_ZOOMED.store(false, SeqCst);
                }
            }
            note_size(wparam, lparam);
            DefWindowProcW(hwnd, msg, wparam, lparam)
        }
        WM_WINDOWPOSCHANGING => {
            if FULLSCREEN.load(SeqCst) || MINIMIZED.load(SeqCst) || IsIconic(hwnd) != 0 {
                return DefWindowProcW(hwnd, msg, wparam, lparam);
            }
            if lparam == 0 {
                return CallWindowProcW(orig, hwnd, msg, wparam, lparam);
            }
            let pos = &mut *(lparam as *mut WINDOWPOS);
            if (pos.flags & SWP_NOSIZE) != 0 {
                // Pure move / activation change: let Unity handle it.
                return CallWindowProcW(orig, hwnd, msg, wparam, lparam);
            }
            // Does the requested outer size actually change the client area?
            let style = GetWindowLongPtrW(hwnd, GWL_STYLE) as u32;
            let ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE) as u32;
            let mut frame = RECT::default();
            AdjustWindowRectEx(&mut frame, style, 0, ex);
            let fw = frame.right - frame.left;
            let fh = frame.bottom - frame.top;
            let req_w = pos.cx - fw;
            let req_h = pos.cy - fh;
            let mut cur = RECT::default();
            GetClientRect(hwnd, &mut cur);
            let cur_w = cur.right - cur.left;
            let cur_h = cur.bottom - cur.top;
            if (req_w - cur_w).abs() <= 1 && (req_h - cur_h).abs() <= 1 {
                return CallWindowProcW(orig, hwnd, msg, wparam, lparam);
            }
            // Apply the frame resize ourselves (native, visible while the user
            // drags the border) and defer the swapchain sync to tick().
            let r = DefWindowProcW(hwnd, msg, wparam, lparam);
            if !IN_SIZING.load(SeqCst) && !FULLSCREEN.load(SeqCst) {
                request_sync();
            }
            r
        }
        WM_WINDOWPOSCHANGED | WM_MOVE => DefWindowProcW(hwnd, msg, wparam, lparam),
        WM_SYSCOMMAND => {
            let cmd = (wparam & 0xFFF0) as u32;
            trace(&format!("top WM_SYSCOMMAND cmd 0x{:x}", cmd));
            if cmd == SC_CLOSE {
                // Let Unity run its normal quit path.
                return CallWindowProcW(orig, hwnd, msg, wparam, lparam);
            }
            if cmd == SC_MINIMIZE {
                // Keep WANT_ZOOMED: restoring a minimized maximized window
                // must come back maximized.
                trace(&format!("top WM_SYSCOMMAND 0x{:x} -> DefWindowProcW", cmd));
                return DefWindowProcW(hwnd, msg, wparam, lparam);
            }
            if cmd == SC_MAXIMIZE {
                if unsafe { IsZoomed(hwnd) } == 0 {
                    save_normal_placement(hwnd);
                }
                WANT_ZOOMED.store(true, SeqCst);
                trace(&format!("top WM_SYSCOMMAND 0x{:x} -> DefWindowProcW", cmd));
                return DefWindowProcW(hwnd, msg, wparam, lparam);
            }
            if cmd == SC_RESTORE {
                if unsafe { IsIconic(hwnd) } == 0 {
                    // Restore button / Win+Down: the user wants a normal window.
                    WANT_ZOOMED.store(false, SeqCst);
                }
                // Restoring from the taskbar while iconic keeps WANT_ZOOMED
                // and restore_window() honours WPF_RESTORETOMAXIMIZED.
                trace("top WM_SYSCOMMAND 0xf120 -> restore placement");
                restore_window(hwnd);
                return 0;
            }
            CallWindowProcW(orig, hwnd, msg, wparam, lparam)
        }
        WM_NCLBUTTONDBLCLK => {
            if wparam as i32 == HTCAPTION {
                if unsafe { IsZoomed(hwnd) } != 0 {
                    WANT_ZOOMED.store(false, SeqCst);
                } else {
                    save_normal_placement(hwnd);
                    WANT_ZOOMED.store(true, SeqCst);
                }
                return DefWindowProcW(hwnd, msg, wparam, lparam);
            }
            CallWindowProcW(orig, hwnd, msg, wparam, lparam)
        }
        WM_ACTIVATE => {
            if FULLSCREEN.load(SeqCst) {
                let active = (wparam & 0xFFFF) as u32;
                let after = if active == WA_INACTIVE {
                    HWND_NOTOPMOST
                } else {
                    HWND_TOPMOST
                };
                // Keep the borderless fullscreen window above the taskbar
                // while active, but release topmost on focus loss so Alt+Tab
                // works normally.
                SetWindowPos(
                    hwnd,
                    after,
                    0,
                    0,
                    0,
                    0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOSENDCHANGING,
                );
            } else if MINIMIZED.load(SeqCst) || IsIconic(hwnd) != 0 {
                // Unity's WndProc reacts to activation of a minimized window
                // by re-applying its own 640x480 windowed placement and even
                // minimizing it again during a taskbar restore. Do not let it
                // see activation while iconic/restoring.
                trace("WM_ACTIVATE while minimized -> DefWindowProcW");
                return DefWindowProcW(hwnd, msg, wparam, lparam);
            }
            CallWindowProcW(orig, hwnd, msg, wparam, lparam)
        }
        WM_CLOSE => {
            trace("top WM_CLOSE -> orig");
            let r = CallWindowProcW(orig, hwnd, msg, wparam, lparam);
            trace(&format!("top WM_CLOSE orig returned {}", r));
            r
        }
        WM_DESTROY => {
            trace("top WM_DESTROY -> orig");
            let r = CallWindowProcW(orig, hwnd, msg, wparam, lparam);
            if HWND.load(SeqCst) == hwnd {
                trace("top WM_DESTROY -> PostQuitMessage(0)");
                PostQuitMessage(0);
            }
            trace(&format!("top WM_DESTROY orig returned {}", r));
            r
        }
        WM_NCDESTROY => {
            trace("top WM_NCDESTROY -> orig");
            let r = CallWindowProcW(orig, hwnd, msg, wparam, lparam);
            if HWND.load(SeqCst) == hwnd {
                HWND.store(0, SeqCst);
            }
            ORIG_PROC.store(0, SeqCst);
            SUBCLASSED.store(false, SeqCst);
            r
        }
        _ => CallWindowProcW(orig, hwnd, msg, wparam, lparam),
    }
}

// ---------------------------------------------------------------------------
// Fullscreen (borderless, covers title bar + taskbar), maximize/restore
// ---------------------------------------------------------------------------

/// Restore/unmaximize the window from a `WM_SYSCOMMAND` handler. During a
/// cross-thread taskbar restore, ShowWindow(SW_RESTORE) is a no-op here;
/// SetWindowPlacement restores reliably and remembers a prior maximize.
unsafe fn restore_window(hwnd: HWND) {
    let mut wp = WINDOWPLACEMENT {
        length: std::mem::size_of::<WINDOWPLACEMENT>() as UINT,
        ..Default::default()
    };
    if GetWindowPlacement(hwnd, &mut wp) != 0 {
        let iconic = IsIconic(hwnd) != 0;
        if iconic {
            let to_max = (wp.flags & WPF_RESTORETOMAXIMIZED) != 0 || WANT_ZOOMED.load(SeqCst);
            wp.showCmd = if to_max {
                SW_SHOWMAXIMIZED
            } else {
                SW_SHOWNORMAL
            };
            if to_max {
                let (l, t, r, b) = (
                    ZOOM_L.load(SeqCst),
                    ZOOM_T.load(SeqCst),
                    ZOOM_R.load(SeqCst),
                    ZOOM_B.load(SeqCst),
                );
                if r - l >= 200 && b - t >= 150 {
                    wp.rcNormalPosition = RECT {
                        left: l,
                        top: t,
                        right: r,
                        bottom: b,
                    };
                }
            }
        } else {
            wp.showCmd = SW_SHOWNORMAL;
        }
        wp.flags = 0;
        let prev_cmd = wp.showCmd;
        let prev_restoring = RESTORING.swap(true, SeqCst);
        let ok = SetWindowPlacement(hwnd, &wp);
        RESTORING.store(prev_restoring, SeqCst);
        log(&format!(
            "restore: showCmd={} flags=0x{:x} normal=({},{} {}x{}) SetWindowPlacement={} iconic={} zoomed={}",
            prev_cmd,
            wp.flags,
            wp.rcNormalPosition.left,
            wp.rcNormalPosition.top,
            wp.rcNormalPosition.right - wp.rcNormalPosition.left,
            wp.rcNormalPosition.bottom - wp.rcNormalPosition.top,
            ok,
            IsIconic(hwnd),
            IsZoomed(hwnd)
        ));
        if ok == 0 {
            ShowWindow(hwnd, SW_RESTORE);
        }
    } else {
        log("restore: GetWindowPlacement failed");
        ShowWindow(hwnd, SW_RESTORE);
    }
    SetForegroundWindow(hwnd);
}

fn enter_fullscreen(hwnd: HWND) {
    if FULLSCREEN.load(SeqCst) {
        return;
    }
    unsafe {
        let style = GetWindowLongPtrW(hwnd, GWL_STYLE) as u32;
        let ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE) as u32;
        let zoomed = IsZoomed(hwnd) != 0;

        let mut wr = RECT::default();
        GetWindowRect(hwnd, &mut wr);

        let mut wp = WINDOWPLACEMENT {
            length: std::mem::size_of::<WINDOWPLACEMENT>() as UINT,
            ..Default::default()
        };
        let have_wp = GetWindowPlacement(hwnd, &mut wp) != 0;

        SAVED_ZOOMED.store(zoomed, SeqCst);
        SAVED_STYLE.store(style & !(WS_MAXIMIZE | WS_MINIMIZE), SeqCst);
        SAVED_EXSTYLE.store(ex, SeqCst);
        if zoomed && have_wp {
            SAVED_L.store(wp.rcNormalPosition.left, SeqCst);
            SAVED_T.store(wp.rcNormalPosition.top, SeqCst);
            SAVED_R.store(wp.rcNormalPosition.right, SeqCst);
            SAVED_B.store(wp.rcNormalPosition.bottom, SeqCst);
        } else {
            SAVED_L.store(wr.left, SeqCst);
            SAVED_T.store(wr.top, SeqCst);
            SAVED_R.store(wr.right, SeqCst);
            SAVED_B.store(wr.bottom, SeqCst);
        }

        let monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as DWORD,
            rcMonitor: RECT::default(),
            rcWork: RECT::default(),
            dwFlags: 0,
        };
        if GetMonitorInfoW(monitor, &mut mi) == 0 {
            log("fullscreen: GetMonitorInfoW failed");
            return;
        }
        let r = mi.rcMonitor;
        let mon_w = r.right - r.left;
        let mon_h = r.bottom - r.top;
        if mon_w < 320 || mon_h < 240 {
            log("fullscreen: invalid monitor size");
            return;
        }

        FULLSCREEN.store(true, SeqCst);

        let fs_style = (style
            & !(WS_CAPTION
                | WS_THICKFRAME
                | WS_MINIMIZEBOX
                | WS_MAXIMIZEBOX
                | WS_SYSMENU
                | WS_BORDER
                | WS_DLGFRAME
                | WS_MAXIMIZE
                | WS_MINIMIZE
                | WS_OVERLAPPED))
            | WS_POPUP
            | WS_VISIBLE;
        let fs_ex = ex & !(WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_DLGMODALFRAME);

        SetWindowLongPtrW(hwnd, GWL_STYLE, fs_style as LONG_PTR);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, fs_ex as LONG_PTR);
        SetWindowPos(
            hwnd,
            HWND_TOPMOST,
            r.left,
            r.top,
            mon_w,
            mon_h,
            SWP_FRAMECHANGED | SWP_SHOWWINDOW,
        );
        request_sync();
        log(&format!(
            "fullscreen on: monitor {}x{} at ({},{}), saved zoomed={} rect=({},{} {}x{})",
            mon_w,
            mon_h,
            r.left,
            r.top,
            zoomed,
            SAVED_L.load(SeqCst),
            SAVED_T.load(SeqCst),
            SAVED_R.load(SeqCst) - SAVED_L.load(SeqCst),
            SAVED_B.load(SeqCst) - SAVED_T.load(SeqCst)
        ));
    }
}

fn exit_fullscreen(hwnd: HWND) {
    if !FULLSCREEN.load(SeqCst) {
        return;
    }
    unsafe {
        let style = SAVED_STYLE.load(SeqCst);
        let ex = SAVED_EXSTYLE.load(SeqCst);
        let zoomed = SAVED_ZOOMED.load(SeqCst);
        let l = SAVED_L.load(SeqCst);
        let t = SAVED_T.load(SeqCst);
        let r = SAVED_R.load(SeqCst);
        let b = SAVED_B.load(SeqCst);

        FULLSCREEN.store(false, SeqCst);
        SetWindowLongPtrW(hwnd, GWL_STYLE, style as LONG_PTR);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex as LONG_PTR);

        if zoomed {
            SetWindowPos(
                hwnd,
                HWND_NOTOPMOST,
                l,
                t,
                r - l,
                b - t,
                SWP_NOACTIVATE | SWP_FRAMECHANGED,
            );
            ShowWindow(hwnd, SW_MAXIMIZE);
        } else {
            SetWindowPos(
                hwnd,
                HWND_NOTOPMOST,
                l,
                t,
                r - l,
                b - t,
                SWP_NOACTIVATE | SWP_FRAMECHANGED,
            );
        }
        request_sync();
        log(&format!(
            "fullscreen off: restore zoomed={} rect=({},{} {}x{})",
            zoomed,
            l,
            t,
            r - l,
            b - t
        ));
    }
}

fn apply_initial(hwnd: HWND) {
    let w = CFG_W.load(SeqCst);
    let h = CFG_H.load(SeqCst);
    if CFG_FS.load(SeqCst) {
        log(&format!("initial: starting fullscreen (config {}x{})", w, h));
        enter_fullscreen(hwnd);
        return;
    }
    unsafe {
        let mut cur = RECT::default();
        GetClientRect(hwnd, &mut cur);
        let cw = cur.right - cur.left;
        let ch = cur.bottom - cur.top;
        if cw != w || ch != h {
            let style = GetWindowLongPtrW(hwnd, GWL_STYLE) as u32;
            let ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE) as u32;
            let mut outer = RECT {
                left: 0,
                top: 0,
                right: w,
                bottom: h,
            };
            AdjustWindowRectEx(&mut outer, style, 0, ex);
            let ow = outer.right - outer.left;
            let oh = outer.bottom - outer.top;
            let mut wr = RECT::default();
            GetWindowRect(hwnd, &mut wr);
            let x = wr.left + ((wr.right - wr.left) - ow) / 2;
            let y = wr.top + ((wr.bottom - wr.top) - oh) / 2;
            SetWindowPos(
                hwnd,
                0,
                x,
                y,
                ow,
                oh,
                SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED,
            );
            log(&format!(
                "initial window client {}x{} -> {}x{} (outer {}x{})",
                cw, ch, w, h, ow, oh
            ));
        } else {
            log(&format!("initial window client already {}x{}", cw, ch));
        }
        request_sync();
    }
}

// ---------------------------------------------------------------------------
// Public C ABI (loaded by GameAssembly.dll / pc_input.cpp)
// ---------------------------------------------------------------------------

#[no_mangle]
pub extern "C" fn lac_window_configure(cb: *const HostCallbacks) {
    if cb.is_null() {
        return;
    }
    let cb = unsafe { &*cb };
    CB_SET_RES.store(cb.set_resolution.map(|f| f as usize).unwrap_or(0), SeqCst);
    CB_ENGINE_W.store(cb.get_engine_width.map(|f| f as usize).unwrap_or(0), SeqCst);
    CB_ENGINE_H.store(cb.get_engine_height.map(|f| f as usize).unwrap_or(0), SeqCst);
    CB_LOG.store(cb.log.map(|f| f as usize).unwrap_or(0), SeqCst);
}

#[no_mangle]
pub extern "C" fn lac_window_start(width: i32, height: i32, fullscreen: i32) {
    CFG_W.store(if width >= 320 { width } else { 1280 }, SeqCst);
    CFG_H.store(if height >= 240 { height } else { 720 }, SeqCst);
    CFG_FS.store(fullscreen != 0, SeqCst);
    APPLIED.store(false, SeqCst);
    STARTED.store(true, SeqCst);
    log(&format!(
        "configured: {}x{} fullscreen={}",
        CFG_W.load(SeqCst),
        CFG_H.load(SeqCst),
        CFG_FS.load(SeqCst)
    ));
}

#[no_mangle]
pub extern "C" fn lac_window_tick() {
    FRAME.fetch_add(1, SeqCst);
    track_fps();
    if !STARTED.load(SeqCst) {
        return;
    }
    let hwnd = ensure_window();
    if hwnd == 0 {
        return;
    }
    let ew = engine_width();
    let eh = engine_height();
    if ew > 0 {
        ENGINE_W.store(ew, SeqCst);
    }
    if eh > 0 {
        ENGINE_H.store(eh, SeqCst);
    }
    if !APPLIED.swap(true, SeqCst) {
        apply_initial(hwnd);
    }
    send_sync(hwnd, false);
    maybe_rezoom(hwnd);
}

#[no_mangle]
pub extern "C" fn lac_window_toggle_fullscreen() {
    let hwnd = ensure_window();
    if hwnd == 0 {
        return;
    }
    if FULLSCREEN.load(SeqCst) {
        exit_fullscreen(hwnd);
    } else {
        enter_fullscreen(hwnd);
    }
    // Apply the new fullscreen/client size to the engine immediately from
    // tick() context (never inside a window procedure).
    send_sync(hwnd, true);
}

/// Returns the real client size and engine mode (always Windowed = 3) used by
/// `KeepGameResolution` so the game's own `Screen.SetResolution` calls cannot
/// shrink/maximize/unmaximize the window.
#[no_mangle]
pub extern "C" fn lac_window_client_size(
    width: *mut i32,
    height: *mut i32,
    mode: *mut i32,
) -> bool {
    if width.is_null() || height.is_null() || mode.is_null() {
        return false;
    }
    let hwnd = HWND.load(SeqCst);
    if hwnd == 0 || unsafe { IsWindow(hwnd) } == 0 {
        return false;
    }
    let mut c = RECT::default();
    if unsafe { GetClientRect(hwnd, &mut c) } == 0 {
        return false;
    }
    let cw = c.right - c.left;
    let ch = c.bottom - c.top;
    if cw < 64 || ch < 64 {
        return false;
    }
    unsafe {
        *width = cw;
        *height = ch;
        *mode = 3;
    }
    true
}

#[no_mangle]
pub extern "C" fn lac_window_is_fullscreen() -> bool {
    FULLSCREEN.load(SeqCst)
}
