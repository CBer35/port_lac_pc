// Lanzador de Los Angeles Crimes para Windows x64.
// - Al abrirse sin flags de API ni -console/-no-menu/-direct muestra un menú
//   gráfico (launcher_ui.c) para elegir API gráfica, resolución, pantalla
//   completa, FPS, volumen, sensibilidad y controles; al pulsar "Jugar" guarda
//   PCSettings.json y continúa con el lanzamiento normal.
// - Lee "renderer" de PCSettings.json (junto a LAC.exe) **solo si la API
//   efectiva usa Vulkan** (vulkan/auto o flag -force-vulkan):
//     "auto" (por defecto): añade SwiftShader como ICD adicional mediante
//       VK_ADD_DRIVER_FILES; Unity usa la GPU Vulkan nativa si existe
//       (preferencia discrete > integrated > virtual > CPU) y cae a SwiftShader
//       solo cuando no hay ningún dispositivo Vulkan hardware utilizable.
//     "gpu" (o "vulkan"): no añade SwiftShader; usa solo los ICD del sistema.
//     "swiftshader" (o "cpu"): fuerza solo el ICD local vk_swiftshader_icd.json.
// - Desactiva las capas Vulkan implícitas de terceros (OBS, RTSS, TikTok...)
//   con VK_LOADER_LAYERS_DISABLE=~all~ si el usuario no definió esa variable;
//   LAC_KEEP_VK_LAYERS=1 lo anula.
// - Lee "graphicsApi" de PCSettings.json o la variable LAC_GRAPHICS_API:
//     "gles" (por defecto, recomendada): OpenGL ES 3.0 con Mesa 26.3.2 local
//       (opengl32.dll) sobre D3D12 (D3D12\D3D12Core.dll 1.618.5): añade
//       -force-gles30 y GALLIUM_DRIVER=d3d12. Evita el driver Vulkan/Intel y
//       su crash en igvk64; requiere ambos archivos junto a LAC.exe.
//     "vulkan" (inestable/experimental): añade -force-vulkan y los flags
//       Vulkan seguros de T21.
//     "d3d11"/"d3d12"/"glcore": experimental, añade -force-gfx-without-build
//       (el build del juego no trae shaders para estas APIs).
//     "auto": no fuerza API (manda boot.config; en la dist, Vulkan con T21).
//   Un flag -force-vulkan/-force-gles*/-force-d3d*/-force-glcore pasado a LAC.exe
//   tiene prioridad sobre la configuración (p. ej. -force-gles30 manual).
// - Arranca LACGame.exe (el reproductor Unity original) con los mismos
//   argumentos y directorio de trabajo.
// - Con "-console" muestra en una consola, en tiempo real, los registros de
//   Unity (Player.log) y del port (unityrecomp_recomp.log/-stderr.log) y avisa
//   cuando la ventana del juego deja de responder; el juego se lanza igual que
//   sin el argumento (sin consola propia) y no se cierra al cerrar la consola.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#include <string.h>
#include <stdarg.h>

#include "launcher_ui.h"

typedef enum { RENDER_AUTO, RENDER_GPU, RENDER_SWIFTSHADER } RendererMode;

// API gráfica solicitada al reproductor Unity (argv).
typedef enum { GFX_GLES, GFX_VULKAN, GFX_D3D11, GFX_D3D12, GFX_GLCORE, GFX_AUTO } GraphicsApi;

static HANDLE g_consoleOut = INVALID_HANDLE_VALUE;
static HANDLE g_consoleIn = INVALID_HANDLE_VALUE;

static char LowerAscii(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

static wchar_t LowerAsciiW(wchar_t c)
{
    return (c >= L'A' && c <= L'Z') ? (wchar_t)(c + (L'a' - L'A')) : c;
}

static int SameText(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (LowerAscii(*a++) != LowerAscii(*b++))
            return 0;
    }
    return *a == 0 && *b == 0;
}

static void Trim(char *text)
{
    char *start = text;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n')
        ++start;
    size_t len = strlen(start);
    while (len > 0 && (start[len - 1] == ' ' || start[len - 1] == '\t' ||
                       start[len - 1] == '\r' || start[len - 1] == '\n'))
        --len;
    memmove(text, start, len);
    text[len] = 0;
}

// Extrae el valor de cadena de una clave JSON sencilla (sin escapes complejos).
// Devuelve 1 si encontró "key": "...".
static int ReadJsonString(const wchar_t *path, const char *key, char *out, size_t cap)
{
    HANDLE file = CreateFileW(path, GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 1024 * 1024)
    {
        CloseHandle(file);
        return 0;
    }
    DWORD bytes = (DWORD)size.QuadPart;
    char *buf = (char *)HeapAlloc(GetProcessHeap(), 0, bytes + 1);
    if (!buf)
    {
        CloseHandle(file);
        return 0;
    }
    DWORD read = 0;
    BOOL ok = ReadFile(file, buf, bytes, &read, NULL);
    CloseHandle(file);
    if (!ok)
    {
        HeapFree(GetProcessHeap(), 0, buf);
        return 0;
    }
    buf[read] = 0;

    const size_t keyLen = strlen(key);
    int found = 0;
    for (size_t i = 0; i + keyLen + 2 <= read; ++i)
    {
        if (buf[i] != '"' || memcmp(buf + i + 1, key, keyLen) != 0 || buf[i + keyLen + 1] != '"')
            continue;
        size_t j = i + keyLen + 2;
        while (j < read && (buf[j] == ' ' || buf[j] == '\t' || buf[j] == '\r' || buf[j] == '\n'))
            ++j;
        if (j >= read || buf[j] != ':')
            continue;
        ++j;
        while (j < read && (buf[j] == ' ' || buf[j] == '\t' || buf[j] == '\r' || buf[j] == '\n'))
            ++j;
        if (j >= read || buf[j] != '"')
            continue;
        ++j;
        size_t n = 0;
        while (j < read && buf[j] != '"')
        {
            char c = buf[j++];
            if (c == '\\' && j < read)
                c = buf[j++];
            if (n + 1 < cap)
                out[n++] = c;
        }
        out[n] = 0;
        found = 1;
        break;
    }
    HeapFree(GetProcessHeap(), 0, buf);
    return found;
}

