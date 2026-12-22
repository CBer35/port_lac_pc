#include "pc_input.h"

#include "il2cpp-api.h"
#include "il2cpp-class-internals.h"
#include "il2cpp-object-internals.h"
#include "recomp_log.h"
#include "vm/InternalCalls.h"
#include "vm/String.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <Xinput.h>
#include <roapi.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

extern "C" Il2CppObject* dur_orig_il2cpp_runtime_invoke(const MethodInfo*, void*, void**, Il2CppException**);

namespace recomp::pc
{
    namespace
    {
        enum Action { Jump, Slide, Left, Right, LeanLeft, LeanRight, Pause, Fullscreen, ActionCount };
        enum LacAction
        {
            LMoveForward, LMoveBack, LMoveLeft, LMoveRight, LSprint, LJump, LCrouch,
            LFire, LAim, LReload, LInteract, LVehicle, LCamera, LChat, LWeaponWheel, LPause,
            LHorn, LLights, LHandbrake, LFullscreen, LMelee, LacActionCount
        };
        using Keys = std::array<std::vector<int>, ActionCount>;
        using LacKeys = std::array<std::vector<int>, LacActionCount>;
        struct Settings
        {
            std::filesystem::path root;
            bool enabled = false, fullScreen = false, xinput = true;
            bool nativeEscape = false;
            int width = 1920, height = 1080, fps = 60;
            float sensitivity = 0.85f, volume = 1.0f;
            Keys keys{{{ 'W', VK_UP, VK_SPACE }, { 'S', VK_DOWN }, { VK_LEFT }, { VK_RIGHT },
                       { 'A' }, { 'D' }, { VK_ESCAPE }, { VK_F11 }}};
            std::string updateClass, pauseMethod, startedField, overField, pausedField;
            // Los Angeles Crimes profile (PC controls + IME/keyboard null-object).
            bool lac = false;
            // Keep the crash fixes/profile data path but let the stock
            // UnityEngine.Input icalls answer every key/axis/cursor query.
            bool nativeInput = false;
            bool invertY = false;
            float mouseSensitivity = 1.0f;
            // T30: nivel de calidad efectivo (-1 = original del juego,
            // 0 Fastest, 1 Fast, 2 Simple). Lo aplica QualityApply().
            int quality = 2;
            LacKeys actions{{
                { 'W' },                      // MoveForward
                { 'S' },                      // MoveBack
                { 'A' },                      // MoveLeft
                { 'D' },                      // MoveRight
                { VK_LSHIFT },                // Sprint
                { VK_SPACE },                 // Jump
                { 'C', VK_LCONTROL },         // Crouch
                { VK_LBUTTON },               // Fire
                { VK_RBUTTON },               // Aim
                { 'R' },                      // Reload
                { 'E' },                      // Interact
                { 'F' },                      // Vehicle
                { 'V' },                      // Camera
                { 'T' },                      // Chat
                { VK_TAB },                   // WeaponWheel
                { VK_ESCAPE },                // Pause
                { 'G' },                      // Horn
                { 'X' },                      // Lights
                { VK_SPACE },                 // Handbrake
                { VK_F11 },                   // Fullscreen
                { 'Q' },                      // Melee / secondary
            }};
        };

        int VirtualKey(std::wstring_view rawName)
        {
            std::wstring name(rawName);
            for (wchar_t& ch : name)
                if (ch >= L'a' && ch <= L'z')
                    ch = wchar_t(ch - L'a' + L'A');
            if (name.size() == 1 && name.front() >= L'0' && name.front() <= L'Z' &&
                (name.front() <= L'9' || name.front() >= L'A'))
                return name.front();
            static const std::pair<std::wstring_view, int> names[] = {
                {L"UP", VK_UP}, {L"DOWN", VK_DOWN}, {L"LEFT", VK_LEFT}, {L"RIGHT", VK_RIGHT},
                {L"SPACE", VK_SPACE}, {L"ESC", VK_ESCAPE}, {L"ESCAPE", VK_ESCAPE},
                {L"ENTER", VK_RETURN}, {L"RETURN", VK_RETURN},
                {L"SHIFT", VK_SHIFT}, {L"CTRL", VK_CONTROL}, {L"CONTROL", VK_CONTROL}, {L"TAB", VK_TAB},
                {L"BACKSPACE", VK_BACK}, {L"DELETE", VK_DELETE}, {L"HOME", VK_HOME}, {L"END", VK_END},
                {L"PGUP", VK_PRIOR}, {L"PGDN", VK_NEXT}, {L"INSERT", VK_INSERT},
                {L"LSHIFT", VK_LSHIFT}, {L"RSHIFT", VK_RSHIFT},
                {L"LEFTSHIFT", VK_LSHIFT}, {L"RIGHTSHIFT", VK_RSHIFT},
                {L"LCTRL", VK_LCONTROL}, {L"RCTRL", VK_RCONTROL},
                {L"LEFTCTRL", VK_LCONTROL}, {L"RIGHTCTRL", VK_RCONTROL},
                {L"LEFTCONTROL", VK_LCONTROL}, {L"RIGHTCONTROL", VK_RCONTROL},
                {L"LALT", VK_LMENU}, {L"RALT", VK_RMENU}, {L"ALT", VK_MENU},
                {L"LEFTALT", VK_LMENU}, {L"RIGHTALT", VK_RMENU},
                {L"MOUSE0", VK_LBUTTON}, {L"LMB", VK_LBUTTON}, {L"LEFTMOUSE", VK_LBUTTON},
                {L"MOUSE1", VK_RBUTTON}, {L"RMB", VK_RBUTTON}, {L"RIGHTMOUSE", VK_RBUTTON},
                {L"MOUSE2", VK_MBUTTON}, {L"MMB", VK_MBUTTON}, {L"MIDDLEMOUSE", VK_MBUTTON},
                {L"MOUSE3", VK_XBUTTON1}, {L"MOUSE4", VK_XBUTTON2},
            };
            for (const auto& pair : names)
                if (name == pair.first)
                    return pair.second;
            if (name.size() >= 2 && name.size() <= 3 && name.front() == L'F' &&
                std::all_of(name.begin() + 1, name.end(), [](wchar_t digit) { return digit >= L'0' && digit <= L'9'; }))
            {
                int n = std::stoi(std::wstring(name.substr(1)));
                if (n >= 1 && n <= 24)
                    return VK_F1 + n - 1;
            }
            return 0;
        }

        Settings LoadSettings()
        {
            wchar_t path[32768];
            DWORD size = GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
            Settings cfg;
            if (!size || size == std::size(path))
                return cfg;
            cfg.root = std::filesystem::path(std::wstring(path, size)).parent_path();
            std::ifstream file(cfg.root / L"PCSettings.json", std::ios::binary);
            if (!file)
                return cfg;
            cfg.enabled = true;
            try
            {
                const std::string utf8((std::istreambuf_iterator<char>(file)), {});
                using winrt::Windows::Data::Json::JsonObject;
                // The JSON reader is a WinRT component. Unity may already have
                // initialized the main thread as STA.
                const HRESULT init = RoInitialize(RO_INIT_MULTITHREADED);
                struct Apartment
                {
                    HRESULT status;
                    ~Apartment() { if (SUCCEEDED(status)) RoUninitialize(); }
                } apartment{init};
                auto json = JsonObject::Parse(winrt::to_hstring(utf8));
                cfg.nativeInput = json.GetNamedBoolean(L"nativeInput", false);
                cfg.lac = (json.HasKey(L"profile") &&
                           winrt::to_string(json.GetNamedString(L"profile", L"")) == "lac") ||
                          json.HasKey(L"actions") || cfg.nativeInput;
                auto number = [&](const wchar_t* key, double fallback, double min, double max) {
                    double value = json.GetNamedNumber(key, fallback);
                    return std::isfinite(value) ? std::clamp(value, min, max) : fallback;
                };
                auto resolution = json.GetNamedObject(L"resolution", JsonObject());
                cfg.width = int(std::clamp(resolution.GetNamedNumber(L"width", cfg.width), 640.0, 7680.0));
                cfg.height = int(std::clamp(resolution.GetNamedNumber(L"height", cfg.height), 360.0, 4320.0));
                cfg.fullScreen = json.GetNamedBoolean(L"fullscreen", cfg.fullScreen);
                cfg.xinput = json.GetNamedBoolean(L"xinput", cfg.xinput);
                int fps = int(number(L"fpsLimit", cfg.fps, 0, cfg.lac ? 240.0 : 120.0));
                if (cfg.lac || fps == 0 || fps == 60 || fps == 120)
                    cfg.fps = fps;
                cfg.sensitivity = float(number(L"lateralSensitivity", cfg.sensitivity, 0, 2));
                cfg.volume = float(number(L"volume", cfg.volume, 0, 1));
                cfg.invertY = json.GetNamedBoolean(L"invertY", false);
                cfg.mouseSensitivity = float(number(L"mouseSensitivity", cfg.mouseSensitivity, 0.05, 10.0));
                auto game = json.GetNamedObject(L"game", JsonObject());
                cfg.nativeEscape = game.GetNamedBoolean(L"nativeEscape", false);
                cfg.updateClass = winrt::to_string(game.GetNamedString(L"updateClass", L""));
                cfg.pauseMethod = winrt::to_string(game.GetNamedString(L"pauseMethod", L""));
                cfg.startedField = winrt::to_string(game.GetNamedString(L"startedField", L""));
                cfg.overField = winrt::to_string(game.GetNamedString(L"overField", L""));
                cfg.pausedField = winrt::to_string(game.GetNamedString(L"pausedField", L""));
                auto keys = json.GetNamedObject(L"keys", JsonObject());
                const wchar_t* names[] = {L"jump", L"slide", L"turnLeft", L"turnRight",
                    L"leanLeft", L"leanRight", L"pause", L"fullscreen"};
                for (size_t i = 0; i < cfg.keys.size(); ++i)
                {
                    if (!keys.HasKey(names[i]))
                        continue;
                    std::vector<int> bindings;
                    for (const auto& item : keys.GetNamedArray(names[i]))
                    {
                        const auto name = item.GetString();
                        int key = VirtualKey({name.c_str(), name.size()});
                        if (key)
                            bindings.push_back(key);
                    }
                    if (!bindings.empty())
                        cfg.keys[i] = std::move(bindings);
                }
                if (cfg.lac)
                {
                    auto actions = json.GetNamedObject(L"actions", JsonObject());
                    const wchar_t* actionNames[LacActionCount] = {
                        L"moveForward", L"moveBack", L"moveLeft", L"moveRight", L"sprint", L"jump", L"crouch",
                        L"fire", L"aim", L"reload", L"interact", L"vehicle", L"camera", L"chat", L"weaponWheel",
                        L"pause", L"horn", L"lights", L"handbrake", L"fullscreen", L"melee"};
                    for (size_t i = 0; i < cfg.actions.size(); ++i)
                    {
                        if (!actions.HasKey(actionNames[i]))
                            continue;
                        std::vector<int> bindings;
                        for (const auto& item : actions.GetNamedArray(actionNames[i]))
                        {
                            const auto name = item.GetString();
                            int key = VirtualKey({name.c_str(), name.size()});
                            if (key)
                                bindings.push_back(key);
                        }
                        if (!bindings.empty())
                            cfg.actions[i] = std::move(bindings);
                    }
                    // T30: "quality": "simple" (defecto si falta), "fast",
                    // "fastest" u "original" (no tocar la calidad del juego).
                    std::string quality = "simple";
                    if (json.HasKey(L"quality"))
                    {
                        const auto val = json.GetNamedValue(L"quality");
                        if (val.ValueType() == winrt::Windows::Data::Json::JsonValueType::String)
                            quality = winrt::to_string(val.GetString());
                        else
                            Log("PC input LAC: non-string 'quality' in PCSettings.json; using simple");
                    }
                    for (char& ch : quality)
                        if (ch >= 'A' && ch <= 'Z')
                            ch = char(ch - 'A' + 'a');
                    if (quality == "original")
                        cfg.quality = -1;
                    else if (quality == "fastest")
                        cfg.quality = 0;
                    else if (quality == "fast")
                        cfg.quality = 1;
                    else if (quality == "simple" || quality == "auto" || quality.empty())
                        cfg.quality = 2;
                    else
                    {
                        cfg.quality = 2;
                        Log("PC input LAC: unknown quality '%s' in PCSettings.json; using simple",
                            quality.c_str());
                    }
                }
            }
            catch (const winrt::hresult_error& error)
            {
                Log("PC input: could not read PCSettings.json (0x%08x)", unsigned(error.code().value));
            }
            Log("PC input: config loaded (lac=%d nativeInput=%d %dx%d fullscreen=%d fps=%d quality=%d)",
                cfg.lac ? 1 : 0, cfg.nativeInput ? 1 : 0, cfg.width, cfg.height,
                cfg.fullScreen ? 1 : 0, cfg.fps, cfg.quality);
            return cfg;
        }

        const Settings& Config()
        {
            static const Settings settings = LoadSettings();
            return settings;
        }

        template<class T>
        T Resolve(const char* name)
        {
            return reinterpret_cast<T>(il2cpp::vm::InternalCalls::Resolve(name));
        }

        HWND UnityWindow()
        {
            HWND result = nullptr;
            EnumWindows([](HWND hwnd, LPARAM found) -> BOOL {
                DWORD pid;
                GetWindowThreadProcessId(hwnd, &pid);
                wchar_t name[32];
                if (pid == GetCurrentProcessId() && GetClassNameW(hwnd, name, int(std::size(name))) &&
                    std::wcscmp(name, L"UnityWndClass") == 0)
                {
                    *reinterpret_cast<HWND*>(found) = hwnd;
                    return FALSE;
                }
                return TRUE;
            }, reinterpret_cast<LPARAM>(&result));
            return result;
        }

        using GetPadState = DWORD (WINAPI*)(DWORD, XINPUT_STATE*);
        GetPadState LoadXInput()
        {
            HMODULE module = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            return module ? reinterpret_cast<GetPadState>(GetProcAddress(module, "XInputGetState")) : nullptr;
        }

        HWND window;
        RECT windowedRect{};
        LONG_PTR windowedStyle = WS_OVERLAPPEDWINDOW;
        bool borderless, applied;
        bool pausePressed;
        float tilt;
        Swipe currentSwipe{};
        int swipeStep = 3;
        int lastFrame = -1;
        std::array<bool, ActionCount> previous{};
        std::deque<Action> queued;

        bool TraceInput()
        {
            static const bool tracing = GetEnvironmentVariableW(L"DUR_PC_TRACE", nullptr, 0) != 0;
            return tracing;
        }

        void TraceFrame(int frame)
        {
            if (!TraceInput())
                return;
            using Clock = std::chrono::steady_clock;
            auto now = Clock::now();
            static auto time = now;
            static int first = frame;
            const double elapsed = std::chrono::duration<double>(now - time).count();
            if (elapsed >= 5.0)
            {
                Log("PC input: %.1f measured FPS", (frame - first) / elapsed);
                time = now;
                first = frame;
            }
        }

        struct RefreshRate { uint32_t numerator, denominator; };

        // ---- Rust window host (lac_windowing.dll, recomp/windowing_rs) ----
        // All window/swapchain policy lives in the Rust cdylib. This file only
        // provides engine callbacks (Screen.SetResolution / get_width/height)
        // and calls tick() once per frame outside any window procedure.
        struct LacWinCallbacks
        {
            void (*set_resolution)(int, int, int);
            int (*get_engine_width)();
            int (*get_engine_height)();
            void (*log)(const unsigned char*, size_t);
        };

        struct LacWinApi
        {
            HMODULE module = nullptr;
            void (*configure)(const LacWinCallbacks*) = nullptr;
            void (*start)(int, int, int) = nullptr;
            void (*tick)() = nullptr;
            void (*toggle)() = nullptr;
            bool (*client_size)(int*, int*, int*) = nullptr;
            bool (*is_fullscreen)() = nullptr;
            bool ok() const
            {
                return module && configure && start && tick && toggle && client_size && is_fullscreen;
            }
        };

        void LacWinLogSink(const unsigned char* data, size_t length)
        {
            if (!data || !length)
                return;
            const std::string line(reinterpret_cast<const char*>(data), length);
            Log("window host: %s", line.c_str());
        }

        void LacWinSetResolution(int width, int height, int mode)
        {
            using SetResolution = void (*)(int, int, int, const RefreshRate*);
            static auto set = Resolve<SetResolution>(
                "UnityEngine.Screen::SetResolution_Injected(System.Int32,System.Int32,UnityEngine.FullScreenMode,UnityEngine.RefreshRate&)");
            if (!set)
            {
                Log("PC input LAC: window host: SetResolution icall unavailable");
                return;
            }
            const RefreshRate preferred{0, 1};
            set(width, height, mode, &preferred);
        }

        int LacWinEngineWidth()
        {
            static auto get = Resolve<int (*)()>("UnityEngine.Screen::get_width()");
            return get ? get() : 0;
        }

        int LacWinEngineHeight()
        {
            static auto get = Resolve<int (*)()>("UnityEngine.Screen::get_height()");
            return get ? get() : 0;
        }

        HMODULE LoadLacWinModule()
        {
            wchar_t path[32768];
            DWORD size = GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
            if (size && size < std::size(path))
            {
                const std::filesystem::path dll =
                    std::filesystem::path(std::wstring(path, size)).parent_path() / L"lac_windowing.dll";
                if (HMODULE module = LoadLibraryW(dll.c_str()))
                    return module;
            }
            if (HMODULE game = GetModuleHandleW(L"GameAssembly.dll"))
            {
                size = GetModuleFileNameW(game, path, DWORD(std::size(path)));
                if (size && size < std::size(path))
                {
                    const std::filesystem::path dll =
                        std::filesystem::path(std::wstring(path, size)).parent_path() / L"lac_windowing.dll";
                    if (HMODULE module = LoadLibraryW(dll.c_str()))
                        return module;
                }
            }
            return LoadLibraryW(L"lac_windowing.dll");
        }

        const LacWinApi& LacWin()
        {
            static const LacWinApi api = [] {
                LacWinApi a;
                a.module = LoadLacWinModule();
                if (!a.module)
                {
                    Log("PC input LAC: could not load lac_windowing.dll (error %lu)", GetLastError());
                    return a;
                }
                auto sym = [&](const char* name) { return GetProcAddress(a.module, name); };
                a.configure = reinterpret_cast<void (*)(const LacWinCallbacks*)>(sym("lac_window_configure"));
                a.start = reinterpret_cast<void (*)(int, int, int)>(sym("lac_window_start"));
                a.tick = reinterpret_cast<void (*)()>(sym("lac_window_tick"));
                a.toggle = reinterpret_cast<void (*)()>(sym("lac_window_toggle_fullscreen"));
                a.client_size = reinterpret_cast<bool (*)(int*, int*, int*)>(sym("lac_window_client_size"));
                a.is_fullscreen = reinterpret_cast<bool (*)()>(sym("lac_window_is_fullscreen"));
                if (!a.ok())
                {
                    Log("PC input LAC: lac_windowing.dll is missing exports");
                    a.module = nullptr;
                    return a;
                }
                static const LacWinCallbacks callbacks{
                    &LacWinSetResolution, &LacWinEngineWidth, &LacWinEngineHeight, &LacWinLogSink};
                a.configure(&callbacks);
                return a;
            }();
            return api;
        }

        bool LacWindowStart(int width, int height, bool fullscreen)
        {
            const LacWinApi& api = LacWin();
            if (!api.ok())
                return false;
            api.start(width, height, fullscreen ? 1 : 0);
            return true;
        }

        void LacWindowTick()
        {
            const LacWinApi& api = LacWin();
            if (api.ok())
                api.tick();
        }

        bool LacWindowToggleFullscreen()
        {
            const LacWinApi& api = LacWin();
            if (!api.ok())
                return false;
            api.toggle();
            borderless = api.is_fullscreen();
            return true;
        }

        bool LacWindowClientSize(int* width, int* height, int* mode)
        {
            const LacWinApi& api = LacWin();
            return api.ok() && api.client_size(width, height, mode);
        }

        namespace lac
        {
            void ToggleFullscreenLac()
            {
                if (!LacWindowToggleFullscreen())
                    Log("PC input LAC: window host unavailable; cannot toggle fullscreen");
            }
        }
        bool SetUnityResolution(bool fullscreen)
        {
            using SetResolution = void (*)(int, int, int, const RefreshRate*);
            static auto set = Resolve<SetResolution>(
                "UnityEngine.Screen::SetResolution_Injected(System.Int32,System.Int32,UnityEngine.FullScreenMode,UnityEngine.RefreshRate&)");
            if (!set)
                return false;
            const auto& cfg = Config();
            const RefreshRate preferred{0, 1};
            set(cfg.width, cfg.height, fullscreen ? 1 : 3, &preferred);
            borderless = fullscreen;
            return true;
        }

