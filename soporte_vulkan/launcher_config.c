// Configuración del lanzador: PCSettings.json (subconjunto que usa el port).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "launcher_config.h"

const char *const LacActionIds[LAC_ACTION_COUNT] = {
    "moveForward", "moveBack", "moveLeft", "moveRight", "sprint", "jump", "crouch",
    "fire", "aim", "reload", "interact", "vehicle", "camera", "chat", "weaponWheel",
    "pause", "horn", "lights", "handbrake", "fullscreen", "melee"
};

const wchar_t *const LacActionLabels[LAC_ACTION_COUNT] = {
    L"Avanzar", L"Retroceder", L"Izquierda", L"Derecha", L"Correr", L"Saltar", L"Agacharse",
    L"Disparar", L"Apuntar", L"Recargar", L"Interactuar", L"Vehículo (subir/bajar)",
    L"Cámara", L"Chat", L"Rueda de armas", L"Pausa", L"Bocina", L"Luces",
    L"Freno de mano", L"Pantalla completa", L"Cuerpo a cuerpo"
};

static const char *const kDefaultActions[LAC_ACTION_COUNT][2] = {
    {"W", NULL}, {"S", NULL}, {"A", NULL}, {"D", NULL}, {"LeftShift", NULL},
    {"Space", NULL}, {"C", "LeftCtrl"}, {"Mouse0", NULL}, {"Mouse1", NULL},
    {"R", NULL}, {"E", NULL}, {"F", NULL}, {"V", NULL}, {"T", NULL},
    {"Tab", NULL}, {"Escape", NULL}, {"G", NULL}, {"X", NULL}, {"Space", NULL},
    {"F11", NULL}, {"Q", NULL}
};

static void CopyText(char *dst, size_t cap, const char *src)
{
    if (cap == 0)
        return;
    if (!src)
        src = "";
    size_t n = strlen(src);
    if (n >= cap)
        n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

void LacConfigDefaults(LacConfig *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    CopyText(cfg->profile, sizeof(cfg->profile), "lac");
    CopyText(cfg->language, sizeof(cfg->language), "es");
    CopyText(cfg->renderer, sizeof(cfg->renderer), "auto");
    CopyText(cfg->graphicsApi, sizeof(cfg->graphicsApi), "gles");
    CopyText(cfg->quality, sizeof(cfg->quality), "simple");
    cfg->width = 1280;
    cfg->height = 720;
    cfg->fullscreen = 0;
    cfg->devMode = 0;
    cfg->fpsLimit = 60;
    cfg->volume = 1.0;
    cfg->mouseSensitivity = 1.0;
    cfg->invertY = 0;
    for (int i = 0; i < LAC_ACTION_COUNT; ++i)
    {
        int n = 0;
        for (int b = 0; b < 2 && kDefaultActions[i][b]; ++b)
            CopyText(cfg->actions[i][n++], LAC_KEY_NAME_MAX, kDefaultActions[i][b]);
        cfg->actionCount[i] = n;
    }
}

// ---------------------------------------------------------------------------
// Parser JSON mínimo (objetos/arrays/strings/números/bool) para PCSettings.json
// ---------------------------------------------------------------------------

static const char *SkipWs(const char *p, const char *end)
{
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
        ++p;
    return p;
}

static const char *SkipString(const char *p, const char *end)
{
    if (p >= end || *p != '"')
        return p;
    ++p;
    while (p < end)
    {
        if (*p == '\\' && p + 1 < end)
        {
            p += 2;
            continue;
        }
        if (*p == '"')
            return p + 1;
        ++p;
    }
    return end;
}

static const char *SkipValue(const char *p, const char *end)
{
    p = SkipWs(p, end);
    if (p >= end)
        return p;
    if (*p == '"')
        return SkipString(p, end);
    if (*p == '{' || *p == '[')
    {
        char open = *p;
        char close = (open == '{') ? '}' : ']';
        int depth = 0;
        while (p < end)
        {
            if (*p == '"')
            {
                p = SkipString(p, end);
                continue;
            }
            if (*p == open)
                ++depth;
            else if (*p == close)
            {
                --depth;
                if (depth == 0)
                    return p + 1;
            }
            ++p;
        }
        return end;
    }
    while (p < end && *p != ',' && *p != '}' && *p != ']' && *p != ' ' &&
           *p != '\t' && *p != '\r' && *p != '\n')
        ++p;
    return p;
}

// Busca una clave en el objeto [start, end) y devuelve el tramo de su valor.
static int FindKey(const char *start, const char *end, const char *key,
                   const char **valStart, const char **valEnd)
{
    const char *p = SkipWs(start, end);
    if (p >= end || *p != '{')
        return 0;
    ++p;
    const size_t keyLen = strlen(key);
    for (;;)
    {
        p = SkipWs(p, end);
        if (p >= end || *p == '}')
            return 0;
        if (*p != '"')
            return 0;
        const char *keyStart = p + 1;
        const char *keyEnd = SkipString(p, end);
        if (keyEnd <= p + 1 || keyEnd > end)
            return 0;
        size_t rawLen = (size_t)(keyEnd - keyStart - 1);
        int match = rawLen == keyLen && memcmp(keyStart, key, keyLen) == 0;
        p = SkipWs(keyEnd, end);
        if (p >= end || *p != ':')
            return 0;
        p = SkipWs(p + 1, end);
        const char *vStart = p;
        const char *vEnd = SkipValue(p, end);
        if (match)
        {
            if (valStart)
                *valStart = vStart;
            if (valEnd)
                *valEnd = vEnd;
            return 1;
        }
        p = SkipWs(vEnd, end);
        if (p < end && *p == ',')
            ++p;
    }
}

static int ParseString(const char *start, const char *end, char *out, size_t cap)
{
    const char *p = SkipWs(start, end);
    if (p >= end || *p != '"')
        return 0;
    ++p;
    size_t n = 0;
    while (p < end)
    {
        char c = *p++;
        if (c == '"')
        {
            if (cap)
                out[n < cap ? n : cap - 1] = 0;
            return 1;
        }
        if (c == '\\' && p < end)
        {
            char esc = *p++;
            switch (esc)
            {
            case '"': c = '"'; break;
            case '\\': c = '\\'; break;
            case '/': c = '/'; break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            case 't': c = '\t'; break;
            case 'u':
            {
                unsigned code = 0;
                for (int i = 0; i < 4 && p < end; ++i, ++p)
                {
                    char h = *p;
                    code <<= 4;
                    if (h >= '0' && h <= '9') code |= (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f') code |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') code |= (unsigned)(h - 'A' + 10);
                }
                c = (code > 0 && code < 0x80) ? (char)code : '?';
                break;
            }
            default: c = esc; break;
            }
        }
        if (n + 1 < cap)
            out[n++] = c;
    }
    if (cap)
        out[n < cap ? n : cap - 1] = 0;
    return 1;
}

static int ParseNumber(const char *start, const char *end, double *out)
{
    const char *p = SkipWs(start, end);
    if (p >= end)
        return 0;
    char buf[64];
    size_t n = 0;
    while (p < end && n + 1 < sizeof(buf))
    {
        char c = *p;
        if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' ||
            c == 'e' || c == 'E')
        {
            buf[n++] = c;
            ++p;
        }
        else
            break;
    }
    if (!n)
        return 0;
    buf[n] = 0;
    char *tail = NULL;
    double v = strtod(buf, &tail);
    if (!tail || tail == buf)
        return 0;
    *out = v;
    return 1;
}