// Extrae un booleano JSON sencillo ("key": true / false). Devuelve 1 si lo encontró.
static int ReadJsonBool(const wchar_t *path, const char *key, int *out)
{
    HANDLE file = CreateFileW(path, GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 1024 * 1024)
    {
        CloseHandle(file);
        return 0;
    }
    DWORD bytes = (DWORD)size.QuadPart;
    char *buf = (char *)HeapAlloc(GetProcessHeap(), 0, bytes + 1);
    if (!buf)
    {
        CloseHandle(file);
        return 0;
    }
    DWORD read = 0;
    BOOL ok = ReadFile(file, buf, bytes, &read, NULL);
    CloseHandle(file);
    if (!ok)
    {
        HeapFree(GetProcessHeap(), 0, buf);
        return 0;
    }
    buf[read] = 0;

    const size_t keyLen = strlen(key);
    int found = 0;
    for (size_t i = 0; i + keyLen + 2 <= read; ++i)
    {
        if (buf[i] != '"' || memcmp(buf + i + 1, key, keyLen) != 0 || buf[i + keyLen + 1] != '"')
            continue;
        size_t j = i + keyLen + 2;
        while (j < read && (buf[j] == ' ' || buf[j] == '\t' || buf[j] == '\r' || buf[j] == '\n'))
            ++j;
        if (j >= read || buf[j] != ':')
            continue;
        ++j;
        while (j < read && (buf[j] == ' ' || buf[j] == '\t' || buf[j] == '\r' || buf[j] == '\n'))
            ++j;
        if (j + 4 <= read && memcmp(buf + j, "true", 4) == 0)
        {
            *out = 1;
            found = 1;
            break;
        }
        if (j + 5 <= read && memcmp(buf + j, "false", 5) == 0)
        {
            *out = 0;
            found = 1;
            break;
        }
    }
    HeapFree(GetProcessHeap(), 0, buf);
    return found;
}

static int LoadDevMode(const wchar_t *folder)
{
    wchar_t path[32768];
    if (swprintf(path, sizeof(path) / sizeof(path[0]), L"%ls\\PCSettings.json", folder) < 0)
        return 0;
    int enabled = 0;
    if (ReadJsonBool(path, "devMode", &enabled))
        return enabled;
    return 0;
}

static RendererMode LoadRendererMode(const wchar_t *folder)
{
    wchar_t path[32768];
    if (swprintf(path, sizeof(path) / sizeof(path[0]), L"%ls\\PCSettings.json", folder) < 0)
        return RENDER_AUTO;
    char value[64];
    if (!ReadJsonString(path, "renderer", value, sizeof(value)))
        return RENDER_AUTO;
    Trim(value);
    if (SameText(value, "gpu") || SameText(value, "vulkan") || SameText(value, "hardware"))
        return RENDER_GPU;
    if (SameText(value, "swiftshader") || SameText(value, "cpu") || SameText(value, "software"))
        return RENDER_SWIFTSHADER;
    return RENDER_AUTO;
}

static int TryParseGraphicsApi(const char *value, GraphicsApi *out)
{
    if (SameText(value, "gles") || SameText(value, "opengles") ||
        SameText(value, "opengl-es") || SameText(value, "gl") ||
        SameText(value, "gles30") || SameText(value, "gles-mesa") ||
        SameText(value, "gles-d3d12") || SameText(value, "mesa"))
    {
        *out = GFX_GLES;
        return 1;
    }
    if (SameText(value, "vulkan") || SameText(value, "vk"))
    {
        *out = GFX_VULKAN;
        return 1;
    }
    if (SameText(value, "d3d11") || SameText(value, "direct3d11"))
    {
        *out = GFX_D3D11;
        return 1;
    }
    if (SameText(value, "d3d12") || SameText(value, "direct3d12"))
    {
        *out = GFX_D3D12;
        return 1;
    }
    if (SameText(value, "glcore") || SameText(value, "openglcore") ||
        SameText(value, "opengl-core"))
    {
        *out = GFX_GLCORE;
        return 1;
    }
    if (SameText(value, "auto") || SameText(value, "default"))
    {
        *out = GFX_AUTO;
        return 1;
    }
    return 0;
}

// Por defecto este build pide GLES 3.0 (Mesa/D3D12) si no hay configuración válida.
static GraphicsApi LoadGraphicsApi(const wchar_t *folder)
{
    GraphicsApi api = GFX_GLES;
    wchar_t env[64];
    DWORD len = GetEnvironmentVariableW(L"LAC_GRAPHICS_API", env,
                                        (DWORD)(sizeof(env) / sizeof(env[0])));
    if (len > 0 && len < (DWORD)(sizeof(env) / sizeof(env[0])))
    {
        env[len] = 0;
        char utf8[128];
        if (WideCharToMultiByte(CP_UTF8, 0, env, -1, utf8, (int)sizeof(utf8), NULL, NULL) > 0)
        {
            Trim(utf8);
            if (TryParseGraphicsApi(utf8, &api))
                return api;
        }
    }
    wchar_t path[32768];
    if (swprintf(path, sizeof(path) / sizeof(path[0]), L"%ls\\PCSettings.json", folder) < 0)
        return api;
    char value[64];
    if (!ReadJsonString(path, "graphicsApi", value, sizeof(value)))
        return api;
    Trim(value);
    if (TryParseGraphicsApi(value, &api))
        return api;
    return GFX_GLES;
}

static const wchar_t *GraphicsApiName(GraphicsApi api)
{
    switch (api)
    {
    case GFX_GLES: return L"OpenGL ES 3.0 (Mesa/D3D12) (recomendada)";
    case GFX_VULKAN: return L"Vulkan (inestable, experimental)";
    case GFX_D3D11: return L"Direct3D 11 (inestable, experimental, sin shaders)";
    case GFX_D3D12: return L"Direct3D 12 (inestable, experimental, sin shaders)";
    case GFX_GLCORE: return L"OpenGL Core (inestable, experimental, sin shaders)";
    case GFX_AUTO: return L"auto (boot.config)";
    }
    return L"OpenGL ES 3.0 (Mesa/D3D12) (recomendada)";
}