        void ToggleFullscreen()
        {
            if (!window)
                return;
            if (SetUnityResolution(!borderless))
            {
                Log("PC input: Unity fullscreen %s", borderless ? "on" : "off");
                return;
            }
            if (borderless)
            {
                SetWindowLongPtrW(window, GWL_STYLE, windowedStyle);
                SetWindowPos(window, nullptr, windowedRect.left, windowedRect.top,
                    windowedRect.right - windowedRect.left, windowedRect.bottom - windowedRect.top,
                    SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
            }
            else
            {
                MONITORINFO info{sizeof(info)};
                if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info) || !GetWindowRect(window, &windowedRect))
                    return;
                windowedStyle = GetWindowLongPtrW(window, GWL_STYLE);
                SetWindowLongPtrW(window, GWL_STYLE, (windowedStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
                const auto& rect = info.rcMonitor;
                SetWindowPos(window, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                    SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
            }
            borderless = !borderless;
            Log("PC input: fullscreen %s", borderless ? "on" : "off");
        }

        namespace lac { void QualityApply(); }

        void ApplySettings(const Settings& cfg)
        {
            if (applied || !window)
                return;
            applied = true;
            bool resolutionOk = false;
            if (cfg.lac)
            {
                resolutionOk = LacWindowStart(cfg.width, cfg.height, cfg.fullScreen);
                if (resolutionOk)
                {
                    borderless = cfg.fullScreen;
                    Log("PC input LAC: Rust window host started (%dx%d fullscreen=%d)",
                        cfg.width, cfg.height, cfg.fullScreen ? 1 : 0);
                }
                else
                {
                    Log("PC input LAC: Rust window host unavailable (lac_windowing.dll)");
                }
            }
            else
            {
                resolutionOk = SetUnityResolution(cfg.fullScreen);
                if (!resolutionOk)
                {
                    RECT rect{0, 0, cfg.width, cfg.height};
                    AdjustWindowRectEx(&rect, DWORD(GetWindowLongPtrW(window, GWL_STYLE)), FALSE,
                        DWORD(GetWindowLongPtrW(window, GWL_EXSTYLE)));
                    SetWindowPos(window, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
                    if (cfg.fullScreen) ToggleFullscreen();
                }
            }
            if (cfg.lac)
                lac::QualityApply();
            auto frameRate = Resolve<void (*)(int)>("UnityEngine.Application::set_targetFrameRate(System.Int32)");
            auto sync = Resolve<void (*)(int)>("UnityEngine.QualitySettings::set_vSyncCount(System.Int32)");
            auto volume = Resolve<void (*)(float)>("UnityEngine.AudioListener::set_volume(System.Single)");
            if (sync) sync(0);
            if (frameRate) frameRate(cfg.fps ? cfg.fps : -1);
            if (volume) volume(cfg.volume);
            Log("PC input: keyboard/XInput enabled, %dx%d, Unity resolution=%s, FPS API=%s, vsync API=%s, volume API=%s",
                cfg.width, cfg.height, resolutionOk ? "available" : "missing",
                frameRate ? "available" : "missing", sync ? "available" : "missing",
                volume ? "available" : "missing");
        }

        struct Vector3 { float x, y, z; };
        void Acceleration(Vector3* result)
        {
            *result = {Tilt(), 0.0f, -1.0f};
        }

        bool StateFlag(const MethodInfo* method, void* object, const std::string& name, bool whenUnavailable)
        {
            if (name.empty())
                return whenUnavailable;
            auto field = il2cpp_class_get_field_from_name(method->klass, name.c_str());
            if (!field)
                return whenUnavailable;
            bool value = false;
            il2cpp_field_get_value(static_cast<Il2CppObject*>(object), field, &value);
            return value;
        }

        // ---- Los Angeles Crimes: teclado/ratón de PC sobre las icalls Android ----
        namespace lac
        {
            // Defined later; used by the stock/custom input wrappers too.
            bool InEditor();
            bool InEditorScene();
            bool InGameplay();
            bool PhoneOpen();
            bool StockCursorFree();
            bool GameplayActive();
            bool PlayerWeaponInputInert();
            bool InKillFeedUpdate();

            // ---- T30: calidad efectiva de UnityEngine.QualitySettings ----
            // PCSettings.json "quality" fuerza por icall un nivel de calidad
            // de los que ya trae el juego en globalgamemanagers: "simple"
            // (nivel 2, por defecto), "fast" (1), "fastest" (0) u "original"
            // (-1, no se toca nada). Ademas de SetQualityLevel se topan los
            // setters que los scripts del juego reaplican despues
            // (SettingsControl, GtaMenuControl, PlayerKillFeed,
            // DayCycleLightsManager, AdaptiveLOD...).
            struct QualityLimits
            {
                int32_t level;
                int32_t pixelLight;
                int32_t shadows;
                int32_t shadowResolution;
                float shadowDistance;
                float lodBias;
                int32_t mipmapLimit;
                int32_t skinWeights;
            };
            constexpr QualityLimits kQualityLimits[] = {
                {0, 0, 0, 0, 15.0f, 0.3f, 1, 1},  // Fastest (sin sombras, texturas 1/2, 1 hueso)
                {1, 0, 1, 0, 20.0f, 0.4f, 0, 2},  // Fast (0 pixel lights, sombras duras)
                {2, 1, 1, 0, 20.0f, 0.7f, 0, 2},  // Simple (1 pixel light, 1 cascada, dist 20)
            };
            const QualityLimits* ActiveQualityLimits()
            {
                const auto& cfg = Config();
                if (!cfg.lac || cfg.quality < 0 || cfg.quality > 2)
                    return nullptr;
                return &kQualityLimits[cfg.quality];
            }
            void ApplyFrameSettings()
            {
                const auto& cfg = Config();
                static auto sync = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_vSyncCount(System.Int32)");
                static auto frameRate = Resolve<void (*)(int32_t)>(
                    "UnityEngine.Application::set_targetFrameRate(System.Int32)");
                if (sync)
                    sync(0);
                if (frameRate)
                    frameRate(cfg.fps ? cfg.fps : -1);
            }
            void QualityApply()
            {
                const auto& cfg = Config();
                if (!cfg.lac)
                    return;
                const QualityLimits* lim = ActiveQualityLimits();
                if (!lim)
                {
                    Log("PC input LAC: quality override off (original)");
                    return;
                }
                auto setLevel = Resolve<void (*)(int32_t, bool)>(
                    "UnityEngine.QualitySettings::SetQualityLevel(System.Int32,System.Boolean)");
                const bool levelApplied = setLevel != nullptr;
                if (setLevel)
                    setLevel(lim->level, true);
                // Topes por si SetQualityLevel falta o algun ajuste del preset
                // lo reescribe el propio motor/scripts.
                auto setPixels = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_pixelLightCount(System.Int32)");
                auto setShadows = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_shadows(UnityEngine.ShadowQuality)");
                auto setShadowRes = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_shadowResolution(UnityEngine.ShadowResolution)");
                auto setShadowDist = Resolve<void (*)(float)>(
                    "UnityEngine.QualitySettings::set_shadowDistance(System.Single)");
                auto setLod = Resolve<void (*)(float)>(
                    "UnityEngine.QualitySettings::set_lodBias(System.Single)");
                auto setAa = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_antiAliasing(System.Int32)");
                auto setAniso = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_anisotropicFiltering(UnityEngine.AnisotropicFiltering)");
                auto setMipmap = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_globalTextureMipmapLimit(System.Int32)");
                auto setSkin = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_skinWeights(UnityEngine.SkinWeights)");
                if (setPixels) setPixels(lim->pixelLight);
                if (setShadows) setShadows(lim->shadows);
                if (setShadowRes) setShadowRes(lim->shadowResolution);
                if (setShadowDist) setShadowDist(lim->shadowDistance);
                if (setLod) setLod(lim->lodBias);
                if (setAa) setAa(0);
                if (setAniso) setAniso(0);
                if (setMipmap) setMipmap(lim->mipmapLimit);
                if (setSkin) setSkin(lim->skinWeights);
                ApplyFrameSettings();
                Log("PC input LAC: quality mode %d -> level %d (%s), pixelLightCount<=%d, shadows<=%d, "
                    "shadowDistance<=%.0f, lodBias<=%.2f, mipmapLimit>=%d, skinWeights<=%d",
                    cfg.quality, lim->level, levelApplied ? "applied" : "SetQualityLevel missing",
                    lim->pixelLight, lim->shadows, lim->shadowDistance, lim->lodBias,
                    lim->mipmapLimit, lim->skinWeights);
            }
            void QsSetQualityLevel(int32_t index, bool applyExpensive)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(int32_t, bool)>(
                    "UnityEngine.QualitySettings::SetQualityLevel(System.Int32,System.Boolean)");
                if (!orig)
                    return;
                if (lim && (index < 0 || index > lim->level))
                    index = lim->level;
                orig(index, applyExpensive);
                if (lim)
                    ApplyFrameSettings();
            }
            void QsSetShadowDistance(float value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(float)>(
                    "UnityEngine.QualitySettings::set_shadowDistance(System.Single)");
                if (!orig)
                    return;
                if (lim && value > lim->shadowDistance)
                    value = lim->shadowDistance;
                orig(value);
            }
            void QsSetPixelLightCount(int32_t value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_pixelLightCount(System.Int32)");
                if (!orig)
                    return;
                if (lim && value > lim->pixelLight)
                    value = lim->pixelLight;
                orig(value);
            }
            void QsSetLodBias(float value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(float)>(
                    "UnityEngine.QualitySettings::set_lodBias(System.Single)");
                if (!orig)
                    return;
                if (lim && value > lim->lodBias)
                    value = lim->lodBias;
                orig(value);
            }
            void QsSetShadows(int32_t value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_shadows(UnityEngine.ShadowQuality)");
                if (!orig)
                    return;
                if (lim && value > lim->shadows)
                    value = lim->shadows;
                orig(value);
            }
            void QsSetShadowResolution(int32_t value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_shadowResolution(UnityEngine.ShadowResolution)");
                if (!orig)
                    return;
                if (lim && value > lim->shadowResolution)
                    value = lim->shadowResolution;
                orig(value);
            }
            void QsSetAntiAliasing(int32_t value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_antiAliasing(System.Int32)");
                if (!orig)
                    return;
                if (lim)
                    value = 0;
                orig(value);
            }
            void QsSetAnisotropicFiltering(int32_t value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_anisotropicFiltering(UnityEngine.AnisotropicFiltering)");
                if (!orig)
                    return;
                if (lim)
                    value = 0;
                orig(value);
            }
            void QsSetGlobalTextureMipmapLimit(int32_t value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_globalTextureMipmapLimit(System.Int32)");
                if (!orig)
                    return;
                if (lim && value < lim->mipmapLimit)
                    value = lim->mipmapLimit;
                orig(value);
            }
            void QsSetSkinWeights(int32_t value)
            {
                const QualityLimits* lim = ActiveQualityLimits();
                static auto orig = Resolve<void (*)(int32_t)>(
                    "UnityEngine.QualitySettings::set_skinWeights(UnityEngine.SkinWeights)");
                if (!orig)
                    return;
                if (lim && value > lim->skinWeights)
                    value = lim->skinWeights;
                orig(value);
            }

            constexpr int kSpanCap = 512;
            constexpr int kPoolSlots = 128;
            constexpr uint64_t kKbDummyHandle = 0x4C41434B4244ULL;

            struct SpanPool
            {
                wchar_t data[kPoolSlots][kSpanCap];
                std::atomic<int> next{0};
            };

            SpanPool& Pool()
            {
                static SpanPool pool;
                return pool;
            }

            wchar_t g_emptyWide[1] = {0};

            bool IsPoolPtr(const void* ptr)
            {
                const uintptr_t value = reinterpret_cast<uintptr_t>(ptr);
                const uintptr_t begin = reinterpret_cast<uintptr_t>(&Pool());
                const uintptr_t end = begin + sizeof(SpanPool);
                return value >= begin && value < end;
            }

            wchar_t* AllocPool(size_t count)
            {
                if (count >= kSpanCap)
                    count = kSpanCap - 1;
                const int slot = Pool().next.fetch_add(1, std::memory_order_relaxed) % kPoolSlots;
                wchar_t* dst = Pool().data[slot];
                dst[count] = 0;
                return dst;
            }

            void WriteSpan(void* spanPtr, const wchar_t* ptr, uint64_t len)
            {
                if (!spanPtr)
                    return;
                *reinterpret_cast<const void**>(spanPtr) = ptr;
                *reinterpret_cast<uint64_t*>(reinterpret_cast<uint8_t*>(spanPtr) + 8) = len;
            }

            std::wstring DecodeWide(const void* data, uint64_t rawLen, bool preferUtf16)
            {
                if (!data || rawLen == 0)
                    return {};
                if (rawLen > 1024)
                    rawLen = 1024;
                const unsigned char* bytes = static_cast<const unsigned char*>(data);
                bool utf16 = preferUtf16;
                if (!utf16)
                {
                    if (rawLen == 1)
                        utf16 = true;
                    else if (rawLen >= 2 && bytes[1] == 0 && bytes[0] != 0)
                        utf16 = true;
                    else if (rawLen >= 4 && bytes[3] == 0 && bytes[2] != 0)
                        utf16 = true;
                }
                std::wstring out;
                if (utf16)
                {
                    if (rawLen > kSpanCap - 1)
                        rawLen = kSpanCap - 1;
                    const size_t units = size_t(rawLen);
                    out.resize(units);
                    for (size_t i = 0; i < units; ++i)
                        out[i] = wchar_t(uint16_t(bytes[2 * i]) | (uint16_t(bytes[2 * i + 1]) << 8));
                    while (!out.empty() && out.back() == 0)
                        out.pop_back();
                }
                else
                {
                    size_t i = 0;
                    while (i < rawLen)
                    {
                        const unsigned char c = bytes[i++];
                        if (!c)
                            break;
                        if (c < 0x80)
                            out.push_back(wchar_t(c));
                        else if ((c & 0xE0) == 0xC0 && i < rawLen)
                        {
                            out.push_back(wchar_t(((c & 0x1F) << 6) | (bytes[i++] & 0x3F)));
                        }
                        else if ((c & 0xF0) == 0xE0 && i + 1 < rawLen)
                        {
                            const wchar_t cp = wchar_t(((c & 0x0F) << 12) | ((bytes[i] & 0x3F) << 6) | (bytes[i + 1] & 0x3F));
                            out.push_back(cp);
                            i += 2;
                        }
                        else if ((c & 0xF8) == 0xF0 && i + 2 < rawLen)
                        {
                            uint32_t cp = ((c & 0x07) << 18) | ((bytes[i] & 0x3F) << 12) |
                                          ((bytes[i + 1] & 0x3F) << 6) | (bytes[i + 2] & 0x3F);
                            i += 3;
                            if (cp >= 0x10000 && cp <= 0x10FFFF)
                            {
                                cp -= 0x10000;
                                out.push_back(wchar_t(0xD800 + (cp >> 10)));
                                out.push_back(wchar_t(0xDC00 + (cp & 0x3FF)));
                            }
                            else
                                out.push_back(L'?');
                        }
                        else
                            out.push_back(L'?');
                    }
                }
                return out;
            }

            std::wstring ReadSpanText(const void* spanPtr)
            {
                if (!spanPtr)
                    return {};
                const void* ptr = *reinterpret_cast<const void* const*>(spanPtr);
                const uint32_t len = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(spanPtr) + 8);
                return DecodeWide(ptr, len, true);
            }

            std::string NarrowAscii(const std::wstring& text)
            {
                std::string out;
                out.reserve(text.size());
                for (wchar_t ch : text)
                    out.push_back(ch >= 32 && ch < 127 ? char(ch) : '?');
                return out;
            }

            std::string Lower(std::string text)
            {
                for (char& ch : text)
                    if (ch >= 'A' && ch <= 'Z')
                        ch = char(ch - 'A' + 'a');
                return text;
            }

            struct LacState
            {
                int frame = -1;
                bool keyHeld[256] = {};
                bool keyPrev[256] = {};
                bool keyDown[256] = {};
                bool keyUp[256] = {};
                bool actionHeld[LacActionCount] = {};
                bool actionPrev[LacActionCount] = {};
                bool actionDown[LacActionCount] = {};
                bool actionUp[LacActionCount] = {};
                float mouseDX = 0;
                float mouseDY = 0;
                bool hadFocus = false;
                int32_t cursorLock = 0;
                bool cursorVisible = true;
                bool cursorHiddenApplied = false;
                bool cursorClipped = false;
                RECT cursorLastClip{};
                bool cursorWasLocked = false;
                POINT cursorLastCenter{};
                bool cursorFreeTrack = false;
                POINT cursorFreeLast{};
                bool kbCreated = false;
                bool kbActive = false;
                int32_t kbStatus = 1;
                int32_t kbLimit = 0;
                int32_t kbSelStart = 0;
                int32_t kbSelLen = 0;
                std::wstring kbText;
                int lastUiFrame = -100000;
                bool uiRootMissingLogged = false;
                bool uiTraceLogged = false;
                bool uiChildrenTraced = false;
                int uiNullAttempts = 0;
                void* hudTf = nullptr;
                bool gameplaySeen = false;
                bool cursorForcedLogged = false;
                bool cursorLockedApplied = false;
                int lastPlayerUpdateFrame = -100000;
                bool gameplayUpdateLogged = false;
                bool inKillFeedUpdate = false;
                int lastChatActiveFrame = -100000;
                bool chatHiddenApplied = false;
                bool chatVisibleLogged = false;
                bool chatHiddenLogged = false;
                int lastChatEnforceFrame = -100000;
                bool driving = false;
                int lastDriveUpdateFrame = -100000;
                bool drivingLogged = false;
                // Local player's controllable helicopter (HelicopterControl
                // Update): +0x118 is NetworkBehaviour.isLocalPlayer, refreshed
                // by SlowUpdate before Controls reads the collective / axes.
                void* heliObject = nullptr;
                int lastHeliUpdateFrame = -100000;
                bool heliLogged = false;
                bool pauseOpen = false;
                int lastPauseUpdateFrame = -100000;
                bool pauseLogged = false;
                bool inVehicleTrigger = false;
                // nativeInput mode: the stock UnityEngine.Input/Windows
                // player mouse stays active; F3 (or Tab's weapon wheel)
                // temporarily frees/shows the cursor during gameplay.
                bool nativeCursorFree = false;
                // Stock/custom profile: F3 toggles freeing the OS cursor so
                // the player can use the desktop pointer without the game
                // recentring/clipping it; gameplay mouse look/fire are muted
                // while the pointer is free.
                bool stockCursorFree = false;
                bool nativeF3Prev = false;
                bool nativeWheelHeld = false;
                bool nativeOverrideActive = false;
                bool nativeModeLogged = false;
                // Map editor scene (LACEditor::Update runs every frame there):
                // the Android editor reads touches for its UI while the game
                // locks/hides the cursor as if it were gameplay. nativeInput
                // frees the cursor and keeps mouse-as-touch for the editor UI.
                int editorUpdateFrame = -100000;
                bool editorLogged = false;
                bool editorOverlaysHidden = false;
                // Real editor state: LACEditor::Update runs for every player in
                // editor-mode maps, but the creator UI/cursor must only take over
                // when LACEditor.editing (+0x68) is actually set.
                void* editorObject = nullptr;
                bool editorEditing = false;
                int editorEditingFrame = -100000;
                // Physical left/right mouse state sampled per frame; fallback
                // for the PS4_R2/PS4_L2 aliases if the stock GetMouseButton
                // icall has not been resolved yet.
                bool nativeAliasMouseRaw[2] = {};
                bool nativeAliasMouseHeld[2] = {};
                bool nativeAliasMouseDown[2] = {};
                bool nativeAliasMouseUp[2] = {};
                // CellPhoneUI (the in-game phone) state, read from its Update.
                // The script toggles +0x20 to show/hide the phone and reads
                // D-PadVertical (<0 = up) / Backspace to open/close it.
                bool phoneShown = false;
                int lastPhoneUpdateFrame = -100000;
                bool phoneLogged = false;
                bool nativeFullscreenPrev = false;
            };

            LacState& State()
            {
                static LacState state;
                return state;
            }

            // Innermost managed method currently invoked through
            // il2cpp_runtime_invoke. nativeInput uses it to scope a couple of
            // input fixes to the method that reads the input (double-click
            // handler, interaction menu) without changing anyone else.
            struct MethodFrame
            {
                const char* klass;
                const char* method;
            };
            // T30: pila fija por hilo en vez de std::vector (evita reservas y
            // realocaciones en cada il2cpp_runtime_invoke; el anidamiento de
            // invocaciones gestionadas es pequeno). Si se llena, los pushes
            // sobrantes se cuentan para que los pops sigan emparejados.
            constexpr size_t kMethodFrameCap = 256;
            struct MethodFrames
            {
                MethodFrame frames[kMethodFrameCap];
                size_t count = 0;
                size_t dropped = 0;
            };
            thread_local MethodFrames g_methodFrames;

            void PushCurrentMethod(const MethodInfo* method)
            {
                if (g_methodFrames.count >= kMethodFrameCap)
                {
                    ++g_methodFrames.dropped;
                    return;
                }
                MethodFrame& frame = g_methodFrames.frames[g_methodFrames.count++];
                frame.klass = nullptr;
                frame.method = nullptr;
                if (method)
                {
                    frame.klass = method->klass ? method->klass->name : nullptr;
                    frame.method = method->name;
                }
            }
            void PopCurrentMethod()
            {
                if (g_methodFrames.dropped)
                    --g_methodFrames.dropped;
                else if (g_methodFrames.count)
                    --g_methodFrames.count;
            }
            const MethodFrame& CurrentMethodFrame()
            {
                return g_methodFrames.frames[g_methodFrames.count - 1];
            }
            bool InMethod(const char* klass, const char* name)
            {
                if (!g_methodFrames.count)
                    return false;
                const MethodFrame& frame = CurrentMethodFrame();
                return frame.klass && frame.method && std::strcmp(frame.klass, klass) == 0 &&
                    std::strcmp(frame.method, name) == 0;
            }
            // True while the engine-invoked PlayerWeapon.Update runs. That
            // method reads PS4_R2/PS4_L2 through CnInputManager and performs
            // the game's real fire/aim logic for the selected weapon slot
            // (on foot and in a normal vehicle seat). CarControl and the other
            // vehicle controllers read the same trigger axes for throttle, so
            // the PC overrides must only restore the axes for this caller.
            bool InPlayerWeaponUpdate()
            {
                if (!g_methodFrames.count)
                    return false;
                const MethodFrame& frame = CurrentMethodFrame();
                return frame.klass && frame.method && std::strcmp(frame.klass, "PlayerWeapon") == 0 &&
                    std::strcmp(frame.method, "Update") == 0;
            }

            // UnityEngine.Application.get_persistentDataPath's icall is the
            // injected span variant. The Android BCL built into the game treats
            // only a leading '/' as an absolute path, so hand it the canonical
            // Windows path with a leading slash; MonoIO/HostPath strips it back
            // to "C:/..." when accessing the filesystem. Keep it under the
            // launcher's userdata/game directory (the player's persistent path)
            // and make sure the directory exists before returning it.
            void PersistentDataPathInjected(void* outSpan)
            {
                if (!outSpan)
                    return;
                auto path = Root() / "userdata" / "game";
                std::error_code error;
                std::filesystem::create_directories(path, error);
                // CharacterSkinManager writes its list and skin textures straight
                // into <persistentDataPath>/skins/characters without creating the
                // folder first; on Android it already exists.
                std::filesystem::create_directories(path / "skins" / "characters", error);
                std::wstring wide = path.generic_wstring();
                if (wide.empty() || wide.front() != L'/')
                    wide.insert(wide.begin(), L'/');
                const size_t count = std::min<size_t>(wide.size(), kSpanCap - 1);
                wchar_t* dst = AllocPool(count);
                if (count)
                    std::memcpy(dst, wide.data(), count * sizeof(wchar_t));
                dst[count] = 0;
                WriteSpan(outSpan, dst, count);
                static bool logged = false;
                if (!logged)
                {
                    logged = true;
                    Log("PC input LAC: persistentDataPath -> %s", NarrowAscii(wide).c_str());
                }
            }

            bool DrivingActive()
            {
                auto& st = State();
                if (!st.driving || st.frame < 0)
                    return false;
                return st.frame - st.lastDriveUpdateFrame <= 30;
            }

            // T29: on foot, holding the fire click while not aiming raises the
            // weapon and fires in the same PlayerWeapon.Update (the axis for
            // PS4_L2 is synthesized from the fire action). Only while the
            // mouse is captured in gameplay: unlocked pointers (F3, phone,
            // maps/editor, weapon wheel) must stay inert for the weapon.
            // Vehicle seats keep their own aim path (T28).
            bool FireAimAssist()
            {
                if (!InPlayerWeaponUpdate() || DrivingActive())
                    return false;
                return !PlayerWeaponInputInert();
            }

            bool IsReadable(const void* ptr, size_t bytes);
            bool InEditor();

            // True while the local player is in a controllable helicopter
            // (HelicopterControl::SlowUpdate sets +0x118 from the occupant
            // PlayerControl's NetworkBehaviour.isLocalPlayer). Cars and
            // motorcycles also read GetButton("W"/"S") on the Android branch,
            // so the T9 remap below must stay scoped to this state.
            bool HelicopterActive()
            {
                auto& st = State();
                if (!st.heliObject || st.frame < 0)
                    return false;
                if (st.lastHeliUpdateFrame < 0 || st.frame - st.lastHeliUpdateFrame > 5)
                    return false;
                if (InEditor())
                    return false;
                const uint8_t* bytes = reinterpret_cast<const uint8_t*>(st.heliObject);
                if (!IsReadable(bytes + 0x118, 1))
                    return false;
                return bytes[0x118] != 0;
            }

            // T9: helicopter collective. Space/Shift = up, Ctrl = down.
            // The game's Android/mobile branch reads GetButton("W") for up,
            // GetButton("S") for down and GetAxis(Horizontal/Vertical) for
            // WASD cyclic movement; its desktop branch reads GetKey(LeftShift)
            // and GetKey(LeftCtrl) plus the same axes.
            bool HeliAscendState(int mode)
            {
                const auto& st = State();
                const bool* keys = mode == 1 ? st.keyDown : mode == 2 ? st.keyUp : st.keyHeld;
                return keys[VK_SPACE] || keys[VK_LSHIFT] || keys[VK_RSHIFT];
            }
            bool HeliDescendState(int mode)
            {
                const auto& st = State();
                const bool* keys = mode == 1 ? st.keyDown : mode == 2 ? st.keyUp : st.keyHeld;
                return keys[VK_LCONTROL] || keys[VK_RCONTROL];
            }

            const char* const kActionNames[LacActionCount] = {
                "moveForward", "moveBack", "moveLeft", "moveRight", "sprint", "jump", "crouch",
                "fire", "aim", "reload", "interact", "vehicle", "camera", "chat", "weaponWheel",
                "pause", "horn", "lights", "handbrake", "fullscreen", "melee"};

            void TraceOnce(const char* kind, const std::string& key)
            {
                if (!TraceInput())
                    return;
                static std::mutex lock;
                static std::unordered_set<std::string> seen;
                std::lock_guard<std::mutex> guard(lock);
                if (seen.insert(std::string(kind) + ":" + key).second)
                    Log("PC input LAC: %s '%s'", kind, key.c_str());
            }

            bool ActionState(int action, int mode)
            {
                if (action < 0 || action >= LacActionCount)
                    return false;
                const auto& st = State();
                return mode == 0 ? st.actionHeld[action] : mode == 1 ? st.actionDown[action] : st.actionUp[action];
            }

            int ActionForName(const std::string& low)
            {
                if (low == "jump") return LJump;
                if (low == "leftshift" || low == "sprint") return LSprint;
                if (low == "c" || low == "crouch" || low == "leftctrl") return LCrouch;
                if (low == "ps4_r2" || low == "fire1" || low == "vehicleweapon" || low == "fire" || low == "weapon") return LFire;
                if (low == "ps4_l2" || low == "fire2" || low == "aim") return LAim;
                if (low == "ps4_r1" || low == "handbrake") return LHandbrake;
                if (low == "r" || low == "reload") return LReload;
                if (low == "e" || low == "interact") return LInteract;
                if (low == "f" || low == "o" || low == "vehicle") return LVehicle;
                if (low == "v" || low == "camera") return LCamera;
                if (low == "t" || low == "chat") return LChat;
                if (low == "tab" || low == "weaponwheel") return LWeaponWheel;
                if (low == "cancel" || low == "pause") return LPause;
                if (low == "h" || low == "horn") return LHorn;
                if (low == "l" || low == "lights") return LLights;
                if (low == "w" || low == "moveforward") return LMoveForward;
                if (low == "s" || low == "moveback") return LMoveBack;
                if (low == "a" || low == "moveleft") return LMoveLeft;
                if (low == "d" || low == "moveright") return LMoveRight;
                if (low == "q" || low == "melee") return LMelee;
                return -1;
            }

            int ActionForVk(int vk)
            {
                if (!vk)
                    return -1;
                const auto& cfg = Config();
                for (size_t a = 0; a < cfg.actions.size(); ++a)
                    for (int key : cfg.actions[a])
                        if (key == vk)
                            return int(a);
                return -1;
            }

            int VkFromKeyCode(int kc)
            {
                if (kc >= 97 && kc <= 122)
                    return kc - 32;
                if (kc >= 48 && kc <= 57)
                    return kc;
                if (kc >= 256 && kc <= 265)
                    return VK_NUMPAD0 + (kc - 256);
                if (kc >= 282 && kc <= 296)
                    return VK_F1 + (kc - 282);
                switch (kc)
                {
                case 8: return VK_BACK;
                case 9: return VK_TAB;
                case 12: return VK_CLEAR;
                case 13: return VK_RETURN;
                case 19: return VK_PAUSE;
                case 27: return VK_ESCAPE;
                case 32: return VK_SPACE;
                case 127: return VK_DELETE;
                case 266: return VK_DECIMAL;
                case 267: return VK_DIVIDE;
                case 268: return VK_MULTIPLY;
                case 269: return VK_SUBTRACT;
                case 270: return VK_ADD;
                case 271: return VK_RETURN;
                case 273: return VK_UP;
                case 274: return VK_DOWN;
                case 275: return VK_RIGHT;
                case 276: return VK_LEFT;
                case 277: return VK_INSERT;
                case 278: return VK_HOME;
                case 279: return VK_END;
                case 280: return VK_PRIOR;
                case 281: return VK_NEXT;
                case 303: return VK_RSHIFT;
                case 304: return VK_LSHIFT;
                case 305: return VK_RCONTROL;
                case 306: return VK_LCONTROL;
                case 307: return VK_RMENU;
                case 308: return VK_LMENU;
                case 323: return VK_LBUTTON;
                case 324: return VK_RBUTTON;
                case 325: return VK_MBUTTON;
                case 326: return VK_XBUTTON1;
                case 327: return VK_XBUTTON2;
                default: return 0;
                }
            }

            int AliasActionForKeyCode(int kc)
            {
                switch (kc)
                {
                case 32: return LJump;
                case 9: return LWeaponWheel;
                case 27: return LPause;
                case 303: case 304: return LSprint;
                case 305: case 306: return LCrouch;
                case 99: return LCrouch;   // KeyCode.C
                case 102: return LVehicle; // KeyCode.F
                case 118: return LCamera;  // KeyCode.V
                case 116: return LChat;    // KeyCode.T
                case 114: return LReload;  // KeyCode.R
                case 101: return LInteract; // KeyCode.E
                case 104: return LHorn;    // KeyCode.H
                case 103: return LHorn;    // KeyCode.G
                case 108: return LLights;  // KeyCode.L
                case 120: return LLights;  // KeyCode.X
                case 113: return LMelee;   // KeyCode.Q
                default: return -1;
                }
            }

            bool Typing()
            {
                const auto& st = State();
                return st.kbCreated && st.kbActive && st.kbStatus == 0;
            }

            bool EvalKeyCode(int kc, int mode)
            {
                TraceOnce("keycode", std::to_string(kc));
                // The interaction menu (PlayerKillFeed.Update) listens for
                // KeyCode.I on its desktop branch; answer it with the physical
                // Z key there, as the nativeInput path does (I does nothing).
                if (kc == 105 && InKillFeedUpdate())
                    kc = 122;
                const int vk = VkFromKeyCode(kc);
                // T9: the desktop branch of HelicopterControl::Controls
                // (used while the weapon wheel flips isMobilePlatform) reads
                // LeftShift = climb and LeftCtrl = descend. Make Space (and
                // RightShift) climb too, and RightCtrl descend.
                if (!Typing() && HelicopterActive())
                {
                    if (kc == 304 || kc == 303)
                        return HeliAscendState(mode);
                    if (kc == 306 || kc == 305)
                        return HeliDescendState(mode);
                }
                if (!Typing())
                {
                    int action = AliasActionForKeyCode(kc);
                    if (action < 0 && vk)
                        action = ActionForVk(vk);
                    if (action >= 0)
                    {
                        if (PlayerWeaponInputInert() &&
                            (action == LFire || action == LAim || action == LMelee))
                            return false;
                        return ActionState(action, mode);
                    }
                }
                if (!vk)
                    return false;
                const auto& st = State();
                return mode == 0 ? st.keyHeld[vk] : mode == 1 ? st.keyDown[vk] : st.keyUp[vk];
            }

            int KeyCodeFromName(const std::string& low)
            {
                if (low.size() == 1 && ((low[0] >= 'a' && low[0] <= 'z') || (low[0] >= '0' && low[0] <= '9')))
                    return int(static_cast<unsigned char>(low[0]));
                static const std::pair<const char*, int> names[] = {
                    {"space", 32}, {"tab", 9}, {"return", 13}, {"enter", 13}, {"escape", 27}, {"esc", 27},
                    {"backspace", 8}, {"delete", 127}, {"up", 273}, {"uparrow", 273}, {"down", 274},
                    {"downarrow", 274}, {"left", 276}, {"leftarrow", 276}, {"right", 275}, {"rightarrow", 275},
                    {"insert", 277}, {"home", 278}, {"end", 279}, {"pageup", 280}, {"pagedown", 281},
                    {"leftshift", 304}, {"rightshift", 303}, {"leftcontrol", 306}, {"leftctrl", 306},
                    {"rightcontrol", 305}, {"rightctrl", 305}, {"leftalt", 308}, {"rightalt", 307},
                    {"mouse0", 323}, {"mouse1", 324}, {"mouse2", 325}, {"mouse3", 326}, {"mouse4", 327},
                };
                for (const auto& pair : names)
                    if (low == pair.first)
                        return pair.second;
                if (low.size() >= 2 && low.size() <= 3 && low[0] == 'f')
                {
                    bool digits = true;
                    for (size_t i = 1; i < low.size(); ++i)
                        digits = digits && low[i] >= '0' && low[i] <= '9';
                    if (digits)
                    {
                        const int n = std::stoi(low.substr(1));
                        if (n >= 1 && n <= 15)
                            return 282 + n - 1;
                    }
                }
                return 0;
            }

            bool EvalAxisName(const std::string& low, float& result)
            {
                const auto& st = State();
                const auto& cfg = Config();
                if (Typing())
                {
                    result = 0.0f;
                    return true;
                }
                if (low == "mouse scrollwheel")
                {
                    result = 0.0f;
                    return true;
                }
                if (low == "horizontal")
                {
                    result = float(st.actionHeld[LMoveRight]) - float(st.actionHeld[LMoveLeft]);
                    return true;
                }
                if (low == "vertical")
                {
                    result = float(st.actionHeld[LMoveForward]) - float(st.actionHeld[LMoveBack]);
                    return true;
                }
                if (low == "mouse x" || low == "ps4_rh")
                {
                    result = (PhoneOpen() || StockCursorFree()) ? 0.0f
                        : st.mouseDX * 0.1f * cfg.mouseSensitivity;
                    return true;
                }
                if (low == "mouse y" || low == "ps4_rv" || low == "ps4_rs")
                {
                    result = (PhoneOpen() || StockCursorFree()) ? 0.0f
                        : st.mouseDY * 0.1f * cfg.mouseSensitivity * (cfg.invertY ? -1.0f : 1.0f);
                    return true;
                }
                if (low == "d-padhorizontal")
                {
                    result = st.actionHeld[LLights] ? 1.0f : 0.0f;
                    return true;
                }
                if (low == "d-padvertical")
                {
                    // CellPhoneUI reads D-PadVertical < 0 to open/close the
                    // phone (the game's gamepad D-pad up). Feed it from the
                    // physical UpArrow while playing; menus/editor keep 0.
                    result = (InGameplay() && !InEditor() && st.keyHeld[VK_UP]) ? -1.0f : 0.0f;
                    return true;
                }
                if (low == "ps4_r2" || low == "fire1" || low == "vehicleweapon")
                {
                    // CarControl/MotorcycleControl/HelicopterControl read
                    // PS4_R2 for throttle and PS4_L2 for brake/reverse, while
                    // on foot PlayerWeapon/PlayerMelee use them for fire/aim.
                    // Clicks must not drive the vehicle: while driving keep the
                    // gamepad trigger axes silent so W/S (which those same
                    // controls also read) drive the vehicle. With the phone
                    // open the mouse clicks belong to the phone UI, not to
                    // firing/punching.
                    if ((DrivingActive() && !InPlayerWeaponUpdate()) || PlayerWeaponInputInert())
                        result = 0.0f;
                    else
                        result = st.actionHeld[LFire] ? 1.0f : 0.0f;
                    return true;
                }
                if (low == "ps4_l2" || low == "fire2")
                {
                    if ((DrivingActive() && !InPlayerWeaponUpdate()) || PlayerWeaponInputInert())
                        result = 0.0f;
                    else
                    {
                        bool aim = st.actionHeld[LAim];
                        // T29: firing without aiming also aims instantly.
                        if (!aim && FireAimAssist())
                            aim = st.actionHeld[LFire];
                        result = aim ? 1.0f : 0.0f;
                    }
                    return true;
                }
                if (low == "ps4_r1")
                {
                    result = st.actionHeld[LHandbrake] ? 1.0f : 0.0f;
                    return true;
                }
                return false;
            }

            bool EvalButtonName(const std::string& low, int mode, bool& handled)
            {
                const int action = ActionForName(low);
                if (action < 0)
                {
                    handled = false;
                    return false;
                }
                handled = true;
                if (Typing())
                    return false;
                // T9: HelicopterControl::Controls on the Android branch reads
                // GetButton("W")/GetButton("S") for the collective and
                // GetAxis(Horizontal/Vertical) for cyclic movement. While in
                // the local helicopter W/S buttons mean Space/Shift = up and
                // Ctrl = down; the WASD axes stay untouched (no helicopter
                // remap, so cars/motorcycles and infantry keep W/S).
                if (HelicopterActive())
                {
                    if (low == "w")
                        return HeliAscendState(mode);
                    if (low == "s")
                        return HeliDescendState(mode);
                }
                if (PlayerWeaponInputInert() &&
                    (action == LFire || action == LAim || action == LMelee))
                    return false;
                if (DrivingActive() && !InPlayerWeaponUpdate() &&
                    (low == "ps4_r2" || low == "ps4_l2"))
                    return false;
                // The Android branch fires the passenger seat gun with
                // GetButton("Q") inside PlayerWeapon::Update (the touch HUD
                // button). Only in a vehicle seat let the fire click (and
                // physical Q/melee) answer it. On foot Q keeps its normal
                // melee/reload behaviour: mapping the left click to Q there
                // made PlayerWeapon::ReloadIt run when not aiming (T29).
                if (InPlayerWeaponUpdate() && low == "q" && DrivingActive())
                    return ActionState(LFire, mode) || ActionState(LMelee, mode);
                // The Android build opens the weapon wheel with a toggle driven
                // by GetButtonDown("Tab"). Feed it the release edge as a second
                // "down" so holding Tab keeps it open and releasing closes it
                // (and equips the highlighted weapon).
                if (action == LWeaponWheel && mode == 1)
                    return State().actionDown[action] || State().actionUp[action];
                return ActionState(action, mode);
            }

            // --- utils ---
            bool IsReadable(const void* ptr, size_t bytes)
            {
                if (!ptr || bytes == 0)
                    return false;
                uintptr_t cur = reinterpret_cast<uintptr_t>(ptr);
                const uintptr_t end = cur + bytes;
                if (end < cur)
                    return false;
                while (cur < end)
                {
                    MEMORY_BASIC_INFORMATION mbi{};
                    if (!VirtualQuery(reinterpret_cast<const void*>(cur), &mbi, sizeof(mbi)))
                        return false;
                    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
                        return false;
                    const uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
                    if (next <= cur)
                        return false;
                    cur = next;
                }
                return true;
            }

            using FreeFn = void (*)(void*);
            FreeFn NativeFree()
            {
                static FreeFn fn = Resolve<FreeFn>("UnityEngine.Bindings.BindingsAllocator::Free(System.Void*)");
                return fn;
            }

            // Object::GetName_Injected: Unity 6 Android metadata can return a
            // bogus span length; left unchecked it makes String::Ctor copy
            // gigabytes and hangs the player. The span is copied to our pool
            // and replaced by an empty valid span when it cannot be trusted.
            void GetNameImpl(uint64_t object, void* outSpan)
            {
                if (!outSpan)
                    return;
                struct RawSpan { void* ptr; uint64_t len; };
                RawSpan tmp{nullptr, 0};
                using GetNameFn = void (*)(void*, void*);
                static GetNameFn fn = Resolve<GetNameFn>(
                    "UnityEngine.Object::GetName_Injected(System.IntPtr,UnityEngine.Bindings.ManagedSpanWrapper&)");
                if (object && fn)
                    fn(reinterpret_cast<void*>(object), &tmp);
                uint64_t len = tmp.len;
                if (len > 4096)
                {
                    const uint32_t low = uint32_t(tmp.len);
                    if (low > 0 && low <= 4096 && IsReadable(tmp.ptr, size_t(low) * 2))
                        len = low;
                }
                const bool ok = tmp.ptr && len > 0 && len <= kSpanCap - 1 && IsReadable(tmp.ptr, size_t(len) * 2);
                if (ok)
                {
                    wchar_t* dst = AllocPool(size_t(len));
                    std::memcpy(dst, tmp.ptr, size_t(len) * 2);
                    dst[len] = 0;
                    WriteSpan(outSpan, dst, len);
                    if (FreeFn freeFn = NativeFree())
                        freeFn(tmp.ptr);
                }
                else
                {
                    static int invalidLogged = 0;
                    if ((TraceInput() || invalidLogged < 5) && (tmp.ptr || tmp.len))
                    {
                        ++invalidLogged;
                        Log("PC input LAC: GetName span sanated (ptr=%p len=%llu)",
                            tmp.ptr, static_cast<unsigned long long>(tmp.len));
                    }
                    WriteSpan(outSpan, g_emptyWide, 0);
                }
            }

            void FreeVoid(uint64_t ptr)
            {
                if (ptr && IsPoolPtr(reinterpret_cast<void*>(ptr)))
                    return;
                using FreeFn2 = void (*)(void*);
                static FreeFn2 fn = Resolve<FreeFn2>("UnityEngine.Bindings.BindingsAllocator::Free(System.Void*)");
                if (fn)
                    fn(reinterpret_cast<void*>(ptr));
                else if (ptr)
                {
                    // No native resolver available; leave unknown pointers alone.
                }
            }

            void FreeNativeOwnedVoid(uint64_t ptr)
            {
                if (ptr && IsPoolPtr(reinterpret_cast<void*>(ptr)))
                    return;
                using FreeFn2 = void (*)(void*);
                static FreeFn2 fn = Resolve<FreeFn2>(
                    "UnityEngine.Bindings.BindingsAllocator::FreeNativeOwnedMemory(System.Void*)");
                if (fn)
                    fn(reinterpret_cast<void*>(ptr));
            }

            // --- TouchScreenKeyboard virtual ---
            uint64_t KbCtor(uint64_t, uint64_t textSpan, uint64_t)
            {
                auto& st = State();
                st.kbCreated = true;
                st.kbActive = true;
                st.kbStatus = 0;
                st.kbLimit = 0;
                st.kbSelStart = 0;
                st.kbSelLen = 0;
                st.kbText = ReadSpanText(reinterpret_cast<void*>(textSpan));
                if (st.kbText.size() > kSpanCap - 2)
                    st.kbText.resize(kSpanCap - 2);
                static bool logged = false;
                if (!logged)
                {
                    logged = true;
                    Log("PC input LAC: virtual TouchScreenKeyboard opened (hardware keyboard feed)");
                }
                return kKbDummyHandle;
            }

            void KbDestroy(uint64_t)
            {
                auto& st = State();
                st.kbActive = false;
                st.kbStatus = 1;
                st.kbCreated = false;
            }

            void KbGetText(uint64_t, void* span)
            {
                const auto& st = State();
                const size_t n = std::min<size_t>(st.kbText.size(), kSpanCap - 1);
                wchar_t* dst = AllocPool(n);
                if (n)
                    std::memcpy(dst, st.kbText.data(), n * 2);
                dst[n] = 0;
                WriteSpan(span, dst, n);
            }

            void KbSetText(uint64_t, void* span)
            {
                auto& st = State();
                st.kbText = ReadSpanText(span);
                if (st.kbText.size() > kSpanCap - 2)
                    st.kbText.resize(kSpanCap - 2);
                if (st.kbLimit > 0 && int(st.kbText.size()) > st.kbLimit)
                    st.kbText.resize(size_t(st.kbLimit));
            }

            void KbSetHideInput(uint64_t) {}

            uint64_t KbAppearance()
            {
                return 0;
            }

            uint64_t KbGetActive(uint64_t)
            {
                return State().kbActive ? 1 : 0;
            }

            void KbSetActive(uint64_t, uint64_t value)
            {
                auto& st = State();
                const bool active = (value & 1) != 0;
                st.kbActive = active;
                if (!active)
                    st.kbStatus = 1;
                else if (st.kbStatus != 0)
                    st.kbStatus = 0;
            }

            uint64_t KbGetStatus(uint64_t)
            {
                return uint64_t(State().kbStatus);
            }

            void KbSetCharacterLimit(uint64_t, uint64_t limit)
            {
                auto& st = State();
                st.kbLimit = int32_t(limit);
                if (st.kbLimit > 0 && int(st.kbText.size()) > st.kbLimit)
                    st.kbText.resize(size_t(st.kbLimit));
            }

            uint64_t KbCanGetSelection(uint64_t) { return 1; }
            uint64_t KbCanSetSelection(uint64_t) { return 1; }

            void KbGetSelection(uint64_t startPtr, uint64_t lenPtr)
            {
                const auto& st = State();
                if (startPtr)
                    *reinterpret_cast<int32_t*>(startPtr) = st.kbSelStart;
                if (lenPtr)
                    *reinterpret_cast<int32_t*>(lenPtr) = st.kbSelLen;
            }

            void KbSetSelection(uint64_t start, uint64_t len)
            {
                auto& st = State();
                st.kbSelStart = int32_t(start);
                st.kbSelLen = int32_t(len);
            }

            // --- Input/InputUnsafeUtility adapters ---
            float GetAxisInjectedImpl(void* span)
            {
                const std::string name = NarrowAscii(ReadSpanText(span));
                const std::string low = Lower(name);
                TraceOnce("axis", low);
                float value = 0;
                if (EvalAxisName(low, value))
                    return value;
                using Fn = float (*)(void*);
                static Fn fn = Resolve<Fn>("UnityEngine.Internal.InputUnsafeUtility::GetAxis_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)");
                return fn ? fn(span) : 0.0f;
            }

            float GetAxisRawInjectedImpl(void* span)
            {
                const std::string name = NarrowAscii(ReadSpanText(span));
                const std::string low = Lower(name);
                TraceOnce("axis", low);
                float value = 0;
                if (EvalAxisName(low, value))
                    return value;
                using Fn = float (*)(void*);
                static Fn fn = Resolve<Fn>("UnityEngine.Internal.InputUnsafeUtility::GetAxisRaw_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)");
                return fn ? fn(span) : 0.0f;
            }

            float GetAxisUnmanaged(void* data, int32_t len)
            {
                const std::string name = NarrowAscii(DecodeWide(data, len > 0 ? uint64_t(len) : 0, false));
                const std::string low = Lower(name);
                TraceOnce("axis", low);
                float value = 0;
                if (EvalAxisName(low, value))
                    return value;
                using Fn = float (*)(void*, int32_t);
                static Fn fn = Resolve<Fn>("UnityEngine.Internal.InputUnsafeUtility::GetAxis__Unmanaged(System.Byte*,System.Int32)");
                return fn ? fn(data, len) : 0.0f;
            }

            float GetAxisRawUnmanaged(void* data, int32_t len)
            {
                const std::string name = NarrowAscii(DecodeWide(data, len > 0 ? uint64_t(len) : 0, false));
                const std::string low = Lower(name);
                TraceOnce("axis", low);
                float value = 0;
                if (EvalAxisName(low, value))
                    return value;
                using Fn = float (*)(void*, int32_t);
                static Fn fn = Resolve<Fn>("UnityEngine.Internal.InputUnsafeUtility::GetAxisRaw__Unmanaged(System.Byte*,System.Int32)");
                return fn ? fn(data, len) : 0.0f;
            }

            uint64_t ButtonInjectedImpl(void* span, int mode, const char* nativeName)
            {
                const std::string name = NarrowAscii(ReadSpanText(span));
                const std::string low = Lower(name);
                TraceOnce(mode == 0 ? "button" : mode == 1 ? "buttonDown" : "buttonUp", low);
                bool handled = false;
                const bool result = EvalButtonName(low, mode, handled);
                if (handled)
                    return result ? 1 : 0;
                using Fn = uint64_t (*)(void*);
                Fn fnAxis = Resolve<Fn>(nativeName);
                return fnAxis ? fnAxis(span) : 0;
            }

            template<int Mode>
            uint64_t ButtonInjected(void* span);
            template<> uint64_t ButtonInjected<0>(void* span)
            {
                return ButtonInjectedImpl(span, 0, "UnityEngine.Internal.InputUnsafeUtility::GetButton_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)");
            }
            template<> uint64_t ButtonInjected<1>(void* span)
            {
                return ButtonInjectedImpl(span, 1, "UnityEngine.Internal.InputUnsafeUtility::GetButtonDown_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)");
            }
            template<> uint64_t ButtonInjected<2>(void* span)
            {
                return ButtonInjectedImpl(span, 2, "UnityEngine.Internal.InputUnsafeUtility::GetButtonUp_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)");
            }

            const char* const kButtonNativeNames[3] = {
                "UnityEngine.Internal.InputUnsafeUtility::GetButton__Unmanaged(System.Byte*,System.Int32)",
                "UnityEngine.Internal.InputUnsafeUtility::GetButtonDown__Unmanaged(System.Byte*,System.Int32)",
                "UnityEngine.Internal.InputUnsafeUtility::GetButtonUp__Unmanaged(System.Byte*,System.Int32)",
            };

            template<int Mode>
            uint64_t ButtonUnmanaged(void* data, int32_t len)
            {
                const uint64_t rawLen = len > 0 ? uint64_t(len) : 0;
                const std::string name = NarrowAscii(DecodeWide(data, rawLen, false));
                const std::string low = Lower(name);
                TraceOnce(Mode == 0 ? "button" : Mode == 1 ? "buttonDown" : "buttonUp", low);
                bool handled = false;
                const bool result = EvalButtonName(low, Mode, handled);
                if (handled)
                    return result ? 1 : 0;
                using Fn = uint64_t (*)(void*, int32_t);
                static Fn fn = Resolve<Fn>(kButtonNativeNames[Mode]);
                return fn ? fn(data, len) : 0;
            }

            uint64_t KeyStringImpl(const void* data, uint64_t len, bool isSpan, int mode)
            {
                const std::wstring wide = isSpan ? ReadSpanText(data) : DecodeWide(data, len, false);
                const std::string name = NarrowAscii(wide);
                const std::string low = Lower(name);
                TraceOnce("keyString", low);
                const int kc = KeyCodeFromName(low);
                if (kc)
                    return EvalKeyCode(kc, mode) ? 1 : 0;
                return 0;
            }

            uint64_t KeyDownStringInjected(void* span)
            {
                return KeyStringImpl(span, 0, true, 1);
            }

            uint64_t KeyDownStringUnmanaged(void* data, int32_t len)
            {
                return KeyStringImpl(data, len > 0 ? uint64_t(len) : 0, false, 1);
            }

            uint64_t KeyStringUnmanaged(void* data, int32_t len)
            {
                return KeyStringImpl(data, len > 0 ? uint64_t(len) : 0, false, 0);
            }

            uint64_t KeyUpStringUnmanaged(void* data, int32_t len)
            {
                return KeyStringImpl(data, len > 0 ? uint64_t(len) : 0, false, 2);
            }

            uint64_t KeyIntImpl(uint64_t kc, int mode)
            {
                return EvalKeyCode(int32_t(kc), mode) ? 1 : 0;
            }

            uint64_t KeyInt(uint64_t kc) { return KeyIntImpl(kc, 0); }
            uint64_t KeyDownInt(uint64_t kc) { return KeyIntImpl(kc, 1); }
            uint64_t KeyUpInt(uint64_t kc) { return KeyIntImpl(kc, 2); }

            uint64_t MouseButtonState(uint64_t index, int mode)
            {
                int vk = 0;
                switch (uint32_t(index))
                {
                case 0: vk = VK_LBUTTON; break;
                case 1: vk = VK_RBUTTON; break;
                case 2: vk = VK_MBUTTON; break;
                case 3: vk = VK_XBUTTON1; break;
                case 4: vk = VK_XBUTTON2; break;
                default: return 0;
                }
                const auto& st = State();
                return (mode == 0 ? st.keyHeld[vk] : mode == 1 ? st.keyDown[vk] : st.keyUp[vk]) ? 1 : 0;
            }

            uint64_t MouseButton(uint64_t index) { return MouseButtonState(index, 0); }
            uint64_t MouseButtonDown(uint64_t index) { return MouseButtonState(index, 1); }
            uint64_t MouseButtonUp(uint64_t index) { return MouseButtonState(index, 2); }

            uint64_t AnyKey()
            {
                const auto& st = State();
                for (int v = 1; v < 255; ++v)
                    if (st.keyHeld[v])
                        return 1;
                return 0;
            }

            uint64_t Zero() { return 0; }
            uint64_t One() { return 1; }

            // --- nativeInput cursor handling ---
            // In nativeInput mode every UnityEngine.Input mouse/keyboard icall
            // is the stock Windows player one (custom_imports skips the
            // Android cursor shim in this mode). The game itself locks and
            // hides the cursor during gameplay (ServerGameManager::Update sets
            // Cursor.lockState=Locked, Cursor.visible=false when the HUD is
            // active and releases it in menus/pause), so the stock Windows
            // Cursor icalls capture the mouse and still deliver native mouse
            // look/fire. These wrappers keep the game's logical Cursor state
            // and add the F3 override (and Tab's weapon wheel): while
            // overridden the physical cursor is shown/unlocked and
            // Input mouse axes/buttons are neutralized, then the game's own
            // Cursor state is re-applied.
            using CursorSetLockFn = void (*)(int32_t);
            using CursorSetVisibleFn = void (*)(bool);
            using CursorGetLockFn = int32_t (*)();
            using CursorGetVisibleFn = bool (*)();

            CursorSetLockFn g_cursorSetLock;
            CursorSetVisibleFn g_cursorSetVisible;
            CursorGetLockFn g_cursorGetLock;
            CursorGetVisibleFn g_cursorGetVisible;
            int32_t g_gameCursorLock = 0;
            bool g_gameCursorVisible = true;
            bool g_cursorOverride = false;
            using NativePlatformFn = int32_t (*)();
            NativePlatformFn g_nativePlatform;
            int32_t g_platformValue = -1;
            int32_t g_platformLogged = -1;
            uint64_t g_platformCalls = 0;
            uint64_t g_cvGetCalls, g_cvSetCalls, g_clGetCalls, g_clSetCalls;

            int32_t NativePlatform()
            {
                ++g_platformCalls;
                // The Android layer answers RuntimePlatform.Android (11), which
                // makes Application.isMobilePlatform true and makes the game skip
                // its desktop branches: ServerGameManager.Update never locks/hides
                // the Cursor, PlayerOrbitCamera ignores mouse look, PlayerWeapon
                // uses its touch/axis branch, etc. nativeInput wants the game's own
                // desktop input path, so answer WindowsPlayer (2) here.
                const int32_t original = g_nativePlatform ? g_nativePlatform() : -1;
                g_platformValue = 2;
                if (TraceInput() && original != 2 && g_platformLogged != original)
                {
                    g_platformLogged = original;
                    Log("PC input LAC native: platform override %d -> 2 (WindowsPlayer; desktop branches)", original);
                }
                return g_platformValue;
            }

            void NativeSetCursorLock(int32_t mode)
            {
                ++g_clSetCalls;
                const int32_t previous = g_gameCursorLock;
                g_gameCursorLock = mode;
                if (TraceInput() && previous != mode)
                    Log("PC input LAC native: game Cursor.lockState %d -> %d (visible=%d override=%d)",
                        previous, mode, g_gameCursorVisible ? 1 : 0, g_cursorOverride ? 1 : 0);
                if (!g_cursorOverride && g_cursorSetLock)
                    g_cursorSetLock(mode);
            }
            int32_t NativeGetCursorLock()
            {
                ++g_clGetCalls;
                return g_gameCursorLock;
            }
            void NativeSetCursorVisible(bool visible)
            {
                ++g_cvSetCalls;
                const bool previous = g_gameCursorVisible;
                g_gameCursorVisible = visible;
                if (TraceInput() && previous != visible)
                    Log("PC input LAC native: game Cursor.visible %d -> %d (override=%d)",
                        previous ? 1 : 0, visible ? 1 : 0, g_cursorOverride ? 1 : 0);
                if (!g_cursorOverride && g_cursorSetVisible)
                    g_cursorSetVisible(visible);
            }
            bool NativeGetCursorVisible()
            {
                ++g_cvGetCalls;
                return g_gameCursorVisible;
            }

            // --- nativeInput mouse gating ---
            // Only while the cursor override is active (F3 free cursor or Tab
            // weapon wheel): stop camera look and firing from the freed mouse
            // while letting mousePosition (used by SelectWeaponWheel) through.
            // Normal gameplay delegates every query to the stock player.
            using NativeAxisFn = float (*)(void*);
            using NativeAxisUnmanagedFn = float (*)(void*, int32_t);
            using NativeButtonFn = uint64_t (*)(void*);
            using NativeButtonUnmanagedFn = uint64_t (*)(void*, int32_t);
            using NativeMouseButtonFn = bool (*)(int32_t);

            NativeAxisFn g_nativeAxisInjected;
            NativeAxisFn g_nativeAxisRawInjected;
            NativeAxisUnmanagedFn g_nativeAxisUnmanaged;
            NativeAxisUnmanagedFn g_nativeAxisRawUnmanaged;
            NativeButtonFn g_nativeButtonInjected[3];
            NativeButtonUnmanagedFn g_nativeButtonUnmanaged[3];
            NativeMouseButtonFn g_nativeMouseButton[3];

            bool InEditor();
            void HideMobileUi();
            void HideEditorOverlays(bool logHidden);
            bool NativeInputOverrideActive()
            {
                // In the map editor the cursor override keeps the pointer free
                // for the editor UI, but mouse axes/buttons must stay live
                // (camera look and mouse-as-touch clicks), so do not gate them.
                const auto& st = State();
                return st.nativeOverrideActive && !InEditor();
            }
            bool IsMouseAxisName(const std::string& low)
            {
                return low.rfind("mouse", 0) == 0 ||
                    low == "fire1" || low == "fire2" || low == "fire3";
            }
            bool IsMouseButtonName(const std::string& low)
            {
                return low == "fire1" || low == "fire2" || low == "fire3" ||
                    low.rfind("mouse", 0) == 0;
            }
            // Gamepad aliases the game reads on its Android input path:
            // PlayerMelee/PlayerWeapon use GetAxis("PS4_R2") for fire/melee
            // and GetAxis("PS4_L2") for aim. The stock Windows InputManager
            // binds PS4_R2/L2 to joystick axes 7/6, so without this mapping a
            // left click does not punch while unarmed (nor fire a weapon).
            bool NativeMouseAlias(const std::string& low, int& mouseIndex)
            {
                if (low == "ps4_r2" || low == "vehicleweapon")
                {
                    mouseIndex = 0;
                    return true;
                }
                if (low == "ps4_l2")
                {
                    mouseIndex = 1;
                    return true;
                }
                return false;
            }
            bool NativeAliasMouseButton(int mode, int mouseIndex)
            {
                if (NativeInputOverrideActive())
                    return false;
                NativeMouseButtonFn fn = (mode >= 0 && mode <= 2) ? g_nativeMouseButton[mode] : nullptr;
                if (fn)
                    return fn(mouseIndex);
                if (mouseIndex != 0 && mouseIndex != 1)
                    return false;
                auto& st = State();
                if (mode == 1)
                    return st.nativeAliasMouseDown[mouseIndex];
                if (mode == 2)
                    return st.nativeAliasMouseUp[mouseIndex];
                return st.nativeAliasMouseHeld[mouseIndex];
            }

            // Physical keyboard state through the stock Windows player icalls
            // (same Unity KeyCode/focus semantics as UnityEngine.Input).
            using NativeKeyFn = bool (*)(int32_t);
            NativeKeyFn g_nativeKey[3];
            NativeKeyFn EnsureNativeKeyFn(int mode)
            {
                if (mode < 0 || mode > 2)
                    return nullptr;
                if (NativeKeyFn fn = g_nativeKey[mode])
                    return fn;
                static const char* const names[3] = {
                    "UnityEngine.Input::GetKeyInt(UnityEngine.KeyCode)",
                    "UnityEngine.Input::GetKeyDownInt(UnityEngine.KeyCode)",
                    "UnityEngine.Input::GetKeyUpInt(UnityEngine.KeyCode)",
                };
                NativeKeyFn fn = reinterpret_cast<NativeKeyFn>(
                    il2cpp::vm::InternalCalls::Resolve(names[mode]));
                if (fn)
                    g_nativeKey[mode] = fn;
                return fn;
            }
            bool PhysicalKey(int mode, int keyCode)
            {
                if (NativeKeyFn fn = EnsureNativeKeyFn(mode))
                    return fn(keyCode);
                if (mode == 0)
                {
                    const int vk = VkFromKeyCode(keyCode);
                    return vk && (GetAsyncKeyState(vk) & 0x8000) != 0;
                }
                return false;
            }

            // Controls assigned by game function, not by the Android
            // InputManager bindings: each name the game's own scripts read is
            // answered from the physical keyboard/mouse here.
            bool NativeMappedAxis(const std::string& low, float& result)
            {
                if (low == "d-padvertical")
                {
                    // CellPhoneUI reads D-PadVertical < 0 to open/close the
                    // phone. Map the physical UpArrow to it while playing
                    // (the map editor/its FlyCamera and menus keep 0).
                    result = (!Typing() && InGameplay() && !InEditor() && PhysicalKey(0, 273))
                        ? -1.0f : 0.0f;
                    return true;
                }
                if (low == "horizontal")
                {
                    const bool pos = PhysicalKey(0, 275) || PhysicalKey(0, 100); // RightArrow / D
                    const bool neg = PhysicalKey(0, 276) || PhysicalKey(0, 97);  // LeftArrow / A
                    result = float(int(pos) - int(neg));
                    return true;
                }
                if (low == "vertical")
                {
                    const bool pos = PhysicalKey(0, 273) || PhysicalKey(0, 119); // UpArrow / W
                    const bool neg = PhysicalKey(0, 274) || PhysicalKey(0, 115); // DownArrow / S
                    result = float(int(pos) - int(neg));
                    return true;
                }
                if (low == "fire1" || low == "fire2" || low == "fire3")
                {
                    const int index = low == "fire1" ? 0 : (low == "fire2" ? 1 : 2);
                    result = NativeAliasMouseButton(0, index) ? 1.0f : 0.0f;
                    return true;
                }
                return false;
            }

            bool NativeMappedButton(const std::string& low, int mode, bool& result)
            {
                result = false;
                if (low == "jump")
                {
                    result = PhysicalKey(mode, 32); // Space
                    return true;
                }
                if (low == "leftshift")
                {
                    // Held drives sprint. The down/up edges only feed the
                    // game's double-tap-to-jump counter in
                    // PlayerControl::Movement, so they stay silent: Shift
                    // never jumps.
                    if (mode == 0)
                        result = PhysicalKey(0, 304) || PhysicalKey(0, 303); // Left/Right Shift
                    return true;
                }
                if (low == "leftctrl")
                {
                    result = PhysicalKey(mode, 306);
                    return true;
                }
                if (low == "ps4_r2" || low == "vehicleweapon")
                {
                    if (DrivingActive() && !InPlayerWeaponUpdate())
                        return false; // keep the game's own vehicle-trigger path
                    if (PlayerWeaponInputInert())
                    {
                        result = false;
                        return true;
                    }
                    result = NativeAliasMouseButton(mode, 0); // left click: fire/melee
                    return true;
                }
                if (low == "ps4_l2")
                {
                    if (DrivingActive() && !InPlayerWeaponUpdate())
                        return false;
                    if (PlayerWeaponInputInert())
                    {
                        result = false;
                        return true;
                    }
                    result = NativeAliasMouseButton(mode, 1); // right click: aim
                    return true;
                }
                if (low == "ps4_r1")
                {
                    result = PhysicalKey(mode, 32); // handbrake -> Space
                    return true;
                }
                if (low == "fire1")
                {
                    result = NativeAliasMouseButton(mode, 0);
                    return true;
                }
                if (low == "fire2")
                {
                    result = NativeAliasMouseButton(mode, 1);
                    return true;
                }
                if (low == "fire3")
                {
                    result = NativeAliasMouseButton(mode, 2);
                    return true;
                }
                if (low == "tab")
                {
                    result = PhysicalKey(mode, 9);
                    return true;
                }
                if (low == "cancel")
                {
                    result = PhysicalKey(mode, 27); // Escape
                    return true;
                }
                if (low == "backspace")
                {
                    result = PhysicalKey(mode, 8);
                    return true;
                }
                // FlyCamera (map editor) reads buttons that do not exist in
                // the InputManager; give them physical keys.
                if (low == "up")
                {
                    result = PhysicalKey(mode, 32); // Space
                    return true;
                }
                if (low == "down")
                {
                    result = PhysicalKey(mode, 306); // LeftCtrl
                    return true;
                }
                // Passenger seat gun: PlayerWeapon::Update queries "Q" (the
                // Android touch fire button). Inside that method, while in a
                // vehicle seat, let the left click drive the real fire logic.
                // On foot the click must stay fire-only (T29).
                if (InPlayerWeaponUpdate() && low == "q" && DrivingActive())
                {
                    result = NativeAliasMouseButton(mode, 0) || PhysicalKey(mode, 'q');
                    return true;
                }
                if (low.size() == 1)
                {
                    const char ch = low[0];
                    if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'))
                    {
                        result = PhysicalKey(mode, int(static_cast<unsigned char>(ch)));
                        return true;
                    }
                }
                return false;
            }

            float NativeAxisInjectedImpl(void* span, bool raw)
            {
                const std::string low = Lower(NarrowAscii(ReadSpanText(span)));
                TraceOnce(raw ? "axisRaw" : "axis", low);
                int mouseIndex = -1;
                const bool alias = NativeMouseAlias(low, mouseIndex);
                if (NativeInputOverrideActive() && (IsMouseAxisName(low) || alias))
                    return 0.0f;
                if (alias && !PlayerWeaponInputInert() && (!DrivingActive() || InPlayerWeaponUpdate()))
                {
                    bool pressed = NativeAliasMouseButton(0, mouseIndex);
                    // T29: on foot, the fire click also provides aim for that
                    // PlayerWeapon.Update (aim + shoot in the same frame).
                    if (!pressed && mouseIndex == 1 && FireAimAssist())
                        pressed = NativeAliasMouseButton(0, 0);
                    return pressed ? 1.0f : 0.0f;
                }
                float mapped = 0.0f;
                if (NativeMappedAxis(low, mapped))
                    return mapped;
                NativeAxisFn fn = raw ? g_nativeAxisRawInjected : g_nativeAxisInjected;
                return fn ? fn(span) : 0.0f;
            }
            float NativeAxisInjected(void* span) { return NativeAxisInjectedImpl(span, false); }
            float NativeAxisRawInjected(void* span) { return NativeAxisInjectedImpl(span, true); }

            float NativeAxisUnmanagedImpl(void* data, int32_t len, bool raw)
            {
                const int32_t rawLen = len > 0 ? len : 0;
                const std::string low = Lower(NarrowAscii(DecodeWide(data, uint64_t(rawLen), false)));
                TraceOnce(raw ? "axisRaw" : "axis", low);
                int mouseIndex = -1;
                const bool alias = NativeMouseAlias(low, mouseIndex);
                if (NativeInputOverrideActive() && (IsMouseAxisName(low) || alias))
                    return 0.0f;
                if (alias && !PlayerWeaponInputInert() && (!DrivingActive() || InPlayerWeaponUpdate()))
                {
                    bool pressed = NativeAliasMouseButton(0, mouseIndex);
                    // T29: on foot, the fire click also provides aim for that
                    // PlayerWeapon.Update (aim + shoot in the same frame).
                    if (!pressed && mouseIndex == 1 && FireAimAssist())
                        pressed = NativeAliasMouseButton(0, 0);
                    return pressed ? 1.0f : 0.0f;
                }
                float mapped = 0.0f;
                if (NativeMappedAxis(low, mapped))
                    return mapped;
                NativeAxisUnmanagedFn fn = raw ? g_nativeAxisRawUnmanaged : g_nativeAxisUnmanaged;
                return fn ? fn(data, len) : 0.0f;
            }
            float NativeAxisUnmanaged(void* data, int32_t len) { return NativeAxisUnmanagedImpl(data, len, false); }
            float NativeAxisRawUnmanaged(void* data, int32_t len) { return NativeAxisUnmanagedImpl(data, len, true); }

            template<int Mode>
            uint64_t NativeButtonInjected(void* span)
            {
                const std::string low = Lower(NarrowAscii(ReadSpanText(span)));
                TraceOnce(Mode == 0 ? "button" : Mode == 1 ? "buttonDown" : "buttonUp", low);
                int mouseIndex = -1;
                const bool alias = NativeMouseAlias(low, mouseIndex);
                if (NativeInputOverrideActive() && (IsMouseButtonName(low) || alias))
                    return 0;
                bool mapped = false;
                if (NativeMappedButton(low, Mode, mapped))
                    return mapped ? 1 : 0;
                if (alias && !PlayerWeaponInputInert() && (!DrivingActive() || InPlayerWeaponUpdate()))
                    return NativeAliasMouseButton(Mode, mouseIndex) ? 1 : 0;
                NativeButtonFn fn = g_nativeButtonInjected[Mode];
                return fn ? fn(span) : 0;
            }

            template<int Mode>
            uint64_t NativeButtonUnmanaged(void* data, int32_t len)
            {
                const std::string low =
                    Lower(NarrowAscii(DecodeWide(data, len > 0 ? uint64_t(len) : 0, false)));
                TraceOnce(Mode == 0 ? "button" : Mode == 1 ? "buttonDown" : "buttonUp", low);
                int mouseIndex = -1;
                const bool alias = NativeMouseAlias(low, mouseIndex);
                if (NativeInputOverrideActive() && (IsMouseButtonName(low) || alias))
                    return 0;
                bool mapped = false;
                if (NativeMappedButton(low, Mode, mapped))
                    return mapped ? 1 : 0;
                if (alias && !PlayerWeaponInputInert() && (!DrivingActive() || InPlayerWeaponUpdate()))
                    return NativeAliasMouseButton(Mode, mouseIndex) ? 1 : 0;
                NativeButtonUnmanagedFn fn = g_nativeButtonUnmanaged[Mode];
                return fn ? fn(data, len) : 0;
            }

            template<int Mode>
            uint64_t NativeMouseButton(uint64_t index)
            {
                // While the phone is open its UI buttons are clicked with the
                // free mouse: let mouse buttons reach uGUI/EventSystem. Game
                // actions stay neutralized through the axis/button wrappers
                // (NativeInputOverrideActive still gates those).
                if (NativeInputOverrideActive() && !PhoneOpen())
                    return 0;
                // Double-clicking the left button in gameplay makes the Android
                // build's PlayerOrbitCamera.LateUpdate run its tap handler.
                // Suppress only that read so left click is fire/melee only.
                if (Mode == 1 && index == 0 && InMethod("PlayerOrbitCamera", "LateUpdate"))
                    return 0;
                NativeMouseButtonFn fn = g_nativeMouseButton[Mode];
                return (fn && fn(int32_t(index))) ? 1 : 0;
            }
            uint64_t NativeMouseButton0(uint64_t index) { return NativeMouseButton<0>(index); }
            uint64_t NativeMouseButton1(uint64_t index) { return NativeMouseButton<1>(index); }
            uint64_t NativeMouseButton2(uint64_t index) { return NativeMouseButton<2>(index); }

            // Input.GetKey/GetKeyDown/GetKeyUp(KeyCode): block Mouse0..Mouse6
            // while the F3/Tab override is active (KeyCode.Mouse0 = 323).
            // The interaction menu (PlayerKillFeed.Update) listens for
            // KeyCode.I; answer it with the physical Z key there.
            template<int Mode>
            uint64_t NativeKey(uint64_t key)
            {
                int32_t code = int32_t(key);
                if (code == 105 && InMethod("PlayerKillFeed", "Update"))
                    code = 122;
                if (NativeInputOverrideActive() && code >= 323 && code <= 329)
                    return 0;
                NativeKeyFn fn = EnsureNativeKeyFn(Mode);
                uint64_t result = (fn && fn(code)) ? 1 : 0;
                if (HelicopterActive())
                {
                    // T9: the game's desktop branch reads
                    // Input.GetKey(LeftShift) to climb and LeftCtrl to
                    // descend. Also accept Space/RightShift to climb and
                    // RightCtrl to descend while flying the local helicopter.
                    if (code == 304 && !result)
                        result = (PhysicalKey(Mode, 303) || PhysicalKey(Mode, 32)) ? 1 : 0;
                    else if (code == 306 && !result)
                        result = PhysicalKey(Mode, 305) ? 1 : 0;
                }
                return result;
            }
            uint64_t NativeKey0(uint64_t key) { return NativeKey<0>(key); }
            uint64_t NativeKey1(uint64_t key) { return NativeKey<1>(key); }
            uint64_t NativeKey2(uint64_t key) { return NativeKey<2>(key); }

            // Touch adapter suppression: during active gameplay (and the
            // weapon wheel even if it pauses time) the mouse is the native
            // mouse (look/buttons) and must not also synthesize touches
            // (ghost clicks / double camera rotation). Menus, pause, map
            // screen keep the mouse-as-touch adapter.
            bool NativeTouchSuppressed();

            // --- Cursor (custom profile) ---
            uint64_t CursorGetVisible() { return State().cursorVisible ? 1 : 0; }
            void CursorSetVisible(uint64_t value)
            {
                auto& st = State();
                st.cursorVisible = (value & 1) != 0;
            }
            uint64_t CursorGetLock() { return uint64_t(State().cursorLock); }
            void CursorSetLock(uint64_t mode)
            {
                auto& st = State();
                const int32_t next = int32_t(mode);
                if (next != st.cursorLock)
                {
                    if (TraceInput())
                        Log("PC input LAC: Cursor.lockState %d -> %d (visible=%d)",
                            st.cursorLock, next, st.cursorVisible ? 1 : 0);
                    st.cursorLock = next;
                }
            }

            bool PauseOpenRecent()
            {
                auto& st = State();
                return st.pauseOpen && st.frame - st.lastPauseUpdateFrame <= 30;
            }

            // The HUD (CustomiseHUDMenu) also exists on the pre-spawn map screen,
            // where the mouse must stay free to click the spawn options. Only
            // count gameplay once the local player is actually being updated
            // by the engine.
            bool GameplayContext()
            {
                auto& st = State();
                if (!st.gameplaySeen || st.lastPlayerUpdateFrame < 0)
                    return false;
                return st.frame >= 0 && st.frame - st.lastPlayerUpdateFrame <= 180;
            }

            // ... and the game is not paused (timeScale == 0 frees the mouse
            // for the pause menu). In multiplayer PauseMenu::ToggleMenu leaves
            // timeScale at 1 (it only pauses when numPlayers == 1), so the
            // pause menu's own open flag frees the cursor even with timeScale == 1.
            bool InGameplay()
            {
                if (!GameplayContext() || PauseOpenRecent())
                    return false;
                static auto getTimeScale = Resolve<float (*)()>("UnityEngine.Time::get_timeScale()");
                const float timeScale = getTimeScale ? getTimeScale() : 1.0f;
                return timeScale > 0.01f;
            }

            // The desktop weapon wheel (Tab) reads Input.mousePosition and
            // pauses time in some paths, so keep the cursor free for it while
            // the local player is spawned even if timeScale is 0.
            bool NativeWheelOverride()
            {
                auto& st = State();
                return Config().nativeInput && st.nativeWheelHeld &&
                    GameplayContext() && !PauseOpenRecent();
            }

            // True while a LACEditor script is running in the current scene
            // (editor-mode maps: the editor object exists and updates for
            // every player, host or not).
            bool InEditorScene()
            {
                auto& st = State();
                return st.frame >= 0 && st.frame - st.editorUpdateFrame <= 60;
            }

            // True only while the editor's real editing flag (+0x68) is set.
            // LACEditor::Update runs for all players in editor-mode maps, so
            // "script present" must not hide the HUD or free the cursor.
            bool InEditor()
            {
                auto& st = State();
                return st.frame >= 0 && st.editorEditing && st.frame - st.editorEditingFrame <= 60;
            }

            // True while CellPhoneUI (the game's phone overlay) has its show
            // flag (+0x20) set. NoteGameplayUpdate refreshes it from the
            // script's own Update; require a recent sample so a scene change
            // cannot leave it latched open.
            bool PhoneOpen()
            {
                auto& st = State();
                return st.phoneShown && st.frame >= 0 &&
                    st.frame - st.lastPhoneUpdateFrame <= 10 && !InEditor();
            }

            bool StockCursorFree()
            {
                return State().stockCursorFree && !InEditor();
            }

            bool NativeTouchSuppressed()
            {
                return (InGameplay() || NativeWheelOverride()) && !InEditor();
            }

            // Custom profile only (nativeInput=false): the mouse-as-touch
            // adapter is suppressed while Tab holds the weapon wheel so the
            // custom cursor logic can free the pointer for the wheel.
            bool GameplayActive()
            {
                auto& st = State();
                // The map editor scene also runs the player scripts (the avatar
                // respawns), but it is a UI editor: keep the OS cursor free and
                // do not treat it as gameplay (otherwise the cursor gets locked
                // and the editor UI cannot be clicked).
                if (InEditor())
                    return false;
                // With the phone open the pointer is needed for its touch UI.
                if (PhoneOpen())
                    return false;
                // F3 released the cursor during gameplay.
                if (StockCursorFree())
                    return false;
                if (!InGameplay())
                    return false;
                if (st.nativeWheelHeld)
                    return false;
                return true;
            }

            // T29: the left/right mouse buttons drive PlayerWeapon's fire/aim
            // only while the game has the pointer captured in gameplay. With
            // the cursor unlocked (F3, phone, weapon wheel, map editor, menus
            // or before spawning) those clicks must stay inert.
            bool PlayerWeaponInputInert()
            {
                const auto& st = State();
                if (InEditor() || PhoneOpen() || StockCursorFree())
                    return true;
                if (st.actionHeld[LWeaponWheel] || st.nativeWheelHeld)
                    return true;
                if (Config().nativeInput)
                    return st.nativeOverrideActive || st.nativeCursorFree || !InGameplay();
                return !GameplayActive();
            }

            // Lightweight once-per-frame hook for nativeInput mode: keeps the
            // crash fixes and the stock Windows player UnityEngine.Input,
            // including its native Cursor.lockState=Locked handling. The only
            // override is F3 during gameplay (and Tab for the desktop weapon
            // wheel), which forces the native cursor visible/unlocked and
            // remembers the state the game asked for so it can be restored.
            void TickNativeInput()
            {
                const auto& cfg = Config();
                auto& st = State();
                static auto frameCount = Resolve<int (*)()>("UnityEngine.Time::get_frameCount()");
                if (!frameCount)
                    return;
                const int frame = frameCount();
                if (frame == st.frame)
                    return;
                st.frame = frame;
                if (!window || !IsWindow(window))
                    window = UnityWindow();
                ApplySettings(cfg);
                LacWindowTick();
                if (!st.nativeModeLogged)
                {
                    st.nativeModeLogged = true;
                    Log("PC input LAC native: stock mouse/keys; the game's Cursor lock captures the mouse in gameplay; F3 releases it");
                }
                const bool focus = window && IsWindow(window) && GetForegroundWindow() == window;
                // Track the physical key even while unfocused: if the window
                // loses focus while F3 is held, regaining focus with the key
                // still down must not count as a new press (double toggle).
                const bool f3Raw = (GetAsyncKeyState(VK_F3) & 0x8000) != 0;
                const bool f3Edge = focus && f3Raw && !st.nativeF3Prev;
                st.nativeF3Prev = f3Raw;
                bool fullscreenRaw = false;
                for (int key : cfg.actions[LFullscreen])
                    if (key > 0 && key < 256 && (GetAsyncKeyState(key) & 0x8000) != 0)
                    {
                        fullscreenRaw = true;
                        break;
                    }
                const bool fullscreenEdge = focus && fullscreenRaw && !st.nativeFullscreenPrev;
                st.nativeFullscreenPrev = fullscreenRaw;
                if (fullscreenEdge)
                    ToggleFullscreenLac();
                for (int i = 0; i < 2; ++i)
                {
                    const int vk = i == 0 ? VK_LBUTTON : VK_RBUTTON;
                    const bool raw = focus && (GetAsyncKeyState(vk) & 0x8000) != 0;
                    st.nativeAliasMouseDown[i] = raw && !st.nativeAliasMouseRaw[i];
                    st.nativeAliasMouseUp[i] = !raw && st.nativeAliasMouseRaw[i];
                    st.nativeAliasMouseRaw[i] = raw;
                    st.nativeAliasMouseHeld[i] = raw;
                }
                st.nativeWheelHeld = focus && (GetAsyncKeyState(VK_TAB) & 0x8000) != 0 &&
                    GameplayContext() && !PauseOpenRecent();
                const bool gameplay = InGameplay();
                const bool editor = InEditor();
                if (!gameplay)
                {
                    // Menus, pause and pre-spawn screens: the game itself shows
                    // the cursor; leaving gameplay recaptures by default.
                    if (st.nativeCursorFree && TraceInput())
                        Log("PC input LAC native: left gameplay; F3 release cleared (frame=%d)", frame);
                    st.nativeCursorFree = false;
                    if (f3Edge && TraceInput())
                        Log("PC input LAC native: F3 pressed outside gameplay (mouse already free)");
                }
                else if (f3Edge)
                {
                    st.nativeCursorFree = !st.nativeCursorFree;
                    Log("PC input LAC native: F3 -> mouse %s (frame=%d)",
                        st.nativeCursorFree ? "released" : "recaptured", frame);
                }
                const bool phone = PhoneOpen();
                const bool overrideActive =
                    (gameplay && (st.nativeCursorFree || phone)) || NativeWheelOverride() || editor;
                if (overrideActive != st.nativeOverrideActive)
                {
                    st.nativeOverrideActive = overrideActive;
                    if (overrideActive)
                    {
                        g_cursorOverride = true;
                        if (g_cursorSetLock)
                            g_cursorSetLock(0);
                        if (g_cursorSetVisible)
                            g_cursorSetVisible(true);
                        if (TraceInput())
                            Log("PC input LAC native: cursor override on (reason=%s frame=%d)",
                                (gameplay && st.nativeCursorFree) ? "F3"
                                    : (phone ? "phone" : (editor ? "editor" : "Tab wheel")),
                                frame);
                    }
                    else
                    {
                        g_cursorOverride = false;
                        if (g_cursorSetVisible)
                            g_cursorSetVisible(g_gameCursorVisible);
                        if (g_cursorSetLock)
                            g_cursorSetLock(g_gameCursorLock);
                        if (TraceInput())
                            Log("PC input LAC native: cursor override off (game visible=%d lock=%d frame=%d)",
                                g_gameCursorVisible ? 1 : 0, g_gameCursorLock, frame);
                    }
                }
                // Hide the mobile/touch HUD widgets during gameplay. In the map
                // editor hide only gameplay/mobile overlays and the phone
                // overlay; the editor's own controls (LACEditor etc.) stay.
                if (InEditor())
                {
                    if (!st.editorOverlaysHidden || frame - st.lastUiFrame >= 30)
                    {
                        const bool firstPass = !st.editorOverlaysHidden;
                        st.lastUiFrame = frame;
                        HideEditorOverlays(firstPass);
                        st.editorOverlaysHidden = true;
                    }
                }
                else
                {
                    st.editorOverlaysHidden = false;
                    if (GameplayContext() && frame - st.lastUiFrame >= 30)
                    {
                        st.lastUiFrame = frame;
                        HideMobileUi();
                    }
                }
                static int lastDiagFrame = -1000000;
                if (TraceInput() && frame - lastDiagFrame >= 300)
                {
                    lastDiagFrame = frame;
                    Log("PC input LAC native diag: platform=%d(calls=%llu) cursor get(lock=%llu vis=%llu) set(lock=%llu vis=%llu) state(lock=%d vis=%d) override=%d gameplay=%d focus=%d",
                        g_platformValue, static_cast<unsigned long long>(g_platformCalls),
                        static_cast<unsigned long long>(g_clGetCalls),
                        static_cast<unsigned long long>(g_cvGetCalls),
                        static_cast<unsigned long long>(g_clSetCalls),
                        static_cast<unsigned long long>(g_cvSetCalls),
                        g_gameCursorLock, g_gameCursorVisible ? 1 : 0, g_cursorOverride ? 1 : 0,
                        gameplay ? 1 : 0, focus ? 1 : 0);
                }
            }

            void UpdateCursorReal(HWND hw, bool focus)
            {
                auto& st = State();
                if (!focus || !hw)
                {
                    if (st.cursorClipped)
                    {
                        ClipCursor(nullptr);
                        st.cursorClipped = false;
                    }
                    if (st.cursorHiddenApplied)
                    {
                        for (int i = 0; i < 8; ++i)
                            if (ShowCursor(TRUE) >= 0)
                                break;
                        st.cursorHiddenApplied = false;
                    }
                    st.mouseDX = st.mouseDY = 0;
                    st.cursorWasLocked = false;
                    st.cursorFreeTrack = false;
                    return;
                }
                RECT rc{};
                if (!GetClientRect(hw, &rc))
                    return;
                POINT tl{rc.left, rc.top};
                POINT br{rc.right, rc.bottom};
                ClientToScreen(hw, &tl);
                ClientToScreen(hw, &br);
                RECT clip{tl.x, tl.y, br.x, br.y};
                // The weapon wheel does not pause the game (timeScale stays 1),
                // so keep the cursor free while Tab is held: the desktop branch
                // of PlayerWeapon.SelectWeaponWheel picks the segment from
                // Input.mousePosition relative to the screen centre, and the
                // user must be able to move the pointer to choose a weapon.
                const bool wheelFree = st.actionHeld[LWeaponWheel];
                const bool locked = GameplayActive() && !wheelFree;
                if (TraceInput() && locked != st.cursorLockedApplied)
                {
                    st.cursorLockedApplied = locked;
                    Log("PC input LAC: cursor lock=%d frame=%d", locked ? 1 : 0, st.frame);
                }
                if (locked)
                {
                    st.cursorFreeTrack = false;
                    if (!st.cursorClipped || std::memcmp(&clip, &st.cursorLastClip, sizeof(RECT)) != 0)
                    {
                        ClipCursor(&clip);
                        st.cursorClipped = true;
                        st.cursorLastClip = clip;
                    }
                }
                else if (st.cursorClipped)
                {
                    ClipCursor(nullptr);
                    st.cursorClipped = false;
                }
                // Keep the OS cursor visible whenever we are not in gameplay,
                // regardless of what the Android touch UI requested.
                const bool hide = locked;
                if (hide && !st.cursorHiddenApplied)
                {
                    for (int i = 0; i < 8; ++i)
                        if (ShowCursor(FALSE) < 0)
                            break;
                    st.cursorHiddenApplied = true;
                }
                else if (!hide && st.cursorHiddenApplied)
                {
                    for (int i = 0; i < 8; ++i)
                        if (ShowCursor(TRUE) >= 0)
                            break;
                    st.cursorHiddenApplied = false;
                }
                const POINT center{(tl.x + br.x) / 2, (tl.y + br.y) / 2};
                if (locked)
                {
                    if (!st.cursorWasLocked || st.cursorLastCenter.x != center.x || st.cursorLastCenter.y != center.y)
                    {
                        st.mouseDX = st.mouseDY = 0;
                    }
                    else
                    {
                        POINT pos{};
                        if (GetCursorPos(&pos))
                        {
                            float dx = float(pos.x - center.x);
                            float dy = float(pos.y - center.y);
                            st.mouseDX = std::clamp(dx, -4000.0f, 4000.0f);
                            st.mouseDY = std::clamp(dy, -4000.0f, 4000.0f);
                        }
                        else
                            st.mouseDX = st.mouseDY = 0;
                    }
                    SetCursorPos(center.x, center.y);
                    st.cursorWasLocked = true;
                    st.cursorLastCenter = center;
                }
                else
                {
                    st.cursorWasLocked = false;
                    // While the weapon wheel is open the game pauses
                    // (timeScale==0) and frees the cursor. Its mobile branch
                    // still reads PS4_RH/PS4_RV through Input.GetAxis, so feed
                    // those axes from the free cursor motion during the wheel.
                    if (st.actionHeld[LWeaponWheel])
                    {
                        POINT pos{};
                        if (GetCursorPos(&pos))
                        {
                            if (st.cursorFreeTrack)
                            {
                                st.mouseDX = std::clamp(float(pos.x - st.cursorFreeLast.x), -4000.0f, 4000.0f);
                                st.mouseDY = std::clamp(float(pos.y - st.cursorFreeLast.y), -4000.0f, 4000.0f);
                            }
                            else
                            {
                                st.mouseDX = st.mouseDY = 0;
                                st.cursorFreeTrack = true;
                            }
                            st.cursorFreeLast = pos;
                        }
                        else
                            st.mouseDX = st.mouseDY = 0;
                    }
                    else
                    {
                        st.mouseDX = st.mouseDY = 0;
                        st.cursorFreeTrack = false;
                    }
                }
            }

            // --- Chat: feed the virtual TouchScreenKeyboard from physical keys ---
            void FeedVirtualKeyboard()
            {
                auto& st = State();
                if (!st.kbCreated || !st.kbActive || st.kbStatus != 0)
                    return;
                if (st.keyDown[VK_BACK] && !st.kbText.empty())
                    st.kbText.pop_back();
                if (st.keyDown[VK_RETURN])
                {
                    if (TraceInput())
                        Log("PC input LAC: chat Enter text='%s'", NarrowAscii(st.kbText).c_str());
                    st.kbStatus = 1;  // Done
                    if (TraceInput())
                        Log("PC input LAC: chat Enter (virtual keyboard Done)");
                    return;
                }
                BYTE ks[256] = {};
                for (int v = 0; v < 256; ++v)
                    if (st.keyHeld[v])
                        ks[v] = 0x80;
                if (GetKeyState(VK_CAPITAL) & 1)
                    ks[VK_CAPITAL] = 0x01;
                HKL layout = GetKeyboardLayout(0);
                for (int v = 8; v < 255; ++v)
                {
                    if (!st.keyDown[v])
                        continue;
                    if (v == VK_BACK || v == VK_RETURN || v == VK_TAB || v == VK_ESCAPE || v == VK_CAPITAL)
                        continue;
                    if ((v >= VK_LBUTTON && v <= VK_XBUTTON2) || (v >= VK_SHIFT && v <= VK_MENU) ||
                        (v >= VK_LSHIFT && v <= VK_RMENU))
                        continue;
                    const UINT scan = MapVirtualKeyW(UINT(v), MAPVK_VK_TO_VSC);
                    wchar_t buf[8] = {};
                    const int n = ToUnicodeEx(UINT(v), scan, ks, buf, 8, 0, layout);
                    for (int i = 0; i < n; ++i)
                    {
                        const wchar_t ch = buf[i];
                        if (ch < 32 || ch == 127)
                            continue;
                        if (st.kbLimit > 0 && int(st.kbText.size()) >= st.kbLimit)
                            break;
                        if (st.kbText.size() < kSpanCap - 2)
                            st.kbText.push_back(ch);
                    }
                }
            }

            // --- hide mobile CnControls HUD using Unity native object pointers ---
            bool ReadNameSafe(uint64_t object, std::wstring& out)
            {
                if (!object)
                    return false;
                using GetNameFn = void (*)(void*, void*);
                static GetNameFn fn = Resolve<GetNameFn>(
                    "UnityEngine.Object::GetName_Injected(System.IntPtr,UnityEngine.Bindings.ManagedSpanWrapper&)");
                if (!fn)
                    return false;
                struct RawSpan { void* ptr; uint64_t len; };
                RawSpan tmp{nullptr, 0};
                fn(reinterpret_cast<void*>(object), &tmp);
                uint64_t len = tmp.len;
                if (len > 4096)
                {
                    const uint32_t low = uint32_t(tmp.len);
                    if (low > 0 && low <= 4096 && IsReadable(tmp.ptr, size_t(low) * 2))
                        len = low;
                }
                const bool ok = tmp.ptr && len > 0 && len <= kSpanCap - 1 && IsReadable(tmp.ptr, size_t(len) * 2);
                if (ok)
                {
                    out.assign(reinterpret_cast<const wchar_t*>(tmp.ptr), size_t(len));
                    if (FreeFn freeFn = NativeFree())
                        freeFn(tmp.ptr);
                }
                return ok;
            }

            // GameObject::Find_Injected returns the same IntPtr the managed
            // wrapper converts with il2cpp_codegen_unmarshal: odd values are
            // GCHandles, even values point to the managed reference slot.
            // UnityEngine.Object keeps the native pointer in m_CachedPtr (+0x10).
            void* UnmarshalObject(intptr_t raw)
            {
                if (!raw)
                    return nullptr;
                void* obj = nullptr;
                if (raw & 1)
                {
                    using GetTargetFn = void* (*)(intptr_t);
                    static GetTargetFn getTarget = Resolve<GetTargetFn>(
                        "System.Runtime.InteropServices.GCHandle::GetTarget(System.IntPtr)");
                    if (getTarget)
                        obj = getTarget(raw);
                }
                else
                {
                    void* slot = reinterpret_cast<void*>(raw);
                    if (IsReadable(slot, sizeof(void*)))
                        obj = *reinterpret_cast<void**>(slot);
                }
                if (!obj || !IsReadable(obj, 0x18))
                {
                    if (TraceInput())
                        Log("PC input LAC: unmarshal raw=%p -> obj=%p invalid",
                            reinterpret_cast<void*>(raw), obj);
                    return nullptr;
                }
                void* native = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(obj) + 0x10);
                if (!native || !IsReadable(native, 0x20))
                {
                    if (TraceInput())
                        Log("PC input LAC: unmarshal raw=%p -> obj=%p native=%p invalid native",
                            reinterpret_cast<void*>(raw), obj, native);
                    return nullptr;
                }
                return native;
            }

            void* FindNativeGo(const wchar_t* name)
            {
                using FindFn = void* (*)(void*);
                static FindFn findFn = Resolve<FindFn>(
                    "UnityEngine.GameObject::Find_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)");
                if (!findFn)
                    return nullptr;
                struct InputSpan { const wchar_t* ptr; uint64_t len; };
                InputSpan span{name, std::wcslen(name)};
                void* raw = findFn(&span);
                return UnmarshalObject(reinterpret_cast<intptr_t>(raw));
            }

            // The HUD root CustomiseHUDMenu is a child of the scene root
            // "Canvas" and may be inactive (GameObject.Find only sees active
            // objects), while its children keep activeSelf=true. Locate it
            // breadth-first through Canvas's Transform hierarchy with native
            // icalls (direct children of Canvas are checked first).
            bool FindHudChild(void* parentTf, void*& hudTf, int& visited)
            {
                using CountFn = int32_t (*)(void*);
                using ChildFn = void* (*)(void*, int32_t);
                using ObjFn = void* (*)(void*);
                static CountFn childCount = Resolve<CountFn>("UnityEngine.Transform::get_childCount_Injected(System.IntPtr)");
                static ChildFn getChild = Resolve<ChildFn>("UnityEngine.Transform::GetChild_Injected(System.IntPtr,System.Int32)");
                static ObjFn componentGo = Resolve<ObjFn>("UnityEngine.Component::get_gameObject_Injected(System.IntPtr)");
                visited = 0;
                if (!parentTf || !childCount || !getChild || !componentGo)
                    return false;
                struct Item { void* tf; int depth; };
                std::vector<Item> queue;
                queue.push_back({parentTf, 0});
                for (size_t head = 0; head < queue.size() && visited < 4000; ++head)
                {
                    const Item item = queue[head];
                    if (item.depth > 8)
                        continue;
                    const int32_t count = childCount(item.tf);
                    if (count <= 0 || count > 512)
                        continue;
                    for (int32_t i = 0; i < count && visited < 4000; ++i)
                    {
                        void* childTf = UnmarshalObject(reinterpret_cast<intptr_t>(getChild(item.tf, i)));
                        if (!childTf)
                            continue;
                        ++visited;
                        void* childGo = UnmarshalObject(reinterpret_cast<intptr_t>(componentGo(childTf)));
                        if (childGo)
                        {
                            std::wstring name;
                            if (ReadNameSafe(uint64_t(reinterpret_cast<uintptr_t>(childGo)), name) && name == L"CustomiseHUDMenu")
                            {
                                hudTf = childTf;
                                if (TraceInput())
                                    Log("PC input LAC: CustomiseHUDMenu found under Canvas ptr=%p", childGo);
                                return true;
                            }
                        }
                        queue.push_back({childTf, item.depth + 1});
                    }
                }
                return false;
            }

            void HideMobileChildren(void* rootTf)
            {
                using ObjFn = void* (*)(void*);
                using CountFn = int32_t (*)(void*);
                using ChildFn = void* (*)(void*, int32_t);
                using SetActiveFn = void (*)(void*, uint64_t);
                using ActiveFn = uint64_t (*)(void*);
                static CountFn childCount = Resolve<CountFn>("UnityEngine.Transform::get_childCount_Injected(System.IntPtr)");
                static ChildFn getChild = Resolve<ChildFn>("UnityEngine.Transform::GetChild_Injected(System.IntPtr,System.Int32)");
                static ObjFn componentGo = Resolve<ObjFn>("UnityEngine.Component::get_gameObject_Injected(System.IntPtr)");
                static SetActiveFn setActive = Resolve<SetActiveFn>("UnityEngine.GameObject::SetActive_Injected(System.IntPtr,System.Boolean)");
                static ActiveFn getActive = Resolve<ActiveFn>("UnityEngine.GameObject::get_activeSelf_Injected(System.IntPtr)");
                if (!rootTf || !childCount || !getChild || !componentGo || !setActive)
                    return;
                auto& st = State();
                static const wchar_t* const hideNames[] = {
                    L"VoiceChat", L"PauseTrigger", L"LACEditor", L"CustomizeSave", L"CustomizeReset",
                    L"CustomizeVehicle", L"Cam", L"CarEnter", L"CellPhone", L"EmotesTrigger",
                    L"JoystickCtrl", L"Run", L"Crouch", L"Aim", L"Shoot", L"Shootside", L"Punch",
                    L"PlayerCtrl", L"VehicleControl"};
                auto isHiddenName = [](const std::wstring& name) {
                    for (const wchar_t* candidate : hideNames)
                        if (name == candidate)
                            return true;
                    return false;
                };
                static std::unordered_set<std::string> loggedHidden;
                struct Node { void* tf; int depth; };
                std::vector<Node> stack;
                stack.push_back({rootTf, 0});
                int visited = 0;
                while (!stack.empty() && visited < 400)
                {
                    const Node node = stack.back();
                    stack.pop_back();
                    if (node.depth > 6)
                        continue;
                    const int32_t count = childCount(node.tf);
                    if (count <= 0 || count > 256)
                        continue;
                    for (int32_t i = 0; i < count && visited < 400; ++i)
                    {
                        void* childTf = UnmarshalObject(reinterpret_cast<intptr_t>(getChild(node.tf, i)));
                        if (!childTf)
                            continue;
                        void* childGo = UnmarshalObject(reinterpret_cast<intptr_t>(componentGo(childTf)));
                        if (!childGo)
                            continue;
                        ++visited;
                        std::wstring name;
                        if (!ReadNameSafe(uint64_t(reinterpret_cast<uintptr_t>(childGo)), name))
                            continue;
                        if (TraceInput() && !st.uiChildrenTraced && visited <= 320)
                            Log("PC input LAC: HUD child depth=%d name='%s'", node.depth, NarrowAscii(name).c_str());
                        if (isHiddenName(name))
                        {
                            const bool active = !getActive || getActive(childGo);
                            if (active)
                            {
                                setActive(childGo, 0);
                                const std::string key = NarrowAscii(name);
                                if (loggedHidden.insert(key).second)
                                    Log("PC input LAC: mobile HUD object hidden: %s", key.c_str());
                            }
                            continue;
                        }
                        stack.push_back({childTf, node.depth + 1});
                    }
                }
                if (TraceInput() && !st.uiChildrenTraced)
                {
                    st.uiChildrenTraced = true;
                    Log("PC input LAC: HUD trace done, visited=%d", visited);
                }
            }

            // After the Island scene reloads, GameObject.Find("CustomiseHUDMenu")
            // can return null and the "Canvas" found by name may belong to a
            // different canvas. Locate the HUD from active well-known children
            // (ChatInput, _Minimap_UI, ...) and walk up their parents.
            void* FindHudByAnchors(bool verbose)
            {
                using ObjFn = void* (*)(void*);
                using ParentFn = void* (*)(void*);
                static ObjFn goTransform = Resolve<ObjFn>("UnityEngine.GameObject::get_transform_Injected(System.IntPtr)");
                static ObjFn componentGo = Resolve<ObjFn>("UnityEngine.Component::get_gameObject_Injected(System.IntPtr)");
                static ParentFn getParent = Resolve<ParentFn>("UnityEngine.Transform::GetParent_Injected(System.IntPtr)");
                if (!goTransform || !componentGo)
                    return nullptr;
                static const wchar_t* const anchors[] = {
                    L"ChatInput", L"_Minimap_UI", L"HealthBar", L"PlayerControl",
                    L"Ammo", L"_Guns", L"VehicleControl", L"JoystickCtrl", L"PlayerInput"};
                for (const wchar_t* anchor : anchors)
                {
                    void* go = FindNativeGo(anchor);
                    if (!go)
                    {
                        if (verbose)
                            Log("PC input LAC: HUD anchor '%s' -> null", NarrowAscii(anchor).c_str());
                        continue;
                    }
                    void* cur = UnmarshalObject(reinterpret_cast<intptr_t>(goTransform(go)));
                    void* canvasTf = nullptr;
                    std::wstring chain;
                    for (int depth = 0; cur && depth < 12; ++depth)
                    {
                        void* curGo = UnmarshalObject(reinterpret_cast<intptr_t>(componentGo(cur)));
                        std::wstring name;
                        const bool named = curGo && ReadNameSafe(uint64_t(reinterpret_cast<uintptr_t>(curGo)), name);
                        if (!chain.empty())
                            chain += L" <- ";
                        chain += named ? name : L"<?>";
                        if (named && name.rfind(L"CustomiseHUDMenu", 0) == 0)
                        {
                            if (TraceInput())
                                Log("PC input LAC: HUD root found via anchor '%s' (name='%s' chain='%s')",
                                    NarrowAscii(anchor).c_str(), NarrowAscii(name).c_str(), NarrowAscii(chain).c_str());
                            return cur;
                        }
                        // After the respawn the HUD controls can live directly
                        // under the scene Canvas (no CustomiseHUDMenu node).
                        // Hiding the known mobile object names from the Canvas
                        // root works for both layouts.
                        if (named && name == L"Canvas")
                            canvasTf = cur;
                        if (!getParent)
                            break;
                        cur = UnmarshalObject(reinterpret_cast<intptr_t>(getParent(cur)));
                    }
                    if (canvasTf)
                    {
                        if (TraceInput())
                            Log("PC input LAC: HUD root fallback Canvas via anchor '%s' (chain='%s')",
                                NarrowAscii(anchor).c_str(), NarrowAscii(chain).c_str());
                        return canvasTf;
                    }
                    if (verbose)
                        Log("PC input LAC: HUD anchor '%s' chain='%s'", NarrowAscii(anchor).c_str(), NarrowAscii(chain).c_str());
                }
                return nullptr;
            }

            // Hide the mobile CnControls/phone/voice buttons directly with
            // GameObject.Find + SetActive. Walking the whole HUD hierarchy was
            // brittle: after respawn the controls live directly under Canvas
            // and the minimap subtree exhausted the traversal budget, leaving
            // the joystick/phone/shoot buttons on screen. PlayerCtrl is the
            // parent of JoystickCtrl/Run/Crouch/Aim/Shoot/Shootside/Punch, so
            // deactivating it removes all of those at once.
            // Collapse the mobile CnControls/phone/voice controls to scale 0
            // instead of deactivating them. SetActive is fought every frame by
            // the HUD script (which re-enables the mobile buttons on Android),
            // and toggling the objects off also disables CnControls buttons /
            // unregisters virtual axes that the game still queries. A zero
            // localScale survives SetActive(true), removes the visuals and
            // collapses the raycast area. PlayerCtrl is the parent of
            // JoystickCtrl/Run/Crouch/Aim/Shoot/Shootside/Punch, so scaling it
            // to zero removes all of those at once.
            void HideMobileUi()
            {
                using GoTfFn = void* (*)(void*);
                using SetScaleFn = void (*)(void*, void*);
                static GoTfFn goTransform = Resolve<GoTfFn>(
                    "UnityEngine.GameObject::get_transform_Injected(System.IntPtr)");
                static SetScaleFn setScale = Resolve<SetScaleFn>(
                    "UnityEngine.Transform::set_localScale_Injected(System.IntPtr,UnityEngine.Vector3&)");
                if (!setScale || !goTransform)
                    return;
                static const wchar_t* const hideNames[] = {
                    L"VoiceChat", L"PauseTrigger", L"LACEditor", L"CustomizeSave", L"CustomizeReset",
                    L"CustomizeVehicle", L"Cam", L"CarEnter", L"CellPhone", L"EmotesTrigger",
                    L"PlayerCtrl", L"VehicleControl", L"JoystickCtrl", L"Shootside"};
                static std::unordered_set<std::string> loggedHidden;
                auto& st = State();
                bool foundAny = false;
                struct Vec3 { float x, y, z; };
                Vec3 zero{0.0f, 0.0f, 0.0f};
                for (const wchar_t* name : hideNames)
                {
                    // In editor-mode maps keep the LACEditor cube on screen:
                    // players need it (with F3 to free the cursor) to enter the
                    // creator mode when editing=false.
                    if (std::wcscmp(name, L"LACEditor") == 0 && InEditorScene())
                        continue;
                    void* go = FindNativeGo(name);
                    if (!go)
                        continue;
                    foundAny = true;
                    void* tf = UnmarshalObject(reinterpret_cast<intptr_t>(goTransform(go)));
                    if (!tf)
                        continue;
                    setScale(tf, &zero);
                    const std::string key = NarrowAscii(name);
                    if (loggedHidden.insert(key).second)
                        Log("PC input LAC: mobile HUD object hidden (scale 0): %s", key.c_str());
                }
                if (foundAny || FindNativeGo(L"ChatInput") || FindNativeGo(L"_Minimap_UI"))
                    st.gameplaySeen = true;
            }

            // In the map editor scene the gameplay HUD, the mobile control
            // buttons and the phone overlay are active on top of the creator UI
            // (Canvas_Editor + LACEditor/save/loading + PauseMenu). Hide those
            // overlays by collapsing their transforms to scale 0, leaving the
            // creator UI untouched. HideMobileUi is not reused because it
            // includes LACEditor itself, which is the editor's own toggle.
            void HideEditorOverlays(bool logHidden)
            {
                using GoTfFn = void* (*)(void*);
                using ParentFn = void* (*)(void*);
                using ObjFn = void* (*)(void*);
                using CountFn = int32_t (*)(void*);
                using ChildFn = void* (*)(void*, int32_t);
                using SetScaleFn = void (*)(void*, void*);
                static GoTfFn goTransform = Resolve<GoTfFn>(
                    "UnityEngine.GameObject::get_transform_Injected(System.IntPtr)");
                static ParentFn getParent = Resolve<ParentFn>(
                    "UnityEngine.Transform::GetParent_Injected(System.IntPtr)");
                static ObjFn componentGo = Resolve<ObjFn>(
                    "UnityEngine.Component::get_gameObject_Injected(System.IntPtr)");
                static CountFn childCount = Resolve<CountFn>(
                    "UnityEngine.Transform::get_childCount_Injected(System.IntPtr)");
                static ChildFn getChild = Resolve<ChildFn>(
                    "UnityEngine.Transform::GetChild_Injected(System.IntPtr,System.Int32)");
                static SetScaleFn setScale = Resolve<SetScaleFn>(
                    "UnityEngine.Transform::set_localScale_Injected(System.IntPtr,UnityEngine.Vector3&)");
                if (!goTransform || !getParent || !componentGo || !childCount || !getChild || !setScale)
                    return;
                struct Vec3 { float x, y, z; };
                Vec3 zero{0.0f, 0.0f, 0.0f};
                auto hideGo = [&](void* go) -> bool {
                    if (!go)
                        return false;
                    void* tf = UnmarshalObject(reinterpret_cast<intptr_t>(goTransform(go)));
                    if (!tf)
                        return false;
                    setScale(tf, &zero);
                    return true;
                };

                // Phone overlay root (Canvas(Phone) -> CellPhoneUI/CellPhoneCamera).
                bool phoneHidden = hideGo(FindNativeGo(L"Canvas(Phone)"));
                if (!phoneHidden)
                    phoneHidden = hideGo(FindNativeGo(L"CellPhoneUI"));
                hideGo(FindNativeGo(L"CellPhoneCamera"));
                if (phoneHidden && logHidden)
                    Log("PC input LAC: editor overlay hidden (scale 0): Canvas(Phone)");

                // Gameplay/mobile HUD under the scene Canvas: keep only the
                // creator controls (LACEditor cube/toggle, save icon, loading
                // slider) and the PauseMenu; collapse every other direct child.
                static const wchar_t* const anchors[] = {
                    L"LACEditor", L"ChatInput", L"PlayerControl", L"_Minimap_UI", L"HealthBar"};
                void* hudCanvasTf = nullptr;
                for (const wchar_t* anchor : anchors)
                {
                    void* go = FindNativeGo(anchor);
                    if (!go)
                        continue;
                    void* cur = UnmarshalObject(reinterpret_cast<intptr_t>(goTransform(go)));
                    for (int depth = 0; cur && depth < 4; ++depth)
                    {
                        void* curGo = UnmarshalObject(reinterpret_cast<intptr_t>(componentGo(cur)));
                        std::wstring name;
                        if (curGo && ReadNameSafe(uint64_t(reinterpret_cast<uintptr_t>(curGo)), name) &&
                            name == L"Canvas" && childCount(cur) >= 8)
                        {
                            hudCanvasTf = cur;
                            break;
                        }
                        cur = UnmarshalObject(reinterpret_cast<intptr_t>(getParent(cur)));
                    }
                    if (hudCanvasTf)
                        break;
                }
                if (!hudCanvasTf)
                    return;
                auto isEditorUi = [](const std::wstring& name) {
                    return name == L"LACEditor" || name == L"LACEditorSaveICOn" ||
                        name == L"LACEditor_Loading_Slider" || name == L"PauseMenu";
                };
                const int32_t count = childCount(hudCanvasTf);
                if (count <= 0 || count > 128)
                    return;
                for (int32_t i = 0; i < count; ++i)
                {
                    void* childTf = UnmarshalObject(reinterpret_cast<intptr_t>(getChild(hudCanvasTf, i)));
                    if (!childTf)
                        continue;
                    void* childGo = UnmarshalObject(reinterpret_cast<intptr_t>(componentGo(childTf)));
                    if (!childGo)
                        continue;
                    std::wstring name;
                    if (!ReadNameSafe(uint64_t(reinterpret_cast<uintptr_t>(childGo)), name))
                        continue;
                    if (isEditorUi(name))
                        continue;
                    setScale(childTf, &zero);
                    if (logHidden)
                        Log("PC input LAC: editor overlay hidden (scale 0): %s",
                            NarrowAscii(name).c_str());
                }
            }

            // The mobile CHAT button is the ChatInput GameObject itself
            // (Image + InputField). Keep it active (the game needs it to open
            // the chat on T) but collapse its localScale while not typing so
            // the round touch button is not drawn. Scale is restored right
            // before PlayerKillFeed.Update processes the T key and kept while
            // the virtual TouchScreenKeyboard exists.
            void UpdateChatInput(int frame)
            {
                using GoTfFn = void* (*)(void*);
                using GetScaleFn = void (*)(void*, void*);
                using SetScaleFn = void (*)(void*, void*);
                using SetActiveFn = void (*)(void*, uint64_t);
                static GoTfFn goTransform = Resolve<GoTfFn>(
                    "UnityEngine.GameObject::get_transform_Injected(System.IntPtr)");
                static GetScaleFn getScale = Resolve<GetScaleFn>(
                    "UnityEngine.Transform::get_localScale_Injected(System.IntPtr,UnityEngine.Vector3&)");
                static SetScaleFn setScale = Resolve<SetScaleFn>(
                    "UnityEngine.Transform::set_localScale_Injected(System.IntPtr,UnityEngine.Vector3&)");
                if (!goTransform || !getScale || !setScale)
                    return;
                auto& st = State();
                const bool keyChat = st.actionHeld[LChat] || st.keyHeld[0xBF]; // T or '/'
                if (!st.gameplaySeen && !st.kbCreated && !keyChat)
                    return;
                if (st.kbCreated || (keyChat && GameplayActive()))
                    st.lastChatActiveFrame = frame;
                const bool show = frame - st.lastChatActiveFrame <= 10;
                const bool stateChanged = show == st.chatHiddenApplied;
                const bool enforce = !show && st.chatHiddenApplied && st.lastChatEnforceFrame + 30 <= frame;
                if (!stateChanged && !enforce)
                    return;
                if (enforce)
                    st.lastChatEnforceFrame = frame;
                void* go = FindNativeGo(L"ChatInput");
                if (!go)
                    return;
                void* tf = UnmarshalObject(reinterpret_cast<intptr_t>(goTransform(go)));
                if (!tf)
                    return;
                struct Vec3 { float x, y, z; };
                static Vec3 baseScale{1.0f, 1.0f, 1.0f};
                if (show)
                {
                    getScale(tf, &baseScale);
                    if (std::fabs(baseScale.x) < 1e-6f || std::fabs(baseScale.y) < 1e-6f)
                        baseScale = {1.0f, 1.0f, 1.0f};
                    setScale(tf, &baseScale);
                    if (TraceInput() && !st.chatVisibleLogged)
                    {
                        st.chatVisibleLogged = true;
                        Log("PC input LAC: chat input shown (scale %.2f %.2f %.2f)",
                            baseScale.x, baseScale.y, baseScale.z);
                    }
                }
                else
                {
                    Vec3 zero{0.0f, 0.0f, 0.0f};
                    setScale(tf, &zero);
                    if (TraceInput() && !st.chatHiddenLogged)
                    {
                        st.chatHiddenLogged = true;
                        Log("PC input LAC: chat input hidden (scale 0)");
                    }
                }
                st.chatHiddenApplied = !show;
            }

            void TickLac()
            {
                const auto& cfg = Config();
                auto& st = State();
                static auto frameCount = Resolve<int (*)()>("UnityEngine.Time::get_frameCount()");
                if (!frameCount)
                    return;
                const int frame = frameCount();
                if (frame == st.frame)
                    return;
                st.frame = frame;
                if (!window || !IsWindow(window))
                    window = UnityWindow();
                ApplySettings(cfg);
                LacWindowTick();
                const bool focus = window && IsWindow(window) && GetForegroundWindow() == window;
                if (!focus)
                {
                    std::memset(st.keyHeld, 0, sizeof st.keyHeld);
                    std::memset(st.keyPrev, 0, sizeof st.keyPrev);
                    std::memset(st.keyDown, 0, sizeof st.keyDown);
                    std::memset(st.keyUp, 0, sizeof st.keyUp);
                    std::memset(st.actionHeld, 0, sizeof st.actionHeld);
                    std::memset(st.actionPrev, 0, sizeof st.actionPrev);
                    std::memset(st.actionDown, 0, sizeof st.actionDown);
                    std::memset(st.actionUp, 0, sizeof st.actionUp);
                    st.mouseDX = st.mouseDY = 0;
                    st.hadFocus = false;
                    UpdateCursorReal(nullptr, false);
                    return;
                }
                const bool firstFrame = !st.hadFocus;
                for (int v = 1; v < 255; ++v)
                    st.keyHeld[v] = (GetAsyncKeyState(v) & 0x8000) != 0;
                for (int a = 0; a < LacActionCount; ++a)
                {
                    bool held = false;
                    for (int key : cfg.actions[a])
                        if (key > 0 && key < 256 && st.keyHeld[key])
                        {
                            held = true;
                            break;
                        }
                    st.actionHeld[a] = held;
                }
                if (firstFrame)
                {
                    std::memcpy(st.keyPrev, st.keyHeld, sizeof st.keyPrev);
                    std::memcpy(st.actionPrev, st.actionHeld, sizeof st.actionPrev);
                }
                for (int v = 0; v < 256; ++v)
                {
                    st.keyDown[v] = st.keyHeld[v] && !st.keyPrev[v];
                    st.keyUp[v] = !st.keyHeld[v] && st.keyPrev[v];
                }
                for (int a = 0; a < LacActionCount; ++a)
                {
                    st.actionDown[a] = st.actionHeld[a] && !st.actionPrev[a];
                    st.actionUp[a] = !st.actionHeld[a] && st.actionPrev[a];
                }
                std::memcpy(st.keyPrev, st.keyHeld, sizeof st.keyPrev);
                std::memcpy(st.actionPrev, st.actionHeld, sizeof st.actionPrev);
                st.hadFocus = true;
                if (!firstFrame && TraceInput())
                {
                    for (int a = 0; a < LacActionCount; ++a)
                        if (st.actionDown[a] || st.actionUp[a])
                            Log("PC input LAC: action %s %s", kActionNames[a], st.actionDown[a] ? "down" : "up");
                }
                if (st.actionDown[LFullscreen])
                    ToggleFullscreenLac();
                if (!InEditor() && (InGameplay() || InEditorScene()) && !PhoneOpen())
                {
                    if (st.keyDown[VK_F3])
                    {
                        st.stockCursorFree = !st.stockCursorFree;
                        Log("PC input LAC: F3 -> mouse %s (frame=%d)",
                            st.stockCursorFree ? "released" : "recaptured", frame);
                    }
                }
                else if (st.stockCursorFree)
                {
                    st.stockCursorFree = false;
                    if (TraceInput())
                        Log("PC input LAC: left gameplay; F3 release cleared (frame=%d)", frame);
                }
                UpdateCursorReal(window, true);
                FeedVirtualKeyboard();
                if (InEditor())
                {
                    if (!st.editorOverlaysHidden || frame - st.lastUiFrame >= 30)
                    {
                        const bool firstPass = !st.editorOverlaysHidden;
                        st.lastUiFrame = frame;
                        HideEditorOverlays(firstPass);
                        st.editorOverlaysHidden = true;
                    }
                }
                else
                {
                    st.editorOverlaysHidden = false;
                    if (frame - st.lastUiFrame >= 30)
                    {
                        st.lastUiFrame = frame;
                        HideMobileUi();
                    }
                }
                if (!InEditor())
                    UpdateChatInput(frame);
            }

            // PlayerKillFeed::Update only opens the chat with the T key on the
            // desktop branch; the Android branch relies on tapping the mobile
            // CHAT button. Pretend we are not on mobile *only* while that
            // method runs so T activates the InputField (the rest of the game
            // keeps isMobilePlatform=true).
            bool& KillFeedUpdateFlag()
            {
                static thread_local bool flag = false;
                return flag;
            }
            bool InKillFeedUpdate() { return KillFeedUpdateFlag(); }
            // Application.get_platform() is the icall behind
            // Application.isMobilePlatform (the managed method compares the
            // returned RuntimePlatform against the mobile values). Keep the
            // Android value (11) everywhere except inside PlayerKillFeed.Update
            // (so T opens the chat) and while the weapon wheel is held (so
            // PlayerWeapon.SelectWeaponWheel takes its desktop branch and
            // picks the segment from the real free cursor position instead of
            // the touch-derived PS4_RH/PS4_RV axes).
            uint64_t ApplicationPlatform()
            {
                return (InKillFeedUpdate() || State().actionHeld[LWeaponWheel]) ? 2 : 11;
            }

            // Called from OnUpdate for every engine-invoked managed Update.
            // The local player's scripts only run once the player has actually
            // spawned; use that as the "in gameplay" signal for locking the
            // mouse (the pre-spawn map screen needs a free cursor).
            void NoteGameplayUpdate(const MethodInfo* method, void* object)
            {
                if (!method || !method->klass || !method->klass->name || !method->name)
                    return;
                const char* klass = method->klass->name;
                auto& st = State();
                if (std::strcmp(klass, "LACEditor") == 0 &&
                    (std::strcmp(method->name, "Update") == 0 ||
                     std::strcmp(method->name, "SlowUpdate") == 0))
                {
                    st.editorUpdateFrame = st.frame;
                    if (object)
                    {
                        st.editorObject = object;
                        uint8_t* bytes = reinterpret_cast<uint8_t*>(object);
                        if (IsReadable(bytes + 0x68, 1))
                        {
                            const bool editing = bytes[0x68] != 0;
                            st.editorEditingFrame = st.frame;
                            if (editing != st.editorEditing)
                            {
                                st.editorEditing = editing;
                                Log("PC input LAC: editor editing=%d (frame=%d)", editing ? 1 : 0, st.frame);
                            }
                        }
                    }
                    if (TraceInput() && !st.editorLogged)
                    {
                        st.editorLogged = true;
                        Log("PC input LAC: editor-map scene detected (LACEditor active); editor mode only while editing=true");
                    }
                }
                if (std::strcmp(klass, "PlayerDriveVehicle") == 0 &&
                    (std::strcmp(method->name, "OnTriggerStay") == 0 ||
                     std::strcmp(method->name, "OnTriggerExit") == 0))
                {
                    const bool inside = std::strcmp(method->name, "OnTriggerStay") == 0;
                    if (inside != st.inVehicleTrigger)
                    {
                        st.inVehicleTrigger = inside;
                        if (TraceInput())
                            Log("PC input LAC: vehicle trigger=%d frame=%d", inside ? 1 : 0, st.frame);
                    }
                    return;
                }
                if (std::strcmp(method->name, "Update") == 0 && object)
                {
                    if (std::strcmp(klass, "HelicopterControl") == 0)
                    {
                        // +0x118 is the local-player flag set by SlowUpdate
                        // from the occupant ([+0x108] PlayerControl). Track
                        // only the locally controlled helicopter for T9.
                        uint8_t* bytes = reinterpret_cast<uint8_t*>(object);
                        const bool local = IsReadable(bytes + 0x118, 1) && bytes[0x118] != 0;
                        if (local)
                        {
                            st.heliObject = object;
                            st.lastHeliUpdateFrame = st.frame;
                        }
                        else if (st.heliObject == object)
                        {
                            st.heliObject = nullptr;
                        }
                        const bool tracked = st.heliObject != nullptr;
                        if (TraceInput() && tracked != st.heliLogged)
                        {
                            st.heliLogged = tracked;
                            Log("PC input LAC: local helicopter %s (frame=%d)",
                                tracked ? "detected" : "exited", st.frame);
                        }
                        return;
                    }
                    if (std::strcmp(klass, "CellPhoneUI") == 0)
                    {
                        // +0x20 is the phone's shown flag toggled when the
                        // phone is opened/closed (UpArrow / Backspace).
                        if (IsReadable(reinterpret_cast<uint8_t*>(object) + 0x20, 1))
                        {
                            const bool shown =
                                *reinterpret_cast<uint8_t*>(reinterpret_cast<uint8_t*>(object) + 0x20) != 0;
                            st.phoneShown = shown;
                            st.lastPhoneUpdateFrame = st.frame;
                            if (TraceInput() && shown != st.phoneLogged)
                            {
                                st.phoneLogged = shown;
                                Log("PC input LAC: cell phone %s (frame=%d)",
                                    shown ? "open" : "closed", st.frame);
                            }
                        }
                        return;
                    }
                    if (std::strcmp(klass, "PauseMenu") == 0)
                    {
                        if (IsReadable(reinterpret_cast<uint8_t*>(object) + 0x20, 1))
                        {
                            const bool open =
                                *reinterpret_cast<uint8_t*>(reinterpret_cast<uint8_t*>(object) + 0x20) != 0;
                            st.pauseOpen = open;
                            st.lastPauseUpdateFrame = st.frame;
                            if (TraceInput() && open != st.pauseLogged)
                            {
                                st.pauseLogged = open;
                                Log("PC input LAC: pause menu open=%d frame=%d", open ? 1 : 0, st.frame);
                            }
                        }
                        return;
                    }
                    if (std::strcmp(klass, "PlayerDriveVehicle") == 0)
                    {
                        if (IsReadable(object, 0x80))
                        {
                            uint8_t* bytes = reinterpret_cast<uint8_t*>(object);
                            void* identity = *reinterpret_cast<void**>(bytes + 0x40);
                            bool local = false;
                            if (identity && IsReadable(identity, 0x23))
                                local = *reinterpret_cast<uint8_t*>(reinterpret_cast<uint8_t*>(identity) + 0x22) != 0;
                            if (local)
                            {
                                // obj+0x68 is the PlayerControl; its byte +0x3b0 is
                                // the seated/in-vehicle flag set by ParentPlayer()
                                // from GetInVehicle/GetOutVehicle. obj+0x80 is only
                                // the nearby vehicle cached by OnTriggerStay, so it
                                // must not be used as the driving signal.
                                void* player = *reinterpret_cast<void**>(bytes + 0x68);
                                bool driving = false;
                                if (player && IsReadable(reinterpret_cast<uint8_t*>(player) + 0x3b0, 1))
                                    driving = *reinterpret_cast<uint8_t*>(reinterpret_cast<uint8_t*>(player) + 0x3b0) != 0;
                                if (TraceInput() && driving != st.drivingLogged)
                                {
                                    st.drivingLogged = driving;
                                    Log("PC input LAC: driving=%d frame=%d", driving ? 1 : 0, st.frame);
                                }
                                st.driving = driving;
                                st.lastDriveUpdateFrame = st.frame;
                            }
                        }
                        return;
                    }
                }
                if (std::strcmp(klass, "PlayerControl") != 0 &&
                    std::strcmp(klass, "PlayerWeapon") != 0 &&
                    std::strcmp(klass, "PlayerOrbitCamera") != 0)
                    return;
                st.lastPlayerUpdateFrame = st.frame;
                st.gameplaySeen = true;
                if (TraceInput() && !st.gameplayUpdateLogged)
                {
                    st.gameplayUpdateLogged = true;
                    Log("PC input LAC: gameplay update seen (%s::%s)", klass, method->name);
                }
            }
        }
    }