static int ParseBool(const char *start, const char *end, int *out)
{
    const char *p = SkipWs(start, end);
    if (end - p >= 4 && memcmp(p, "true", 4) == 0)
    {
        *out = 1;
        return 1;
    }
    if (end - p >= 5 && memcmp(p, "false", 5) == 0)
    {
        *out = 0;
        return 1;
    }
    return 0;
}

static int ClampInt(double v, int lo, int hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return (int)v;
}

static double ClampDouble(double v, double lo, double hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

static int ReadConfigFile(const wchar_t *path, char **outBuf, size_t *outLen)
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
    *outBuf = buf;
    *outLen = read;
    return 1;
}

static int ParseBindings(const char *start, const char *end, char dst[LAC_MAX_BINDINGS][LAC_KEY_NAME_MAX])
{
    const char *p = SkipWs(start, end);
    if (p >= end || *p != '[')
        return 0;
    ++p;
    int count = 0;
    for (;;)
    {
        p = SkipWs(p, end);
        if (p >= end)
            break;
        if (*p == ']')
            break;
        if (*p != '"')
            return 0;
        char name[LAC_KEY_NAME_MAX];
        if (!ParseString(p, end, name, sizeof(name)))
            return 0;
        const char *after = SkipString(p, end);
        size_t len = strlen(name);
        while (len > 0 && (name[len - 1] == ' ' || name[len - 1] == '\t'))
            name[--len] = 0;
        if (len > 0 && count < LAC_MAX_BINDINGS)
            CopyText(dst[count++], LAC_KEY_NAME_MAX, name);
        p = SkipWs(after, end);
        if (p < end && *p == ',')
            ++p;
    }
    return count;
}