static const wchar_t *GraphicsApiArgs(GraphicsApi api)
{
    switch (api)
    {
    case GFX_GLES: return L"-force-gles30";
    case GFX_VULKAN: return L"-force-vulkan";
    case GFX_D3D11: return L"-force-d3d11 -force-gfx-without-build";
    case GFX_D3D12: return L"-force-d3d12 -force-gfx-without-build";
    case GFX_GLCORE: return L"-force-glcore -force-gfx-without-build";
    case GFX_AUTO: return L"";
    }
    return L"-force-vulkan";
}

// Detecta si el usuario pasó ya un flag de API gráfica a LAC.exe para no
// duplicar/contradecir la configuración: 0 = ninguno, 1 = Vulkan, 2 = otro.
static int TokenStartsWithCI(const wchar_t *start, size_t len, const wchar_t *prefix)
{
    size_t i = 0;
    while (prefix[i])
    {
        if (i >= len || LowerAsciiW(start[i]) != LowerAsciiW(prefix[i]))
            return 0;
        ++i;
    }
    return 1;
}

static int ScanUserGraphicsFlags(const wchar_t *args)
{
    if (!args)
        return 0;
    const wchar_t *q = args;
    while (*q)
    {
        while (*q == L' ' || *q == L'\t')
            ++q;
        if (!*q)
            break;
        const wchar_t *start = q;
        BOOL inQuotes = FALSE;
        while (*q)
        {
            if (*q == L'"')
            {
                inQuotes = !inQuotes;
                ++q;
            }
            else if (!inQuotes && (*q == L' ' || *q == L'\t'))
            {
                break;
            }
            else
            {
                ++q;
            }
        }
        size_t len = (size_t)(q - start);
        if (TokenStartsWithCI(start, len, L"-force-vulkan"))
            return 1;
        if (TokenStartsWithCI(start, len, L"-force-gles") ||
            TokenStartsWithCI(start, len, L"-force-d3d11") ||
            TokenStartsWithCI(start, len, L"-force-d3d12") ||
            TokenStartsWithCI(start, len, L"-force-glcore"))
            return 2;
    }
    return 0;
}

// El menú gráfico se muestra al abrir LAC.exe normalmente. Se omite cuando
// se pide modo consola/directo o cuando ya se pasa una API gráfica por argv
// (pruebas y accesos directos existentes conservan el lanzamiento inmediato).
static int ShouldShowMenu(const wchar_t *args)
{
    if (!args)
        return 1;
    if (ScanUserGraphicsFlags(args) != 0)
        return 0;
    const wchar_t *q = args;
    while (*q)
    {
        while (*q == L' ' || *q == L'\t')
            ++q;
        if (!*q)
            break;
        const wchar_t *start = q;
        BOOL inQuotes = FALSE;
        while (*q)
        {
            if (*q == L'"')
            {
                inQuotes = !inQuotes;
                ++q;
            }
            else if (!inQuotes && (*q == L' ' || *q == L'\t'))
                break;
            else
                ++q;
        }
        size_t len = (size_t)(q - start);
        if (TokenStartsWithCI(start, len, L"-console") ||
            TokenStartsWithCI(start, len, L"-no-menu") ||
            TokenStartsWithCI(start, len, L"-direct") ||
            TokenStartsWithCI(start, len, L"-force-gfx-without-build"))
            return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------
// Modo -console: salida a consola + seguimiento en tiempo real de los logs.
// ---------------------------------------------------------------------------

static void ConsoleWriteW(const wchar_t *text, int len)
{
    if (!text || len <= 0 || g_consoleOut == INVALID_HANDLE_VALUE)
        return;
    DWORD mode = 0;
    DWORD written = 0;
    if (GetConsoleMode(g_consoleOut, &mode))
    {
        WriteConsoleW(g_consoleOut, text, (DWORD)len, &written, NULL);
        return;
    }
    int need = WideCharToMultiByte(CP_UTF8, 0, text, len, NULL, 0, NULL, NULL);
    if (need <= 0)
        return;
    char *buf = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)need);
    if (!buf)
        return;
    WideCharToMultiByte(CP_UTF8, 0, text, len, buf, need, NULL, NULL);
    WriteFile(g_consoleOut, buf, (DWORD)need, &written, NULL);
    HeapFree(GetProcessHeap(), 0, buf);
}

static void ConsoleWriteUtf8(const char *text, int len)
{
    if (!text || len <= 0 || g_consoleOut == INVALID_HANDLE_VALUE)
        return;
    int need = MultiByteToWideChar(CP_UTF8, 0, text, len, NULL, 0);
    if (need <= 0)
        return;
    wchar_t *wide = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)need * sizeof(wchar_t));
    if (!wide)
        return;
    MultiByteToWideChar(CP_UTF8, 0, text, len, wide, need);
    ConsoleWriteW(wide, need);
    HeapFree(GetProcessHeap(), 0, wide);
}

static void ConsoleWriteTimestamp(void)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t ts[40];
    if (swprintf(ts, sizeof(ts) / sizeof(ts[0]), L"[%02u:%02u:%02u] ",
                 (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond) > 0)
        ConsoleWriteW(ts, (int)wcslen(ts));
}

static void ConsoleStatus(const wchar_t *fmt, ...)
{
    if (g_consoleOut == INVALID_HANDLE_VALUE)
        return;
    ConsoleWriteTimestamp();
    ConsoleWriteW(L"[estado] ", 9);
    wchar_t msg[2048];
    va_list ap;
    va_start(ap, fmt);
    int n = vswprintf(msg, sizeof(msg) / sizeof(msg[0]), fmt, ap);
    va_end(ap);
    if (n > 0)
    {
        size_t len = wcslen(msg);
        if (len >= sizeof(msg) / sizeof(msg[0]))
            len = sizeof(msg) / sizeof(msg[0]) - 1;
        ConsoleWriteW(msg, (int)len);
    }
    ConsoleWriteW(L"\n", 1);
}