    bool Enabled() { return Config().enabled; }
    bool NativeInput()
    {
        const auto& cfg = Config();
        return cfg.enabled && cfg.lac && cfg.nativeInput;
    }
    bool NativeMouseBlocked()
    {
        return NativeInput() && lac::NativeTouchSuppressed();
    }
    // Whether the mouse-as-touch adapter may report touches at all.
    // nativeInput: always installed; gameplay is suppressed dynamically by
    // NativeMouseBlocked. Stock/custom: touches stay empty everywhere except
    // the map editor, whose scripts (EditorMultiSelect, LACEditor) poll
    // Input.touchCount/GetTouch on the mobile branch.
    bool TouchAllowed()
    {
        if (NativeInput())
            return true;
        return lac::InEditor();
    }
    // Game scripts call Screen.SetResolution(1280, 720, ...) whenever the
    // main menu scene starts (GtaMenuControl::CheckRes) and when the settings
    // apply resolution (SettingsControl::CheckRes). On the Android target the
    // window is always fullscreen so that only changes the render size. On
    // the Windows port letting it through reset the window to 1280x720 when
    // returning from a match (shrinking it, or leaving the swapchain at
    // 1280x720 while the window stayed maximized and drawing black bars).
    // Report the actual client size and fullscreen mode so the game's call
    // becomes a no-op that keeps the user's window.
    bool KeepGameResolution(int* width, int* height, int* mode)
    {
        if (!width || !height || !mode || !applied)
            return false;
        if (LacWindowClientSize(width, height, mode))
            return true;
        HWND hwnd = window;
        if (!hwnd || !IsWindow(hwnd))
            return false;
        RECT rc{};
        if (!GetClientRect(hwnd, &rc))
            return false;
        const LONG cw = rc.right - rc.left;
        const LONG ch = rc.bottom - rc.top;
        if (cw < 64 || ch < 64)
            return false;
        static auto getMode = Resolve<int (*)()>("UnityEngine.Screen::get_fullScreenMode()");
        if (!getMode)
            return false;
        *width = cw;
        *height = ch;
        *mode = getMode();
        return true;
    }