int LacConfigLoad(const wchar_t *path, LacConfig *cfg)
{
    LacConfigDefaults(cfg);
    char *buf = NULL;
    size_t len = 0;
    if (!ReadConfigFile(path, &buf, &len))
        return 0;
    const char *start = buf;
    const char *end = buf + len;
    const char *vs, *ve;
    char text[128];
    int b = 0;
    double num = 0;

    if (FindKey(start, end, "profile", &vs, &ve) && ParseString(vs, ve, text, sizeof(text)))
        CopyText(cfg->profile, sizeof(cfg->profile), text);
    if (FindKey(start, end, "language", &vs, &ve) && ParseString(vs, ve, text, sizeof(text)))
        CopyText(cfg->language, sizeof(cfg->language), text);
    if (FindKey(start, end, "renderer", &vs, &ve) && ParseString(vs, ve, text, sizeof(text)))
        CopyText(cfg->renderer, sizeof(cfg->renderer), text);
    if (FindKey(start, end, "graphicsApi", &vs, &ve) && ParseString(vs, ve, text, sizeof(text)))
        CopyText(cfg->graphicsApi, sizeof(cfg->graphicsApi), text);
    if (FindKey(start, end, "quality", &vs, &ve) && ParseString(vs, ve, text, sizeof(text)))
    {
        if (_stricmp(text, "original") == 0)
            CopyText(cfg->quality, sizeof(cfg->quality), "original");
        else if (_stricmp(text, "fastest") == 0)
            CopyText(cfg->quality, sizeof(cfg->quality), "fastest");
        else if (_stricmp(text, "fast") == 0)
            CopyText(cfg->quality, sizeof(cfg->quality), "fast");
        else
            CopyText(cfg->quality, sizeof(cfg->quality), "simple");
    }
    if (FindKey(start, end, "resolution", &vs, &ve))
    {
        const char *ns, *ne;
        if (FindKey(vs, ve, "width", &ns, &ne) && ParseNumber(ns, ne, &num))
            cfg->width = ClampInt(num, 640, 7680);
        if (FindKey(vs, ve, "height", &ns, &ne) && ParseNumber(ns, ne, &num))
            cfg->height = ClampInt(num, 360, 4320);
    }
    if (FindKey(start, end, "fullscreen", &vs, &ve) && ParseBool(vs, ve, &b))
        cfg->fullscreen = b;
    if (FindKey(start, end, "devMode", &vs, &ve) && ParseBool(vs, ve, &b))
        cfg->devMode = b;
    if (FindKey(start, end, "fpsLimit", &vs, &ve) && ParseNumber(vs, ve, &num))
        cfg->fpsLimit = ClampInt(num, 0, 1000);
    if (FindKey(start, end, "volume", &vs, &ve) && ParseNumber(vs, ve, &num))
        cfg->volume = ClampDouble(num, 0.0, 1.0);
    if (FindKey(start, end, "mouseSensitivity", &vs, &ve) && ParseNumber(vs, ve, &num))
        cfg->mouseSensitivity = ClampDouble(num, 0.05, 10.0);
    if (FindKey(start, end, "invertY", &vs, &ve) && ParseBool(vs, ve, &b))
        cfg->invertY = b;

    if (FindKey(start, end, "actions", &vs, &ve))
    {
        for (int i = 0; i < LAC_ACTION_COUNT; ++i)
        {
            const char *as, *ae;
            if (!FindKey(vs, ve, LacActionIds[i], &as, &ae))
                continue;
            char parsed[LAC_MAX_BINDINGS][LAC_KEY_NAME_MAX];
            memset(parsed, 0, sizeof(parsed));
            int n = ParseBindings(as, ae, parsed);
            if (n > 0)
            {
                memset(cfg->actions[i], 0, sizeof(cfg->actions[i]));
                for (int k = 0; k < n; ++k)
                    CopyText(cfg->actions[i][k], LAC_KEY_NAME_MAX, parsed[k]);
                cfg->actionCount[i] = n;
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, buf);
    return 1;
}

// ---------------------------------------------------------------------------
// Escritura atómica de PCSettings.json
// ---------------------------------------------------------------------------

typedef struct
{
    char *data;
    size_t len;
    size_t cap;
    int ok;
} JsonBuf;

static void BufAppend(JsonBuf *b, const char *text)
{
    if (!b->ok)
        return;
    size_t n = strlen(text);
    if (b->len + n + 1 > b->cap)
    {
        size_t cap = b->cap ? b->cap * 2 : 4096;
        while (cap < b->len + n + 1)
            cap *= 2;
        char *p = b->data
                     ? (char *)HeapReAlloc(GetProcessHeap(), 0, b->data, cap)
                     : (char *)HeapAlloc(GetProcessHeap(), 0, cap);
        if (!p)
        {
            b->ok = 0;
            return;
        }
        b->data = p;
        b->cap = cap;
    }
    memcpy(b->data + b->len, text, n);
    b->len += n;
    b->data[b->len] = 0;
}

static void BufAppendf(JsonBuf *b, const char *fmt, ...)
{
    char tmp[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, args);
    va_end(args);
    BufAppend(b, tmp);
}

static void BufAppendJsonString(JsonBuf *b, const char *text)
{
    BufAppend(b, "\"");
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p)
    {
        char esc[8];
        switch (*p)
        {
        case '"': BufAppend(b, "\\\""); break;
        case '\\': BufAppend(b, "\\\\"); break;
        case '\b': BufAppend(b, "\\b"); break;
        case '\f': BufAppend(b, "\\f"); break;
        case '\n': BufAppend(b, "\\n"); break;
        case '\r': BufAppend(b, "\\r"); break;
        case '\t': BufAppend(b, "\\t"); break;
        default:
            if (*p < 0x20)
            {
                snprintf(esc, sizeof(esc), "\\u%04x", *p);
                BufAppend(b, esc);
            }
            else
            {
                esc[0] = (char)*p;
                esc[1] = 0;
                BufAppend(b, esc);
            }
            break;
        }
    }
    BufAppend(b, "\"");
}

static void FormatNumber(double v, char *out, size_t cap)
{
    snprintf(out, cap, "%.4g", v);
}

int LacConfigSave(const wchar_t *path, const LacConfig *cfg)
{
    JsonBuf b;
    memset(&b, 0, sizeof(b));
    b.ok = 1;
    BufAppend(&b, "{\n");
    BufAppend(&b, "  \"profile\": ");
    BufAppendJsonString(&b, cfg->profile[0] ? cfg->profile : "lac");
    BufAppend(&b, ",\n  \"language\": ");
    BufAppendJsonString(&b, cfg->language[0] ? cfg->language : "es");
    BufAppend(&b, ",\n  \"renderer\": ");
    BufAppendJsonString(&b, cfg->renderer[0] ? cfg->renderer : "auto");
    BufAppend(&b, ",\n  \"graphicsApi\": ");
    BufAppendJsonString(&b, cfg->graphicsApi[0] ? cfg->graphicsApi : "gles");
    BufAppend(&b, ",\n  \"quality\": ");
    BufAppendJsonString(&b, cfg->quality[0] ? cfg->quality : "simple");
    BufAppendf(&b, ",\n  \"resolution\": {\n    \"width\": %d,\n    \"height\": %d\n  },\n",
               cfg->width, cfg->height);
    BufAppendf(&b, "  \"fullscreen\": %s,\n", cfg->fullscreen ? "true" : "false");
    BufAppendf(&b, "  \"devMode\": %s,\n", cfg->devMode ? "true" : "false");
    BufAppendf(&b, "  \"fpsLimit\": %d,\n", cfg->fpsLimit);
    char num[64];
    FormatNumber(cfg->volume, num, sizeof(num));
    BufAppendf(&b, "  \"volume\": %s,\n", num);
    FormatNumber(cfg->mouseSensitivity, num, sizeof(num));
    BufAppendf(&b, "  \"mouseSensitivity\": %s,\n", num);
    BufAppendf(&b, "  \"invertY\": %s,\n", cfg->invertY ? "true" : "false");
    BufAppend(&b, "  \"actions\": {\n");
    for (int i = 0; i < LAC_ACTION_COUNT; ++i)
    {
        BufAppendf(&b, "    \"%s\": [", LacActionIds[i]);
        int count = cfg->actionCount[i];
        if (count < 0)
            count = 0;
        if (count > LAC_MAX_BINDINGS)
            count = LAC_MAX_BINDINGS;
        for (int k = 0; k < count; ++k)
        {
            if (k)
                BufAppend(&b, ", ");
            BufAppendJsonString(&b, cfg->actions[i][k]);
        }
        BufAppend(&b, "]");
        BufAppend(&b, (i + 1 < LAC_ACTION_COUNT) ? ",\n" : "\n");
    }
    BufAppend(&b, "  }\n}\n");
    if (!b.ok || !b.data)
        return 0;

    size_t pathLen = wcslen(path);
    wchar_t *tmpPath = (wchar_t *)HeapAlloc(GetProcessHeap(), 0,
                                            (pathLen + 8) * sizeof(wchar_t));
    if (!tmpPath)
    {
        HeapFree(GetProcessHeap(), 0, b.data);
        return 0;
    }
    wcscpy(tmpPath, path);
    wcscat(tmpPath, L".tmp");

    HANDLE file = CreateFileW(tmpPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    int ok = 0;
    if (file != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        BOOL wrote = WriteFile(file, b.data, (DWORD)b.len, &written, NULL);
        if (wrote && written == b.len)
        {
            FlushFileBuffers(file);
            ok = 1;
        }
        CloseHandle(file);
        if (ok)
        {
            if (!MoveFileExW(tmpPath, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                ok = 0;
        }
        if (!ok)
            DeleteFileW(tmpPath);
    }
    HeapFree(GetProcessHeap(), 0, tmpPath);
    HeapFree(GetProcessHeap(), 0, b.data);
    return ok;
}