static BOOL SetupConsole(BOOL *own)
{
    *own = FALSE;
    if (!AttachConsole(ATTACH_PARENT_PROCESS))
    {
        if (!AllocConsole())
            return FALSE;
        *own = TRUE;
    }
    if (*own)
        SetConsoleTitleW(L"Los Angeles Crimes - consola");
    g_consoleOut = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                               OPEN_EXISTING, 0, NULL);
    if (g_consoleOut == INVALID_HANDLE_VALUE)
        g_consoleOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (g_consoleOut == INVALID_HANDLE_VALUE || g_consoleOut == NULL)
        return FALSE;
    g_consoleIn = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, 0, NULL);
    return TRUE;
}

static BOOL TokenMatchesConsoleFlag(const wchar_t *start, size_t len)
{
    static const wchar_t flag[] = L"-console";
    if (len >= 2 && start[0] == L'"' && start[len - 1] == L'"')
    {
        ++start;
        len -= 2;
    }
    if (len != 8)
        return FALSE;
    for (size_t i = 0; i < 8; ++i)
    {
        if (LowerAsciiW(start[i]) != flag[i])
            return FALSE;
    }
    return TRUE;
}

// Flags Vulkan que Unity solo consulta en argv (180683030), no en boot.config.
// T21: sin command buffers secundarios (evita el crash de igvk64 en
// vkCmdExecuteCommands) y sin reciclado de command buffers (evita reutilizar
// listas aún en vuelo cuando la fence de presentación no es fiable).
static const wchar_t kDefaultGameArgs[] =
    L"-vulkan-disable-secondary-commandbuffers -disable-vulkan-command-buffer-recycling";

static int WideEquals(const wchar_t *a, const wchar_t *b)
{
    while (*a && *b)
    {
        if (LowerAsciiW(*a++) != LowerAsciiW(*b++))
            return 0;
    }
    return *a == 0 && *b == 0;
}

static int EnvIsTrue(const wchar_t *name)
{
    wchar_t value[32];
    DWORD len = GetEnvironmentVariableW(name, value, (DWORD)(sizeof(value) / sizeof(value[0])));
    if (len == 0 || len >= (DWORD)(sizeof(value) / sizeof(value[0])))
        return 0;
    wchar_t *start = value;
    while (*start == L' ' || *start == L'\t')
        ++start;
    wchar_t *end = start + wcslen(start);
    while (end > start && (end[-1] == L' ' || end[-1] == L'\t'))
        --end;
    *end = 0;
    return WideEquals(start, L"1") || WideEquals(start, L"true") ||
           WideEquals(start, L"yes") || WideEquals(start, L"on");
}

// 1 si la variable de entorno está definida (aunque sea vacía).
static BOOL EnvExists(const wchar_t *name)
{
    wchar_t value[2];
    SetLastError(ERROR_SUCCESS);
    DWORD len = GetEnvironmentVariableW(name, value, 2);
    if (len > 0)
        return TRUE;
    return GetLastError() != ERROR_ENVVAR_NOT_FOUND;
}

// Añade texto a una línea de argumentos con un único espacio separador.
static void AppendArgText(wchar_t *dst, size_t cap, const wchar_t *text)
{
    if (!dst || !text || cap == 0)
        return;
    while (*text == L' ' || *text == L'\t')
        ++text;
    if (!*text)
        return;
    size_t len = wcslen(dst);
    if (len > 0 && len + 1 < cap)
        dst[len++] = L' ';
    while (*text && len + 1 < cap)
        dst[len++] = *text++;
    dst[len] = 0;
}

// Construye los argumentos extra del hijo: flag de API gráfica (si no lo pasó
// ya el usuario) + defaults T21 solo para Vulkan/auto + PCSettings.json
// ("gameArgs", opcional) + variable de entorno LAC_GAME_ARGS (opcional).
static void LoadExtraGameArgs(const wchar_t *folder, const wchar_t *apiFlags,
                              BOOL useVulkanSafe, wchar_t *out, size_t cap)
{
    out[0] = 0;
    AppendArgText(out, cap, apiFlags);
    if (useVulkanSafe && !EnvIsTrue(L"LAC_NO_VK_SAFE_ARGS"))
        AppendArgText(out, cap, kDefaultGameArgs);

    wchar_t path[32768];
    char utf8[2048];
    if (swprintf(path, sizeof(path) / sizeof(path[0]), L"%ls\\PCSettings.json", folder) > 0 &&
        ReadJsonString(path, "gameArgs", utf8, sizeof(utf8)))
    {
        wchar_t wide[2048];
        int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide,
                                    (int)(sizeof(wide) / sizeof(wide[0])));
        if (n > 0)
        {
            wide[sizeof(wide) / sizeof(wide[0]) - 1] = 0;
            AppendArgText(out, cap, wide);
        }
    }

    wchar_t envArgs[2048];
    DWORD envLen = GetEnvironmentVariableW(L"LAC_GAME_ARGS", envArgs,
                                            (DWORD)(sizeof(envArgs) / sizeof(envArgs[0])));
    if (envLen > 0 && envLen < (DWORD)(sizeof(envArgs) / sizeof(envArgs[0])))
    {
        envArgs[envLen] = 0;
        AppendArgText(out, cap, envArgs);
    }
}

// Copia la línea de argumentos descartando las apariciones de "-console".
// El resto de argumentos se conserva tal cual (incluidas sus comillas).
static wchar_t *BuildFilteredArgs(const wchar_t *args, BOOL *foundConsole)
{
    *foundConsole = FALSE;
    size_t srcLen = wcslen(args);
    wchar_t *out = (wchar_t *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                                        (srcLen + 2) * sizeof(wchar_t));
    if (!out)
        return NULL;
    const wchar_t *q = args;
    size_t outLen = 0;
    while (*q)
    {
        while (*q == L' ' || *q == L'\t')
            ++q;
        if (!*q)
            break;
        const wchar_t *start = q;
        BOOL inQuotes = FALSE;
        while (*q)
        {
            if (*q == L'"')
            {
                inQuotes = !inQuotes;
                ++q;
            }
            else if (!inQuotes && (*q == L' ' || *q == L'\t'))
            {
                break;
            }
            else
            {
                ++q;
            }
        }
        size_t tokLen = (size_t)(q - start);
        if (TokenMatchesConsoleFlag(start, tokLen))
        {
            *foundConsole = TRUE;
            continue;
        }
        if (outLen > 0)
            out[outLen++] = L' ';
        memcpy(out + outLen, start, tokLen * sizeof(wchar_t));
        outLen += tokLen;
    }
    out[outLen] = 0;
    return out;
}