    namespace devlog
    {
        using SetUrlInjectedFn = int64_t (*)(void*, void*);
        using OpenUrlInjectedFn = void (*)(void*);
        SetUrlInjectedFn g_origSetUrl = nullptr;
        OpenUrlInjectedFn g_origOpenUrl = nullptr;

        bool DevConsoleEnabled()
        {
            static const bool enabled = []() -> bool {
                wchar_t buf[16]{};
                DWORD len = GetEnvironmentVariableW(L"LAC_DEV_CONSOLE", buf, DWORD(std::size(buf)));
                return len == 1 && buf[0] == L'1';
            }();
            return enabled;
        }

        std::string WideToUtf8(const wchar_t* data, int units)
        {
            if (!data || units <= 0)
                return {};
            int need = WideCharToMultiByte(CP_UTF8, 0, data, units, nullptr, 0, nullptr, nullptr);
            if (need <= 0)
                return {};
            std::string out(size_t(need), '\0');
            WideCharToMultiByte(CP_UTF8, 0, data, units, out.data(), need, nullptr, nullptr);
            return out;
        }

        std::string ReadIl2CppStringUtf8(uint64_t ptr)
        {
            if (!ptr || !lac::IsReadable(reinterpret_cast<const void*>(ptr), 0x18))
                return {};
            const int32_t len = *reinterpret_cast<const int32_t*>(ptr + 0x10);
            if (len <= 0)
                return {};
            const int32_t capped = len > 2048 ? 2048 : len;
            const auto* chars = reinterpret_cast<const wchar_t*>(ptr + 0x14);
            if (!lac::IsReadable(chars, size_t(capped) * sizeof(wchar_t)))
                return {};
            return WideToUtf8(chars, capped);
        }