typedef struct
{
    wchar_t path[32768];
    const wchar_t *tag;
    DWORD volSerial;
    ULONGLONG fileIndex;
    BOOL haveId;
    LONGLONG offset;
    BOOL skipUnityRecompPrefix;
    char pending[65536];
    int pendingLen;
} TailState;

static BOOL FileIdentity(HANDLE h, DWORD *vol, ULONGLONG *index)
{
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(h, &info))
        return FALSE;
    *vol = info.dwVolumeSerialNumber;
    *index = ((ULONGLONG)info.nFileIndexHigh << 32) | info.nFileIndexLow;
    return TRUE;
}

static BOOL StartsWithA(const char *line, int len, const char *prefix)
{
    int plen = (int)strlen(prefix);
    return len >= plen && memcmp(line, prefix, (size_t)plen) == 0;
}

static BOOL ContainsA(const char *line, int len, const char *needle)
{
    int nlen = (int)strlen(needle);
    if (nlen <= 0 || len < nlen)
        return FALSE;
    for (int i = 0; i <= len - nlen; ++i)
    {
        if (memcmp(line + i, needle, (size_t)nlen) == 0)
            return TRUE;
    }
    return FALSE;
}

static BOOL ShouldHidePortLine(const char *line, int len)
{
    static const char *const kPrefixes[] = {
        "icall abi: ",
        "ui: isActiveAndEnabled(",
        "PLT imports bound: ",
        "ELF DT_NEEDED: ",
        "unresolved ELF strong data ",
        "code registration: ",
        "metadata registration: ",
        "il2cpp_defaults of the image: ",
        "Windows ClassLibraryPAL: ",
        "P/Invoke: ",
        "texture decode: ",
        "LAC: game image at ",
        "registered with libil2cpp",
        "input: the game reads touches",
        "input: the game polls Input.touchCount",
        "window host: window style made resizable:",
        "window host: nested WM_SYSCOMMAND ",
        "window host: configured:",
        "window host: subclass installed",
        "window host: initial window client",
        "window host: sync engine to client",
        "window host: window re-maximized",
        "PC input: keyboard/XInput enabled",
        "PC input LAC: persistentDataPath ->",
        "PC input LAC: Rust window host started",
        "screen: game asks SetResolution ",
    };
    for (size_t i = 0; i < sizeof(kPrefixes) / sizeof(kPrefixes[0]); ++i)
    {
        if (StartsWithA(line, len, kPrefixes[i]))
            return TRUE;
    }
    return FALSE;
}

static BOOL ShouldHideUnityLine(const char *line, int len)
{
    static const char *const kPrefixes[] = {
        "Unable to find method ",
        "[Physics::Module] ",
        "Input System module state changed to: ",
        "Initialize engine version: ",
        "[Subsystems] Discovering subsystems",
        "Forcing GfxDevice: ",
        "GfxDevice: creating device client",
        "Renderer: ",
        "Vendor:   ",
        "Version:  ",
        "GLES:     ",
        "OPENGL LOG: ",
        "Microsoft Media Foundation video decoding",
        "<RI> Initializing input.",
        "<RI> Input initialized.",
        "UnloadTime: ",
        "Unloading ",
        "Total: ",
        "ThreadLog initialized.",
        "Curl error 6: Could not resolve host: config.uca.cloud.unity3d.com",
        "Curl error 6: Could not resolve host: cdp.cloud.unity3d.com",
    };
    for (size_t i = 0; i < sizeof(kPrefixes) / sizeof(kPrefixes[0]); ++i)
    {
        if (StartsWithA(line, len, kPrefixes[i]))
            return TRUE;
    }
    // Fragmentos de la lista de extensiones OpenGL ES 3.0.
    if (StartsWithA(line, len, " GL_") ||
        StartsWithA(line, len, "rate_shader_objects ") ||
        StartsWithA(line, len, "_buffer_object ") ||
        ContainsA(line, len, " GL_EXT_") ||
        ContainsA(line, len, " GL_OES_") ||
        ContainsA(line, len, " GL_ANGLE_"))
        return TRUE;
    return FALSE;
}

static BOOL g_consoleVerbose = FALSE;

static void TailEmitLine(TailState *tail, const char *line, int len)
{
    while (len > 0 && line[len - 1] == '\r')
        --len;
    if (len <= 0)
        return;
    if (tail->skipUnityRecompPrefix && len >= 13 && memcmp(line, "UnityRecomp: ", 13) == 0)
        return;

    const wchar_t *displayTag = tail->tag;
    if (!g_consoleVerbose)
    {
        if (wcscmp(tail->tag, L"port") == 0)
        {
            if (StartsWithA(line, len, "[chat] "))
            {
                displayTag = L"chat";
                line += 7;
                len -= 7;
            }
            else if (StartsWithA(line, len, "[server] "))
            {
                displayTag = L"server";
                line += 9;
                len -= 9;
            }
            else if (StartsWithA(line, len, "[net] "))
            {
                displayTag = L"net";
                line += 6;
                len -= 6;
            }
            else if (StartsWithA(line, len, "[recurso] "))
            {
                displayTag = L"recurso";
                line += 10;
                len -= 10;
            }
            else if (ShouldHidePortLine(line, len))
            {
                return;
            }
        }
        else if (wcscmp(tail->tag, L"unity") == 0)
        {
            if (ShouldHideUnityLine(line, len))
                return;
        }
    }

    ConsoleWriteTimestamp();
    ConsoleWriteW(L"[", 1);
    ConsoleWriteW(displayTag, (int)wcslen(displayTag));
    ConsoleWriteW(L"] ", 2);
    ConsoleWriteUtf8(line, len);
    ConsoleWriteW(L"\n", 1);
}