        std::string ReadSpanUtf8Safe(const void* spanPtr)
        {
            if (!spanPtr || !lac::IsReadable(spanPtr, 16))
                return {};
            const void* data = *reinterpret_cast<const void* const*>(spanPtr);
            const uint32_t len = *reinterpret_cast<const uint32_t*>(
                reinterpret_cast<const uint8_t*>(spanPtr) + 8);
            if (!data || len == 0)
                return {};
            const uint32_t capped = len > 2048 ? 2048 : len;
            if (!lac::IsReadable(data, size_t(capped) * sizeof(wchar_t)))
                return {};
            return WideToUtf8(static_cast<const wchar_t*>(data), int(capped));
        }

        std::string CleanChatText(const std::string& raw)
        {
            std::string out;
            out.reserve(raw.size());
            for (size_t i = 0; i < raw.size();)
            {
                if (raw[i] == '<')
                {
                    const size_t close = raw.find('>', i + 1);
                    if (close != std::string::npos && close - i <= 40)
                    {
                        const std::string tag = raw.substr(i + 1, close - i - 1);
                        std::string low;
                        low.reserve(tag.size());
                        for (char ch : tag)
                            low.push_back(ch >= 'A' && ch <= 'Z' ? char(ch - 'A' + 'a') : ch);
                        auto matches = [&](const char* p) {
                            const size_t n = std::strlen(p);
                            return low.size() >= n && std::memcmp(low.c_str(), p, n) == 0;
                        };
                        const bool isRichTag =
                            !low.empty() &&
                            (low[0] == '/' ||
                             matches("color=") || matches("size=") || matches("material=") ||
                             matches("alpha=") || matches("mark=") || matches("align=") ||
                             matches("pos=") || matches("font=") || matches("sprite") ||
                             matches("cspace=") || matches("noparse") ||
                             low == "b" || low == "i" || low == "u" || low == "s");
                        if (isRichTag)
                        {
                            i = close + 1;
                            continue;
                        }
                    }
                }
                const char ch = raw[i++];
                if (ch == '\r' || ch == '\n')
                    out.push_back(' ');
                else
                    out.push_back(ch);
            }
            while (!out.empty() && out.front() == ' ')
                out.erase(out.begin());
            while (!out.empty() && out.back() == ' ')
                out.pop_back();
            return out;
        }