static void TailInit(TailState *tail, const wchar_t *path, const wchar_t *tag,
                     BOOL skipUnityRecompPrefix)
{
    ZeroMemory(tail, sizeof(*tail));
    wcsncpy(tail->path, path, (sizeof(tail->path) / sizeof(tail->path[0])) - 1);
    tail->tag = tag;
    tail->skipUnityRecompPrefix = skipUnityRecompPrefix;
    HANDLE h = CreateFileW(path, GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    LARGE_INTEGER size;
    if (GetFileSizeEx(h, &size))
    {
        tail->offset = size.QuadPart;
        DWORD vol;
        ULONGLONG index;
        if (FileIdentity(h, &vol, &index))
        {
            tail->volSerial = vol;
            tail->fileIndex = index;
            tail->haveId = TRUE;
        }
    }
    CloseHandle(h);
}

static void TailPump(TailState *tail)
{
    HANDLE h = CreateFileW(tail->path, GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size))
    {
        CloseHandle(h);
        return;
    }
    DWORD vol;
    ULONGLONG index;
    if (FileIdentity(h, &vol, &index))
    {
        if (!tail->haveId || tail->volSerial != vol || tail->fileIndex != index)
        {
            tail->haveId = TRUE;
            tail->volSerial = vol;
            tail->fileIndex = index;
            tail->offset = 0;
            tail->pendingLen = 0;
        }
    }
    if (size.QuadPart < tail->offset)
    {
        tail->offset = 0;
        tail->pendingLen = 0;
    }
    if (size.QuadPart > tail->offset)
    {
        LARGE_INTEGER pos;
        pos.QuadPart = tail->offset;
        SetFilePointerEx(h, pos, NULL, FILE_BEGIN);
        for (;;)
        {
            if (tail->pendingLen >= (int)sizeof(tail->pending) - 1)
            {
                TailEmitLine(tail, tail->pending, tail->pendingLen);
                tail->pendingLen = 0;
            }
            DWORD want = (DWORD)(sizeof(tail->pending) - 1 - tail->pendingLen);
            if (want > 16384)
                want = 16384;
            DWORD got = 0;
            if (!ReadFile(h, tail->pending + tail->pendingLen, want, &got, NULL) || got == 0)
                break;
            tail->pendingLen += (int)got;
            tail->offset += got;
            int start = 0;
            for (int i = 0; i < tail->pendingLen; ++i)
            {
                if (tail->pending[i] == '\n')
                {
                    TailEmitLine(tail, tail->pending + start, i - start);
                    start = i + 1;
                }
            }
            if (start > 0)
            {
                memmove(tail->pending, tail->pending + start, (size_t)(tail->pendingLen - start));
                tail->pendingLen -= start;
            }
        }
    }
    CloseHandle(h);
}

static void TailFlush(TailState *tail)
{
    TailPump(tail);
    if (tail->pendingLen > 0)
    {
        TailEmitLine(tail, tail->pending, tail->pendingLen);
        tail->pendingLen = 0;
    }
}

typedef struct
{
    DWORD pid;
    HWND hwnd;
    BOOL haveWindow;
    BOOL hung;
    DWORD lastWindowCheck;
} MonitorState;

static BOOL CALLBACK FindGameWindow(HWND hwnd, LPARAM lParam)
{
    MonitorState *state = (MonitorState *)lParam;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != state->pid)
        return TRUE;
    if (!IsWindowVisible(hwnd))
        return TRUE;
    wchar_t title[256];
    if (GetWindowTextW(hwnd, title, (int)(sizeof(title) / sizeof(title[0]))) <= 0)
        return TRUE;
    state->hwnd = hwnd;
    state->haveWindow = TRUE;
    return FALSE;
}