        bool IsResourceUrl(const std::string& url)
        {
            std::string low;
            low.reserve(url.size());
            for (char ch : url)
            {
                if (ch == '?' || ch == '#')
                    break;
                low.push_back(ch >= 'A' && ch <= 'Z' ? char(ch - 'A' + 'a') : ch);
            }
            static const char* const kExts[] = {
                ".png", ".jpg", ".jpeg", ".webp", ".gif", ".json", ".unity3d",
                ".assetbundle", ".bundle", ".txt", ".xml", ".ogg", ".mp3", ".wav",
                ".zip", ".bin", ".obj"
            };
            for (const char* ext : kExts)
            {
                const size_t elen = std::strlen(ext);
                if (low.size() >= elen && low.compare(low.size() - elen, elen, ext) == 0)
                    return true;
            }
            static const char* const kParts[] = {
                "/skins/", "/maps/", "/thumbs/", "/images/", "/assets/", "/news", "/characters/"
            };
            for (const char* part : kParts)
            {
                if (low.find(part) != std::string::npos)
                    return true;
            }
            return false;
        }

        void AppendChatHistory(const char* kind, const std::string& text)
        {
            const auto& root = Config().root;
            if (root.empty() || text.empty())
                return;
            static std::mutex chatMu;
            std::lock_guard<std::mutex> lock(chatMu);
            std::error_code ec;
            const auto dir = root / L"userdata";
            std::filesystem::create_directories(dir, ec);
            std::ofstream out(dir / L"chat_history.log", std::ios::app | std::ios::binary);
            if (!out)
                return;
            SYSTEMTIME st{};
            GetLocalTime(&st);
            char stamp[32];
            std::snprintf(stamp, sizeof(stamp), "[%04u-%02u-%02u %02u:%02u:%02u] ",
                          unsigned(st.wYear), unsigned(st.wMonth), unsigned(st.wDay),
                          unsigned(st.wHour), unsigned(st.wMinute), unsigned(st.wSecond));
            out << stamp << '[' << (kind ? kind : "MSG") << "] " << text << '\n';
            out.flush();
        }

        int64_t DevLogSetUrl(void* self, void* spanPtr)
        {
            if (DevConsoleEnabled())
            {
                const std::string url = ReadSpanUtf8Safe(spanPtr);
                if (!url.empty())
                {
                    if (IsResourceUrl(url))
                        Log("[recurso] %s", url.c_str());
                    else
                        Log("[net] HTTP -> %s", url.c_str());
                }
            }
            return g_origSetUrl ? g_origSetUrl(self, spanPtr) : 0;
        }

        void DevLogOpenUrl(void* spanPtr)
        {
            if (DevConsoleEnabled())
            {
                const std::string url = ReadSpanUtf8Safe(spanPtr);
                if (!url.empty())
                    Log("[net] OpenURL -> %s", url.c_str());
            }
            if (g_origOpenUrl)
                g_origOpenUrl(spanPtr);
        }
    }

    void* WrapNativeInputIcall(const char* name, void* original)
    {
        if (!name || !original)
            return original;
        // T33: telemetría de red/recursos en modo desarrollador (-console),
        // activa tanto en modo normal como en nativeInput.
        if (std::strcmp(name, "UnityEngine.Networking.UnityWebRequest::SetUrl_Injected(System.IntPtr,UnityEngine.Bindings.ManagedSpanWrapper&)") == 0)
        {
            devlog::g_origSetUrl = reinterpret_cast<devlog::SetUrlInjectedFn>(original);
            return reinterpret_cast<void*>(&devlog::DevLogSetUrl);
        }
        if (std::strcmp(name, "UnityEngine.Application::OpenURL_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)") == 0)
        {
            devlog::g_origOpenUrl = reinterpret_cast<devlog::OpenUrlInjectedFn>(original);
            return reinterpret_cast<void*>(&devlog::DevLogOpenUrl);
        }
        if (!NativeInput())
            return original;
        using namespace lac;
        if (std::strncmp(name, "UnityEngine.Cursor::", 20) == 0)
        {
            static bool cursorWrappedLogged = false;
            if (!cursorWrappedLogged)
            {
                cursorWrappedLogged = true;
                Log("PC input LAC native: wrapping stock Cursor icalls for F3/Tab override");
            }
        }
        if (std::strcmp(name, "UnityEngine.Application::get_platform()") == 0)
        {
            g_nativePlatform = reinterpret_cast<NativePlatformFn>(original);
            return reinterpret_cast<void*>(&NativePlatform);
        }
        // Stock Windows player Cursor icalls (cursor_android::Wrap is
        // bypassed in nativeInput mode): remember the game's logical state,
        // drive the real cursor through the engine unless the F3/Tab override
        // is active, and restore the game's state when it ends.
        if (std::strcmp(name, "UnityEngine.Cursor::set_lockState(UnityEngine.CursorLockMode)") == 0)
        {
            g_cursorSetLock = reinterpret_cast<CursorSetLockFn>(original);
            return reinterpret_cast<void*>(&NativeSetCursorLock);
        }
        if (std::strcmp(name, "UnityEngine.Cursor::get_lockState()") == 0)
        {
            g_cursorGetLock = reinterpret_cast<CursorGetLockFn>(original);
            return reinterpret_cast<void*>(&NativeGetCursorLock);
        }
        if (std::strcmp(name, "UnityEngine.Cursor::set_visible(System.Boolean)") == 0)
        {
            g_cursorSetVisible = reinterpret_cast<CursorSetVisibleFn>(original);
            return reinterpret_cast<void*>(&NativeSetCursorVisible);
        }
        if (std::strcmp(name, "UnityEngine.Cursor::get_visible()") == 0)
        {
            g_cursorGetVisible = reinterpret_cast<CursorGetVisibleFn>(original);
            return reinterpret_cast<void*>(&NativeGetCursorVisible);
        }
        // Input mouse gating, only while the override cursor is active.
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetAxis_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)") == 0)
        {
            g_nativeAxisInjected = reinterpret_cast<NativeAxisFn>(original);
            return reinterpret_cast<void*>(&NativeAxisInjected);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetAxisRaw_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)") == 0)
        {
            g_nativeAxisRawInjected = reinterpret_cast<NativeAxisFn>(original);
            return reinterpret_cast<void*>(&NativeAxisRawInjected);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetAxis__Unmanaged(System.Byte*,System.Int32)") == 0)
        {
            g_nativeAxisUnmanaged = reinterpret_cast<NativeAxisUnmanagedFn>(original);
            return reinterpret_cast<void*>(&NativeAxisUnmanaged);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetAxisRaw__Unmanaged(System.Byte*,System.Int32)") == 0)
        {
            g_nativeAxisRawUnmanaged = reinterpret_cast<NativeAxisUnmanagedFn>(original);
            return reinterpret_cast<void*>(&NativeAxisRawUnmanaged);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetButton_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)") == 0)
        {
            g_nativeButtonInjected[0] = reinterpret_cast<NativeButtonFn>(original);
            return reinterpret_cast<void*>(&NativeButtonInjected<0>);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetButtonDown_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)") == 0)
        {
            g_nativeButtonInjected[1] = reinterpret_cast<NativeButtonFn>(original);
            return reinterpret_cast<void*>(&NativeButtonInjected<1>);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetButtonUp_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)") == 0)
        {
            g_nativeButtonInjected[2] = reinterpret_cast<NativeButtonFn>(original);
            return reinterpret_cast<void*>(&NativeButtonInjected<2>);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetButton__Unmanaged(System.Byte*,System.Int32)") == 0)
        {
            g_nativeButtonUnmanaged[0] = reinterpret_cast<NativeButtonUnmanagedFn>(original);
            return reinterpret_cast<void*>(&NativeButtonUnmanaged<0>);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetButtonDown__Unmanaged(System.Byte*,System.Int32)") == 0)
        {
            g_nativeButtonUnmanaged[1] = reinterpret_cast<NativeButtonUnmanagedFn>(original);
            return reinterpret_cast<void*>(&NativeButtonUnmanaged<1>);
        }
        if (std::strcmp(name, "UnityEngine.Internal.InputUnsafeUtility::GetButtonUp__Unmanaged(System.Byte*,System.Int32)") == 0)
        {
            g_nativeButtonUnmanaged[2] = reinterpret_cast<NativeButtonUnmanagedFn>(original);
            return reinterpret_cast<void*>(&NativeButtonUnmanaged<2>);
        }
        if (std::strcmp(name, "UnityEngine.Input::GetMouseButton(System.Int32)") == 0)
        {
            g_nativeMouseButton[0] = reinterpret_cast<NativeMouseButtonFn>(original);
            return reinterpret_cast<void*>(&NativeMouseButton0);
        }
        if (std::strcmp(name, "UnityEngine.Input::GetMouseButtonDown(System.Int32)") == 0)
        {
            g_nativeMouseButton[1] = reinterpret_cast<NativeMouseButtonFn>(original);
            return reinterpret_cast<void*>(&NativeMouseButton1);
        }
        if (std::strcmp(name, "UnityEngine.Input::GetMouseButtonUp(System.Int32)") == 0)
        {
            g_nativeMouseButton[2] = reinterpret_cast<NativeMouseButtonFn>(original);
            return reinterpret_cast<void*>(&NativeMouseButton2);
        }
        if (std::strcmp(name, "UnityEngine.Input::GetKeyInt(UnityEngine.KeyCode)") == 0)
        {
            g_nativeKey[0] = reinterpret_cast<NativeMouseButtonFn>(original);
            return reinterpret_cast<void*>(&NativeKey0);
        }
        if (std::strcmp(name, "UnityEngine.Input::GetKeyDownInt(UnityEngine.KeyCode)") == 0)
        {
            g_nativeKey[1] = reinterpret_cast<NativeMouseButtonFn>(original);
            return reinterpret_cast<void*>(&NativeKey1);
        }
        if (std::strcmp(name, "UnityEngine.Input::GetKeyUpInt(UnityEngine.KeyCode)") == 0)
        {
            g_nativeKey[2] = reinterpret_cast<NativeMouseButtonFn>(original);
            return reinterpret_cast<void*>(&NativeKey2);
        }
        return original;
    }
    const std::filesystem::path& Root() { return Config().root; }

    void Tick()
    {
        if (!Enabled())
            return;
        if (Config().lac)
        {
            if (!Config().nativeInput)
                lac::TickLac();
            else
                lac::TickNativeInput();
            return;
        }
        static auto frameCount = Resolve<int (*)()>("UnityEngine.Time::get_frameCount()");
        if (!frameCount || frameCount() == lastFrame)
            return;
        lastFrame = frameCount();
        TraceFrame(lastFrame);
        if (!window || !IsWindow(window))
            window = UnityWindow();
        const auto& cfg = Config();
        ApplySettings(cfg);
        if (!window || GetForegroundWindow() != window)
        {
            // Sample held buttons again when focus returns without generating edges.
            previous.fill(true);
            queued.clear();
            swipeStep = 3;
            pausePressed = false;
            tilt = 0;
            return;
        }

        std::array<bool, ActionCount> down{};
        for (size_t i = 0; i < down.size(); ++i)
            for (int key : cfg.keys[i])
                if (i != Pause || key != VK_ESCAPE || !cfg.nativeEscape)
                    down[i] = down[i] || (GetAsyncKeyState(key) & 0x8000);
        static auto xinput = cfg.xinput ? LoadXInput() : nullptr;
        float stick = 0;
        if (xinput)
        {
            for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i)
            {
                XINPUT_STATE state{};
                if (xinput(i, &state) != ERROR_SUCCESS)
                    continue;
                const WORD buttons = state.Gamepad.wButtons;
                down[Jump] = down[Jump] || (buttons & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_DPAD_UP));
                down[Slide] = down[Slide] || (buttons & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_DPAD_DOWN));
                down[Left] = down[Left] || (buttons & XINPUT_GAMEPAD_DPAD_LEFT);
                down[Right] = down[Right] || (buttons & XINPUT_GAMEPAD_DPAD_RIGHT);
                down[Pause] = down[Pause] || (buttons & XINPUT_GAMEPAD_START);
                const int raw = state.Gamepad.sThumbLX;
                const int amount = std::abs(raw) - XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
                if (amount > 0)
                    stick = std::copysign(std::min(1.0f, float(amount) / (32767 - XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE)), float(raw));
                break;
            }
        }
        float keyboard = float(down[LeanRight]) - float(down[LeanLeft]);
        const float sample = std::clamp((keyboard != 0 ? keyboard : stick) * cfg.sensitivity, -1.0f, 1.0f);
        if (TraceInput() && std::abs(tilt - sample) > 0.1f)
            Log("PC input: lateral tilt %+.2f", sample);
        tilt = sample;
        pausePressed = down[Pause] && !previous[Pause];
        if (down[Fullscreen] && !previous[Fullscreen])
            ToggleFullscreen();
        for (int i = Jump; i <= Right; ++i)
            if (down[i] && !previous[i] && queued.size() < 8)
                queued.push_back(Action(i));
        previous = down;

        if (swipeStep < 3)
            ++swipeStep;
        if (swipeStep == 3 && !queued.empty() && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000))
        {
            RECT rect{};
            GetClientRect(window, &rect);
            const auto direction = queued.front();
            queued.pop_front();
            if (TraceInput())
            {
                static const char* names[] = {"jump", "slide", "turn left", "turn right"};
                Log("PC input: %s swipe", names[direction]);
            }
            const float distance = float(std::min(rect.right, rect.bottom)) * 0.42f;
            currentSwipe = {0, rect.right * 0.5f, rect.bottom * 0.5f,
                direction == Left ? -distance : direction == Right ? distance : 0.0f,
                direction == Slide ? -distance : direction == Jump ? distance : 0.0f};
            swipeStep = 0;
        }
    }

    bool GetSwipe(Swipe& swipe)
    {
        if (swipeStep == 3)
            return false;
        swipe = currentSwipe;
        if (swipeStep != 0)
        {
            swipe.x += swipe.dx;
            swipe.y += swipe.dy;
        }
        if (swipeStep != 1)
            swipe.dx = swipe.dy = 0;
        swipe.phase = swipeStep == 2 ? 3 : swipeStep;
        return true;
    }

    float Tilt()
    {
        Tick();
        return tilt;
    }

    void OnUpdate(const MethodInfo* method, void* object)
    {
        const auto& cfg = Config();
        if (!cfg.enabled)
            return;
        if (cfg.lac)
        {
            // Track the managed method around the call (paired with
            // AfterUpdate) so wrappers can scope per-method fixes. This is
            // needed by both profiles: stock uses InPlayerWeaponUpdate() to
            // let fire/aim through during a vehicle and for the seat gun.
            lac::PushCurrentMethod(method);
            if (cfg.nativeInput)
            {
                // il2cpp_runtime_invoke is also used during engine startup
                // (before UnityPlayer's Time/native input state exists), so
                // only tick from per-frame Update methods, as the custom
                // profile does. Touch reads also call Tick() later on.
                if (method && method->name)
                {
                    const size_t length = std::strlen(method->name);
                    if (length >= 6 && std::strcmp(method->name + length - 6, "Update") == 0)
                        lac::TickNativeInput();
                }
                lac::NoteGameplayUpdate(method, object);
                return;
            }
            if (!method || !method->name || !object)
                return;
            const size_t length = std::strlen(method->name);
            if (length < 6 || std::strcmp(method->name + length - 6, "Update") != 0)
                return;
            Tick();
            lac::NoteGameplayUpdate(method, object);
            lac::KillFeedUpdateFlag() = method->klass && method->klass->name &&
                std::strcmp(method->klass->name, "PlayerKillFeed") == 0 &&
                std::strcmp(method->name, "Update") == 0;
            return;
        }
        if (!object || !method || cfg.updateClass.empty() || cfg.updateClass != method->klass->name ||
            std::strcmp(method->name, "Update") != 0)
            return;
        Tick();
        if (!pausePressed || cfg.pauseMethod.empty())
            return;
        pausePressed = false;
        if (!StateFlag(method, object, cfg.startedField, cfg.startedField.empty()) ||
            StateFlag(method, object, cfg.overField, false) || StateFlag(method, object, cfg.pausedField, false))
            return;
        if (auto pause = il2cpp_class_get_method_from_name(method->klass, cfg.pauseMethod.c_str(), 0))
        {
            Il2CppException* exception = nullptr;
            dur_orig_il2cpp_runtime_invoke(pause, object, nullptr, &exception);
            if (exception)
                Log("PC input: the game's pause callback raised an exception");
            else if (TraceInput())
                Log("PC input: original pause callback invoked");
        }
    }

    void AfterUpdate()
    {
        if (Config().enabled && Config().lac)
        {
            lac::PopCurrentMethod();
            if (!Config().nativeInput)
                lac::KillFeedUpdateFlag() = false;
        }
    }

    void* Icall(const char* name)
    {
        if (!name || !Enabled())
            return nullptr;
        if (Config().lac)
        {
            using namespace lac;
            struct Entry { const char* name; void* fn; };
            // Crash/compatibility fixes: the Windows player has no Android
            // keyboard/IME object and its IL2CPP allocator differs from the
            // Android player's; these stay active in nativeInput mode.
            static const Entry crashEntries[] = {
                {"UnityEngine.TouchScreenKeyboard::TouchScreenKeyboard_InternalConstructorHelper_Injected(UnityEngine.TouchScreenKeyboard_InternalConstructorHelperArguments&,UnityEngine.Bindings.ManagedSpanWrapper&,UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&KbCtor)},
                {"UnityEngine.TouchScreenKeyboard::Internal_Destroy(System.IntPtr)", reinterpret_cast<void*>(&KbDestroy)},
                {"UnityEngine.TouchScreenKeyboard::get_text_Injected(System.IntPtr,UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&KbGetText)},
                {"UnityEngine.TouchScreenKeyboard::set_text_Injected(System.IntPtr,UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&KbSetText)},
                {"UnityEngine.TouchScreenKeyboard::set_hideInput(System.Boolean)", reinterpret_cast<void*>(&KbSetHideInput)},
                {"UnityEngine.TouchScreenKeyboard::get_inputFieldAppearance()", reinterpret_cast<void*>(&KbAppearance)},
                {"UnityEngine.TouchScreenKeyboard::get_active_Injected(System.IntPtr)", reinterpret_cast<void*>(&KbGetActive)},
                {"UnityEngine.TouchScreenKeyboard::set_active_Injected(System.IntPtr,System.Boolean)", reinterpret_cast<void*>(&KbSetActive)},
                {"UnityEngine.TouchScreenKeyboard::get_status_Injected(System.IntPtr)", reinterpret_cast<void*>(&KbGetStatus)},
                {"UnityEngine.TouchScreenKeyboard::set_characterLimit_Injected(System.IntPtr,System.Int32)", reinterpret_cast<void*>(&KbSetCharacterLimit)},
                {"UnityEngine.TouchScreenKeyboard::get_canGetSelection_Injected(System.IntPtr)", reinterpret_cast<void*>(&KbCanGetSelection)},
                {"UnityEngine.TouchScreenKeyboard::get_canSetSelection_Injected(System.IntPtr)", reinterpret_cast<void*>(&KbCanSetSelection)},
                {"UnityEngine.TouchScreenKeyboard::GetSelection(System.Int32&,System.Int32&)", reinterpret_cast<void*>(&KbGetSelection)},
                {"UnityEngine.TouchScreenKeyboard::SetSelection(System.Int32,System.Int32)", reinterpret_cast<void*>(&KbSetSelection)},
                {"UnityEngine.TouchScreenKeyboard::IsInPlaceEditingAllowed()", reinterpret_cast<void*>(&One)},
                {"UnityEngine.Object::GetName_Injected(System.IntPtr,UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&GetNameImpl)},
                {"UnityEngine.Bindings.BindingsAllocator::Free(System.Void*)", reinterpret_cast<void*>(&FreeVoid)},
                {"UnityEngine.Bindings.BindingsAllocator::FreeNativeOwnedMemory(System.Void*)", reinterpret_cast<void*>(&FreeNativeOwnedVoid)},
                {"UnityEngine.Application::get_persistentDataPath_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&PersistentDataPathInjected)},
            };
            // Custom keyboard/mouse/gamepad mapping and Android-like cursor/
            // platform overrides; skipped when nativeInput asks for the stock
            // UnityEngine.Input path.
            static const Entry inputEntries[] = {
                {"UnityEngine.Input::GetKeyInt(UnityEngine.KeyCode)", reinterpret_cast<void*>(&KeyInt)},
                {"UnityEngine.Input::GetKeyDownInt(UnityEngine.KeyCode)", reinterpret_cast<void*>(&KeyDownInt)},
                {"UnityEngine.Input::GetKeyUpInt(UnityEngine.KeyCode)", reinterpret_cast<void*>(&KeyUpInt)},
                {"UnityEngine.Input::GetMouseButton(System.Int32)", reinterpret_cast<void*>(&MouseButton)},
                {"UnityEngine.Input::GetMouseButtonDown(System.Int32)", reinterpret_cast<void*>(&MouseButtonDown)},
                {"UnityEngine.Input::GetMouseButtonUp(System.Int32)", reinterpret_cast<void*>(&MouseButtonUp)},
                {"UnityEngine.Input::get_anyKey()", reinterpret_cast<void*>(&AnyKey)},
                // touchCount/GetTouch_Injected are deliberately not listed: the
                // mouse-as-touch adapter in custom_imports.cpp wraps them and
                // pc::TouchAllowed() gates it (editor only in stock/custom).
                {"UnityEngine.Input::GetMousePresentInternal()", reinterpret_cast<void*>(&One)},
                {"UnityEngine.Input::GetTouchSupportedInternal()", reinterpret_cast<void*>(&Zero)},
                {"UnityEngine.Input::CheckDisabled()", reinterpret_cast<void*>(&Zero)},
                {"UnityEngine.Cursor::get_visible()", reinterpret_cast<void*>(&CursorGetVisible)},
                {"UnityEngine.Cursor::set_visible(System.Boolean)", reinterpret_cast<void*>(&CursorSetVisible)},
                {"UnityEngine.Cursor::get_lockState()", reinterpret_cast<void*>(&CursorGetLock)},
                {"UnityEngine.Cursor::set_lockState(UnityEngine.CursorLockMode)", reinterpret_cast<void*>(&CursorSetLock)},
                {"UnityEngine.Application::get_platform()", reinterpret_cast<void*>(&ApplicationPlatform)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetKeyString__Unmanaged(System.Byte*,System.Int32)", reinterpret_cast<void*>(&KeyStringUnmanaged)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetKeyUpString__Unmanaged(System.Byte*,System.Int32)", reinterpret_cast<void*>(&KeyUpStringUnmanaged)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetKeyDownString_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&KeyDownStringInjected)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetKeyDownString__Unmanaged(System.Byte*,System.Int32)", reinterpret_cast<void*>(&KeyDownStringUnmanaged)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetAxis_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&GetAxisInjectedImpl)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetAxis__Unmanaged(System.Byte*,System.Int32)", reinterpret_cast<void*>(&GetAxisUnmanaged)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetAxisRaw_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&GetAxisRawInjectedImpl)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetAxisRaw__Unmanaged(System.Byte*,System.Int32)", reinterpret_cast<void*>(&GetAxisRawUnmanaged)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetButton_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&ButtonInjected<0>)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetButton__Unmanaged(System.Byte*,System.Int32)", reinterpret_cast<void*>(&ButtonUnmanaged<0>)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetButtonDown_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&ButtonInjected<1>)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetButtonDown__Unmanaged(System.Byte*,System.Int32)", reinterpret_cast<void*>(&ButtonUnmanaged<1>)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetButtonUp_Injected(UnityEngine.Bindings.ManagedSpanWrapper&)", reinterpret_cast<void*>(&ButtonInjected<2>)},
                {"UnityEngine.Internal.InputUnsafeUtility::GetButtonUp__Unmanaged(System.Byte*,System.Int32)", reinterpret_cast<void*>(&ButtonUnmanaged<2>)},
            };
            for (const auto& entry : crashEntries)
                if (std::strcmp(name, entry.name) == 0)
                    return entry.fn;
            if (!Config().nativeInput)
                for (const auto& entry : inputEntries)
                    if (std::strcmp(name, entry.name) == 0)
                        return entry.fn;
            // T30: con calidad forzada se topan los setters de
            // QualitySettings que el juego reaplica tras el arranque.
            if (ActiveQualityLimits())
            {
                static const Entry qualityEntries[] = {
                    {"UnityEngine.QualitySettings::SetQualityLevel(System.Int32,System.Boolean)", reinterpret_cast<void*>(&QsSetQualityLevel)},
                    {"UnityEngine.QualitySettings::set_shadowDistance(System.Single)", reinterpret_cast<void*>(&QsSetShadowDistance)},
                    {"UnityEngine.QualitySettings::set_pixelLightCount(System.Int32)", reinterpret_cast<void*>(&QsSetPixelLightCount)},
                    {"UnityEngine.QualitySettings::set_lodBias(System.Single)", reinterpret_cast<void*>(&QsSetLodBias)},
                    {"UnityEngine.QualitySettings::set_shadows(UnityEngine.ShadowQuality)", reinterpret_cast<void*>(&QsSetShadows)},
                    {"UnityEngine.QualitySettings::set_shadowResolution(UnityEngine.ShadowResolution)", reinterpret_cast<void*>(&QsSetShadowResolution)},
                    {"UnityEngine.QualitySettings::set_antiAliasing(System.Int32)", reinterpret_cast<void*>(&QsSetAntiAliasing)},
                    {"UnityEngine.QualitySettings::set_anisotropicFiltering(UnityEngine.AnisotropicFiltering)", reinterpret_cast<void*>(&QsSetAnisotropicFiltering)},
                    {"UnityEngine.QualitySettings::set_globalTextureMipmapLimit(System.Int32)", reinterpret_cast<void*>(&QsSetGlobalTextureMipmapLimit)},
                    {"UnityEngine.QualitySettings::set_skinWeights(UnityEngine.SkinWeights)", reinterpret_cast<void*>(&QsSetSkinWeights)},
                };
                for (const auto& entry : qualityEntries)
                    if (std::strcmp(name, entry.name) == 0)
                        return entry.fn;
            }
            return PreferenceIcall(name);
        }
        if (std::strcmp(name, "UnityEngine.Input::get_acceleration_Injected(UnityEngine.Vector3&)") == 0)
            return reinterpret_cast<void*>(&Acceleration);
        return PreferenceIcall(name);
    }
}

extern "C" void lac_devlog_chat(const char* kind, uint64_t il2cppStr)
{
    if (!recomp::pc::devlog::DevConsoleEnabled())
        return;
    const std::string raw = recomp::pc::devlog::ReadIl2CppStringUtf8(il2cppStr);
    const std::string clean = recomp::pc::devlog::CleanChatText(raw);
    if (clean.empty())
        return;
    const char* tag = kind ? kind : "MSG";
    recomp::Log("[chat] [%s] %s", tag, clean.c_str());
    recomp::pc::devlog::AppendChatHistory(tag, clean);
}

extern "C" void lac_devlog_connect(const char* proto, uint64_t il2cppStr, uint32_t port)
{
    if (!recomp::pc::devlog::DevConsoleEnabled())
        return;
    std::string addr = recomp::pc::devlog::ReadIl2CppStringUtf8(il2cppStr);
    if (addr.empty())
        addr = "(vacío)";
    recomp::Log("[server] Conexión [%s] -> %s:%u", proto ? proto : "NET", addr.c_str(), unsigned(port));
}