static void MonitorGame(HANDLE process, DWORD pid, TailState *tails, int tailCount,
                        BOOL ownConsole)
{
    MonitorState state;
    ZeroMemory(&state, sizeof(state));
    state.pid = pid;
    DWORD startTick = GetTickCount();

    for (;;)
    {
        DWORD wait = WaitForSingleObject(process, 0);
        for (int i = 0; i < tailCount; ++i)
            TailPump(&tails[i]);

        DWORD now = GetTickCount();
        if (!state.haveWindow && now - startTick >= 500 &&
            now - state.lastWindowCheck >= 500)
        {
            state.lastWindowCheck = now;
            EnumWindows(FindGameWindow, (LPARAM)&state);
            if (state.haveWindow)
                ConsoleStatus(L"Ventana del juego detectada.");
        }
        if (state.haveWindow)
        {
            if (!IsWindow(state.hwnd))
            {
                state.haveWindow = FALSE;
                state.hwnd = NULL;
                if (state.hung)
                {
                    state.hung = FALSE;
                    ConsoleStatus(L"La ventana del juego se cerró.");
                }
            }
            else
            {
                BOOL hungNow = IsHungAppWindow(state.hwnd);
                if (hungNow != state.hung)
                {
                    state.hung = hungNow;
                    ConsoleStatus(hungNow ? L"El juego NO RESPONDE."
                                          : L"El juego vuelve a responder.");
                }
            }
        }

        if (wait != WAIT_TIMEOUT)
            break;
        Sleep(40);
    }

    // Dejar un margen para que Unity/el port terminen de volcar los logs.
    DWORD drainStart = GetTickCount();
    while (GetTickCount() - drainStart < 1200)
    {
        for (int i = 0; i < tailCount; ++i)
            TailPump(&tails[i]);
        Sleep(50);
    }
    for (int i = 0; i < tailCount; ++i)
        TailFlush(&tails[i]);

    DWORD code = 0;
    GetExitCodeProcess(process, &code);
    ConsoleStatus(L"El juego ha terminado (código %lu).", (unsigned long)code);

    if (ownConsole)
    {
        if (g_consoleIn != INVALID_HANDLE_VALUE)
            FlushConsoleInputBuffer(g_consoleIn);
        ConsoleStatus(L"Pulsa Enter para cerrar esta consola...");
        if (g_consoleIn != INVALID_HANDLE_VALUE)
        {
            wchar_t ch[4];
            DWORD read = 0;
            ReadConsoleW(g_consoleIn, ch, 1, &read, NULL);
        }
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show)
{
    (void)previous; (void)commandLine; (void)show;

    wchar_t exe[32768];
    DWORD n = GetModuleFileNameW(NULL, exe, (DWORD)(sizeof(exe) / sizeof(exe[0])));
    if (!n || n >= (DWORD)(sizeof(exe) / sizeof(exe[0])))
        return 1;
    wchar_t *slash = wcsrchr(exe, L'\\');
    if (!slash)
        return 1;
    *slash = 0; // exe == carpeta del lanzador

    // Conservar los argumentos originales (sin el nombre del ejecutable).
    const wchar_t *raw = GetCommandLineW();
    const wchar_t *p = raw;
    if (*p == L'"')
    {
        ++p;
        while (*p && *p != L'"') ++p;
        if (*p == L'"') ++p;
    }
    else
    {
        while (*p && *p != L' ' && *p != L'\t') ++p;
    }

    if (ShouldShowMenu(p))
    {
        if (!LacShowLauncherMenu(instance, exe))
            return 0;
    }

    // Capas Vulkan implícitas de terceros (OBS, RTSS, TikTok, etc.) fuera por
    // defecto: aparecían cargadas en todos los crashes de igvk64. Un valor
    // propio de VK_LOADER_LAYERS_DISABLE o LAC_KEEP_VK_LAYERS=1 tiene prioridad.
    if (!EnvIsTrue(L"LAC_KEEP_VK_LAYERS") && !EnvExists(L"VK_LOADER_LAYERS_DISABLE"))
        SetEnvironmentVariableW(L"VK_LOADER_LAYERS_DISABLE", L"~all~");

    wchar_t game[32768];
    if (swprintf(game, sizeof(game) / sizeof(game[0]), L"%ls\\LACGame.exe", exe) < 0)
        return 1;
    if (GetFileAttributesW(game) == INVALID_FILE_ATTRIBUTES)
    {
        MessageBoxW(NULL, L"No se encuentra LACGame.exe junto a LAC.exe.", L"Los Angeles Crimes",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    BOOL consoleMode = FALSE;
    wchar_t *filteredArgs = BuildFilteredArgs(p, &consoleMode);
    if (!filteredArgs)
        return 1;
    if (!consoleMode && LoadDevMode(exe))
        consoleMode = TRUE;
    const wchar_t *childArgs = consoleMode ? filteredArgs : p;
    static wchar_t gameArgs[4096];
    const GraphicsApi graphicsApi = LoadGraphicsApi(exe);
    const wchar_t *apiFlags = GraphicsApiArgs(graphicsApi);
    BOOL useVulkanSafe = (graphicsApi == GFX_VULKAN || graphicsApi == GFX_AUTO);
    const wchar_t *effectiveApiName = GraphicsApiName(graphicsApi);
    const int userGraphicsFlag = ScanUserGraphicsFlags(childArgs);
    if (userGraphicsFlag == 1)
    {
        apiFlags = L"";
        useVulkanSafe = TRUE;
        effectiveApiName = L"Vulkan (flag en argv)";
    }
    else if (userGraphicsFlag == 2)
    {
        apiFlags = L"";
        useVulkanSafe = FALSE;
        effectiveApiName = L"otro (flag en argv)";
    }

    // "gles" del lanzador = OpenGL ES 3.0 sobre Mesa local -> D3D12. Evita el
    // driver OpenGL/Vulkan de Intel; necesita los dos binarios junto a LAC.exe.
    if (userGraphicsFlag == 0 && graphicsApi == GFX_GLES)
    {
        wchar_t mesaGl[32768];
        wchar_t d3d12Core[32768];
        if (swprintf(mesaGl, sizeof(mesaGl) / sizeof(mesaGl[0]),
                     L"%ls\\opengl32.dll", exe) < 0 ||
            swprintf(d3d12Core, sizeof(d3d12Core) / sizeof(d3d12Core[0]),
                     L"%ls\\D3D12\\D3D12Core.dll", exe) < 0 ||
            GetFileAttributesW(mesaGl) == INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesW(d3d12Core) == INVALID_FILE_ATTRIBUTES)
        {
            MessageBoxW(NULL,
                        L"El modo GLES 3.0 (Mesa/D3D12) necesita opengl32.dll (Mesa) y "
                        L"D3D12\\D3D12Core.dll junto a LAC.exe.\n\n"
                        L"Restaura esos archivos de la carpeta del juego.",
                        L"Los Angeles Crimes", MB_OK | MB_ICONERROR);
            HeapFree(GetProcessHeap(), 0, filteredArgs);
            return 1;
        }
        if (!EnvExists(L"GALLIUM_DRIVER"))
            SetEnvironmentVariableW(L"GALLIUM_DRIVER", L"d3d12");
    }

    // El ICD Vulkan (renderer: auto/gpu/swiftshader) solo se configura cuando
    // la API efectiva puede usar Vulkan; así "swiftshader" no contamina GLES
    // ni un eventual fallback de D3D11/D3D12/GL Core a Vulkan.
    if (useVulkanSafe)
    {
        wchar_t icd[32768];
        if (swprintf(icd, sizeof(icd) / sizeof(icd[0]), L"%ls\\vk_swiftshader_icd.json", exe) < 0)
        {
            HeapFree(GetProcessHeap(), 0, filteredArgs);
            return 1;
        }
        const BOOL haveIcd = GetFileAttributesW(icd) != INVALID_FILE_ATTRIBUTES;
        const RendererMode renderer = LoadRendererMode(exe);

        if (renderer == RENDER_SWIFTSHADER)
        {
            if (!haveIcd)
            {
                MessageBoxW(NULL, L"No se encuentra vk_swiftshader_icd.json para el render por CPU.",
                            L"Los Angeles Crimes", MB_OK | MB_ICONERROR);
                HeapFree(GetProcessHeap(), 0, filteredArgs);
                return 1;
            }
            // VK_DRIVER_FILES sustituye la búsqueda de ICD del sistema y tiene
            // prioridad sobre VK_ADD_DRIVER_FILES: queda solo SwiftShader.
            SetEnvironmentVariableW(L"VK_ADD_DRIVER_FILES", NULL);
            SetEnvironmentVariableW(L"VK_ICD_FILENAMES", NULL);
            SetEnvironmentVariableW(L"VK_DRIVER_FILES", icd);
        }
        else if (renderer == RENDER_GPU)
        {
            // "gpu": no se añade SwiftShader; solo los ICD Vulkan del sistema.
        }
        else if (haveIcd)
        {
            wchar_t existing[32768];
            SetLastError(ERROR_SUCCESS);
            DWORD len = GetEnvironmentVariableW(L"VK_ADD_DRIVER_FILES", existing,
                                                (DWORD)(sizeof(existing) / sizeof(existing[0])));
            if (len == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND)
                SetEnvironmentVariableW(L"VK_ADD_DRIVER_FILES", icd);
            // Si el usuario ya define VK_ADD_DRIVER_FILES/VK_DRIVER_FILES, se respeta.
        }
    }

    BOOL ownConsole = FALSE;
    if (consoleMode && !SetupConsole(&ownConsole))
    {
        MessageBoxW(NULL, L"No se pudo abrir la consola; el juego se iniciará en modo normal.",
                    L"Los Angeles Crimes", MB_OK | MB_ICONWARNING);
        consoleMode = FALSE;
        childArgs = p;
    }
    LoadExtraGameArgs(exe, apiFlags, useVulkanSafe, gameArgs,
                      sizeof(gameArgs) / sizeof(gameArgs[0]));

    static wchar_t portLog[32768];
    static wchar_t portErr[32768];
    static wchar_t playerLog[32768];
    static TailState tails[3];
    BOOL havePlayerLog = FALSE;
    int tailCount = 0;
    if (consoleMode)
    {
        g_consoleVerbose = EnvIsTrue(L"LAC_CONSOLE_VERBOSE");
        SetEnvironmentVariableW(L"LAC_DEV_CONSOLE", L"1");

        if (swprintf(portLog, sizeof(portLog) / sizeof(portLog[0]),
                     L"%ls\\unityrecomp_recomp.log", exe) < 0)
            portLog[0] = 0;
        if (swprintf(portErr, sizeof(portErr) / sizeof(portErr[0]),
                     L"%ls\\unityrecomp_stderr.log", exe) < 0)
            portErr[0] = 0;
        // Logs del port de la ejecución anterior: borrarlos si se puede para
        // mostrar la ejecución nueva desde el principio (si están en uso, se
        // empieza desde el final del archivo actual).
        if (portLog[0])
            DeleteFileW(portLog);
        if (portErr[0])
            DeleteFileW(portErr);

        wchar_t profile[32768];
        DWORD plen = GetEnvironmentVariableW(L"USERPROFILE", profile,
                                             (DWORD)(sizeof(profile) / sizeof(profile[0])));
        if (plen > 0 && plen < (DWORD)(sizeof(profile) / sizeof(profile[0])) &&
            swprintf(playerLog, sizeof(playerLog) / sizeof(playerLog[0]),
                     L"%ls\\AppData\\LocalLow\\Unknown Vendor\\Unknown Unity Application\\Player.log",
                     profile) > 0)
            havePlayerLog = TRUE;

        if (havePlayerLog)
            TailInit(&tails[tailCount++], playerLog, L"unity", FALSE);
        if (portLog[0])
            TailInit(&tails[tailCount++], portLog, L"port", FALSE);
        if (portErr[0])
            TailInit(&tails[tailCount++], portErr, L"stderr", TRUE);

        ConsoleStatus(L"Los Angeles Crimes - modo desarrollador (-console)");
        ConsoleStatus(L"Renderizador gráfico solicitado: %ls", effectiveApiName);
        if (g_consoleVerbose)
            ConsoleStatus(L"Filtro de ruido desactivado (LAC_CONSOLE_VERBOSE=1).");
        else
            ConsoleStatus(L"Mostrando eventos útiles: chat, servidores, red, recursos y errores (logs completos en disco; usa LAC_CONSOLE_VERBOSE=1 para ver todo).");
        ConsoleStatus(L"Historial de chat: %ls\\userdata\\chat_history.log", exe);
        ConsoleStatus(L"Cerrar esta consola no cierra el juego; el juego sigue funcionando normal.");
    }

    size_t len = wcslen(game) + 2 + wcslen(childArgs) + wcslen(gameArgs) + 4;
    wchar_t *cmd = (wchar_t *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len * sizeof(wchar_t));
    if (!cmd)
    {
        HeapFree(GetProcessHeap(), 0, filteredArgs);
        return 1;
    }
    if (swprintf(cmd, len, L"\"%ls\"", game) < 0)
    {
        HeapFree(GetProcessHeap(), 0, cmd);
        HeapFree(GetProcessHeap(), 0, filteredArgs);
        return 1;
    }
    AppendArgText(cmd, len, childArgs);
    AppendArgText(cmd, len, gameArgs);
    if (consoleMode)
        ConsoleStatus(L"Línea de lanzamiento: %ls", cmd);

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));
    DWORD flags = consoleMode ? DETACHED_PROCESS : 0;
    BOOL ok = CreateProcessW(game, cmd, NULL, NULL, FALSE, flags, NULL, exe, &si, &pi);
    if (ok)
    {
        // Prioridad High (salvo LAC_NO_HIGH_PRIORITY=1): reduce caídas de FPS
        // cuando hay otros procesos en segundo plano (medido +1,6 fps en
        // GLES/Mesa-D3D12 en la Intel HD 620).
        if (!EnvIsTrue(L"LAC_NO_HIGH_PRIORITY"))
            SetPriorityClass(pi.hProcess, HIGH_PRIORITY_CLASS);
        if (consoleMode)
        {
            ConsoleStatus(L"Juego iniciado (PID %lu).", (unsigned long)pi.dwProcessId);
            MonitorGame(pi.hProcess, pi.dwProcessId, tails, tailCount, ownConsole);
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    else
    {
        DWORD err = GetLastError();
        wchar_t msg[256];
        swprintf(msg, sizeof(msg) / sizeof(msg[0]),
                 L"No se pudo iniciar LACGame.exe (error %lu).", (unsigned long)err);
        if (consoleMode)
            ConsoleStatus(L"%ls", msg);
        MessageBoxW(NULL, msg, L"Los Angeles Crimes", MB_OK | MB_ICONERROR);
    }
    HeapFree(GetProcessHeap(), 0, cmd);
    HeapFree(GetProcessHeap(), 0, filteredArgs);
    return ok ? 0 : 1;
}
