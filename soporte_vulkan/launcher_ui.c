// Menú gráfico sencillo del lanzador de Los Angeles Crimes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "launcher_config.h"
#include "launcher_ui.h"

#define IDC_GFX_API 100
#define IDC_RENDERER 101
#define IDC_PRESET 102
#define IDC_WIDTH 103
#define IDC_HEIGHT 104
#define IDC_FULLSCREEN 105
#define IDC_FPS 106
#define IDC_ACTIONS 107
#define IDC_CHANGE_KEY 108
#define IDC_RESET_ONE 109
#define IDC_RESET_ALL 110
#define IDC_SENS 111
#define IDC_INVERT 112
#define IDC_VOLUME 113

#define CLIENT_W 620
#define CLIENT_H 636

typedef struct
{
    HINSTANCE instance;
    HWND hwnd;
    HFONT font;
    wchar_t folder[32768];
    LacConfig cfg;
    HWND apiCombo;
    HWND rendererCombo;
    HWND presetCombo;
    HWND widthEdit;
    HWND heightEdit;
    HWND fullscreenCheck;
    HWND fpsCombo;
    HWND actionList;
    HWND sensEdit;
    HWND invertCheck;
    HWND volumeEdit;
    HWND statusLabel;
    HWND playButton;
    int captureAction;
    int loading;
    int startGame;
} UiState;

static const char *const kApiValues[] = {"vulkan", "gles", "d3d11", "d3d12", "glcore", "auto"};
static const wchar_t *const kApiLabels[] = {
    L"Vulkan (GPU; recomendado)",
    L"GLES 3.0 (Mesa/D3D12, experimental)",
    L"Direct3D 11 (experimental, sin shaders)",
    L"Direct3D 12 (experimental, sin shaders)",
    L"OpenGL Core (experimental, sin shaders)",
    L"Auto (boot.config)"
};
static const int kApiCount = (int)(sizeof(kApiValues) / sizeof(kApiValues[0]));

static const char *const kRendererValues[] = {"auto", "gpu", "swiftshader"};
static const wchar_t *const kRendererLabels[] = {
    L"Automático (GPU o CPU SwiftShader)",
    L"Solo GPU Vulkan",
    L"Solo CPU (SwiftShader)"
};
static const int kRendererCount = (int)(sizeof(kRendererValues) / sizeof(kRendererValues[0]));

// El modo de ICD Vulkan (renderer) solo aplica a Vulkan y Auto.
static int ApiIndexUsesVulkan(int apiSel)
{
    if (apiSel < 0 || apiSel >= kApiCount)
        return 0;
    return strcmp(kApiValues[apiSel], "vulkan") == 0 || strcmp(kApiValues[apiSel], "auto") == 0;
}

static void UpdateRendererAvailability(UiState *ui)
{
    int apiSel = (int)SendMessageW(ui->apiCombo, CB_GETCURSEL, 0, 0);
    BOOL usesVk = ApiIndexUsesVulkan(apiSel) ? TRUE : FALSE;
    EnableWindow(ui->rendererCombo, usesVk);
    if (!usesVk)
        SendMessageW(ui->rendererCombo, CB_SETCURSEL, 0, 0); // se guarda "auto"
}

static const int kFpsValues[] = {30, 60, 90, 120, 144, 240, 0};
static const wchar_t *const kFpsLabels[] = {L"30", L"60", L"90", L"120", L"144", L"240", L"Sin límite"};
static const int kFpsCount = (int)(sizeof(kFpsValues) / sizeof(kFpsValues[0]));

static const int kPresetW[] = {0, 800, 1024, 1280, 1366, 1600, 1920, 2560, 3840};
static const int kPresetH[] = {0, 600, 576, 720, 768, 900, 1080, 1440, 2160};
static const wchar_t *const kPresetLabels[] = {
    L"Personalizada", L"800 x 600", L"1024 x 576", L"1280 x 720",
    L"1366 x 768", L"1600 x 900", L"1920 x 1080", L"2560 x 1440",
    L"3840 x 2160"
};
static const int kPresetCount = (int)(sizeof(kPresetW) / sizeof(kPresetW[0]));

static void CopyAscii(char *dst, size_t cap, const char *src)
{
    if (!cap)
        return;
    if (!src)
        src = "";
    size_t n = strlen(src);
    if (n >= cap)
        n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

static void AsciiToWide(const char *src, wchar_t *dst, int cap)
{
    int n = 0;
    if (!src)
        src = "";
    while (*src && n + 1 < cap)
        dst[n++] = (wchar_t)(unsigned char)*src++;
    dst[n] = 0;
}

static HFONT CreateUiFont(void)
{
    HDC dc = GetDC(NULL);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96;
    if (dc)
        ReleaseDC(NULL, dc);
    int height = -MulDiv(9, dpi > 0 ? dpi : 96, 72);
    HFONT font = CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    if (!font)
        font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    return font;
}

static HWND AddCtl(UiState *ui, const wchar_t *cls, const wchar_t *text, DWORD style,
                   int x, int y, int w, int h, int id)
{
    HWND ctl = CreateWindowExW(0, cls, text, style | WS_CHILD | WS_VISIBLE,
                               x, y, w, h, ui->hwnd, (HMENU)(INT_PTR)id,
                               ui->instance, NULL);
    if (ctl && ui->font)
        SendMessageW(ctl, WM_SETFONT, (WPARAM)ui->font, TRUE);
    return ctl;
}

static void SetStatus(UiState *ui, const wchar_t *text)
{
    if (ui->statusLabel)
        SetWindowTextW(ui->statusLabel, text);
}

static const wchar_t *KeyFriendly(const char *key, wchar_t *buf, int cap)
{
    static const struct
    {
        const char *id;
        const wchar_t *label;
    } names[] = {
        {"Space", L"Espacio"}, {"Escape", L"Esc"}, {"Tab", L"Tab"},
        {"Enter", L"Intro"}, {"Backspace", L"Retroceso"}, {"Delete", L"Supr"},
        {"Insert", L"Insert"}, {"Home", L"Inicio"}, {"End", L"Fin"},
        {"PgUp", L"RePág"}, {"PgDn", L"AvPág"},
        {"Up", L"Flecha arriba"}, {"Down", L"Flecha abajo"},
        {"Left", L"Flecha izq."}, {"Right", L"Flecha der."},
        {"LeftShift", L"Mayús izq."}, {"RightShift", L"Mayús der."},
        {"Shift", L"Mayús"}, {"LeftCtrl", L"Ctrl izq."}, {"RightCtrl", L"Ctrl der."},
        {"Ctrl", L"Ctrl"}, {"LeftAlt", L"Alt izq."}, {"RightAlt", L"Alt der."},
        {"Alt", L"Alt"},
        {"Mouse0", L"Clic izq."}, {"Mouse1", L"Clic der."}, {"Mouse2", L"Clic central"},
        {"Mouse3", L"Botón lateral 1"}, {"Mouse4", L"Botón lateral 2"}
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        if (_stricmp(key, names[i].id) == 0)
            return names[i].label;
    }
    AsciiToWide(key, buf, cap);
    return buf;
}

static void BuildActionLine(int action, const LacConfig *cfg, wchar_t *out, int cap)
{
    wchar_t line[300];
    swprintf(line, sizeof(line) / sizeof(line[0]), L"%ls: ", LacActionLabels[action]);
    int count = cfg->actionCount[action];
    if (count <= 0)
    {
        wcsncat(line, L"(sin tecla)", sizeof(line) / sizeof(line[0]) - wcslen(line) - 1);
    }
    else
    {
        for (int k = 0; k < count; ++k)
        {
            wchar_t kb[64];
            const wchar_t *friendly = KeyFriendly(cfg->actions[action][k], kb,
                                                  (int)(sizeof(kb) / sizeof(kb[0])));
            if (k > 0)
                wcsncat(line, L" / ", sizeof(line) / sizeof(line[0]) - wcslen(line) - 1);
            wcsncat(line, friendly, sizeof(line) / sizeof(line[0]) - wcslen(line) - 1);
        }
    }
    wcsncpy(out, line, (size_t)cap - 1);
    out[cap - 1] = 0;
}

static void RefreshActionList(UiState *ui, int select)
{
    if (!ui->actionList)
        return;
    SendMessageW(ui->actionList, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < LAC_ACTION_COUNT; ++i)
    {
        wchar_t line[300];
        BuildActionLine(i, &ui->cfg, line, (int)(sizeof(line) / sizeof(line[0])));
        SendMessageW(ui->actionList, LB_ADDSTRING, 0, (LPARAM)line);
    }
    if (select >= 0 && select < LAC_ACTION_COUNT)
        SendMessageW(ui->actionList, LB_SETCURSEL, (WPARAM)select, 0);
}

static int ComboSelectValue(HWND combo, const char *value, const char *const *values, int count)
{
    for (int i = 0; i < count; ++i)
    {
        if (_stricmp(value, values[i]) == 0)
        {
            SendMessageW(combo, CB_SETCURSEL, (WPARAM)i, 0);
            return 1;
        }
    }
    return 0;
}

static int ParseEditInt(HWND edit, int *out)
{
    wchar_t buf[64];
    GetWindowTextW(edit, buf, (int)(sizeof(buf) / sizeof(buf[0])));
    wchar_t *end = NULL;
    long v = wcstol(buf, &end, 10);
    while (end && (*end == L' ' || *end == L'\t'))
        ++end;
    if (end == buf || (end && *end))
        return 0;
    *out = (int)v;
    return 1;
}

static int ParseEditDouble(HWND edit, double *out)
{
    wchar_t buf[64];
    GetWindowTextW(edit, buf, (int)(sizeof(buf) / sizeof(buf[0])));
    for (wchar_t *p = buf; *p; ++p)
        if (*p == L',')
            *p = L'.';
    wchar_t *end = NULL;
    double v = wcstod(buf, &end);
    while (end && (*end == L' ' || *end == L'\t'))
        ++end;
    if (end == buf || (end && *end))
        return 0;
    *out = v;
    return 1;
}

static void FormatEditDouble(double v, wchar_t *buf, int cap)
{
    swprintf(buf, (size_t)cap, L"%.4g", v);
}

static void UpdatePresetSelection(UiState *ui)
{
    if (ui->loading || !ui->presetCombo)
        return;
    int w = 0, h = 0;
    if (!ParseEditInt(ui->widthEdit, &w) || !ParseEditInt(ui->heightEdit, &h))
    {
        SendMessageW(ui->presetCombo, CB_SETCURSEL, 0, 0);
        return;
    }
    int idx = 0;
    for (int i = 1; i < kPresetCount; ++i)
    {
        if (w == kPresetW[i] && h == kPresetH[i])
        {
            idx = i;
            break;
        }
    }
    SendMessageW(ui->presetCombo, CB_SETCURSEL, (WPARAM)idx, 0);
}

static void SetResolutionEdits(UiState *ui, int w, int h)
{
    int old = ui->loading;
    ui->loading = 1;
    wchar_t buf[32];
    swprintf(buf, sizeof(buf) / sizeof(buf[0]), L"%d", w);
    SetWindowTextW(ui->widthEdit, buf);
    swprintf(buf, sizeof(buf) / sizeof(buf[0]), L"%d", h);
    SetWindowTextW(ui->heightEdit, buf);
    ui->loading = old;
    UpdatePresetSelection(ui);
}

static int VkToKeyName(UINT vk, UINT scan, int extended, char *out, size_t cap)
{
    if (vk == VK_SHIFT)
        vk = (scan == 0x36) ? VK_RSHIFT : VK_LSHIFT;
    else if (vk == VK_CONTROL)
        vk = extended ? VK_RCONTROL : VK_LCONTROL;
    else if (vk == VK_MENU)
        vk = extended ? VK_RMENU : VK_LMENU;

    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
    {
        if (cap < 2)
            return 0;
        out[0] = (char)vk;
        out[1] = 0;
        return 1;
    }
    const char *name = NULL;
    switch (vk)
    {
    case VK_SPACE: name = "Space"; break;
    case VK_ESCAPE: name = "Escape"; break;
    case VK_TAB: name = "Tab"; break;
    case VK_RETURN: name = "Enter"; break;
    case VK_BACK: name = "Backspace"; break;
    case VK_DELETE: name = "Delete"; break;
    case VK_INSERT: name = "Insert"; break;
    case VK_HOME: name = "Home"; break;
    case VK_END: name = "End"; break;
    case VK_PRIOR: name = "PgUp"; break;
    case VK_NEXT: name = "PgDn"; break;
    case VK_UP: name = "Up"; break;
    case VK_DOWN: name = "Down"; break;
    case VK_LEFT: name = "Left"; break;
    case VK_RIGHT: name = "Right"; break;
    case VK_LSHIFT: name = "LeftShift"; break;
    case VK_RSHIFT: name = "RightShift"; break;
    case VK_LCONTROL: name = "LeftCtrl"; break;
    case VK_RCONTROL: name = "RightCtrl"; break;
    case VK_LMENU: name = "LeftAlt"; break;
    case VK_RMENU: name = "RightAlt"; break;
    case VK_LBUTTON: name = "Mouse0"; break;
    case VK_RBUTTON: name = "Mouse1"; break;
    case VK_MBUTTON: name = "Mouse2"; break;
    case VK_XBUTTON1: name = "Mouse3"; break;
    case VK_XBUTTON2: name = "Mouse4"; break;
    default:
        if (vk >= VK_F1 && vk <= VK_F24)
        {
            snprintf(out, cap, "F%u", (unsigned)(vk - VK_F1 + 1));
            return 1;
        }
        break;
    }
    if (!name)
        return 0;
    CopyAscii(out, cap, name);
    return 1;
}

static void FocusControl(HWND ctl)
{
    if (!ctl)
        return;
    SetFocus(ctl);
    SendMessageW(ctl, EM_SETSEL, 0, -1);
}

static void AssignCapturedKey(UiState *ui, const char *keyName)
{
    int idx = ui->captureAction;
    if (idx < 0 || idx >= LAC_ACTION_COUNT)
        return;
    CopyAscii(ui->cfg.actions[idx][0], LAC_KEY_NAME_MAX, keyName);
    ui->cfg.actionCount[idx] = 1;
    ui->captureAction = -1;

    int conflict = -1;
    for (int i = 0; i < LAC_ACTION_COUNT && conflict < 0; ++i)
    {
        if (i == idx)
            continue;
        for (int k = 0; k < ui->cfg.actionCount[i]; ++k)
        {
            if (_stricmp(ui->cfg.actions[i][k], keyName) == 0)
            {
                conflict = i;
                break;
            }
        }
    }
    RefreshActionList(ui, idx);
    SetFocus(ui->actionList);

    wchar_t kbuf[64], status[360];
    const wchar_t *friendly = KeyFriendly(keyName, kbuf, (int)(sizeof(kbuf) / sizeof(kbuf[0])));
    if (conflict >= 0)
    {
        swprintf(status, sizeof(status) / sizeof(status[0]),
                 L"%ls asignado a \"%ls\". Aviso: también está en \"%ls\".",
                 friendly, LacActionLabels[idx], LacActionLabels[conflict]);
    }
    else
    {
        swprintf(status, sizeof(status) / sizeof(status[0]),
                 L"%ls asignado a \"%ls\".", friendly, LacActionLabels[idx]);
    }
    SetStatus(ui, status);
}

static void CancelCapture(UiState *ui)
{
    if (ui->captureAction < 0)
        return;
    ui->captureAction = -1;
    SetFocus(ui->actionList);
    SetStatus(ui, L"Cambio de tecla cancelado.");
}

static void StartCapture(UiState *ui)
{
    int sel = (int)SendMessageW(ui->actionList, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= LAC_ACTION_COUNT)
    {
        SetStatus(ui, L"Selecciona primero una acción de la lista.");
        SetFocus(ui->actionList);
        return;
    }
    ui->captureAction = sel;
    SetFocus(ui->hwnd);
    wchar_t status[300];
    swprintf(status, sizeof(status) / sizeof(status[0]),
             L"Pulsa la nueva tecla o botón del ratón para \"%ls\" (Esc cancela)...",
             LacActionLabels[sel]);
    SetStatus(ui, status);
}

static int HandleCapturedMessage(UiState *ui, const MSG *msg)
{
    if (ui->captureAction < 0)
        return 0;
    if (msg->message == WM_KEYDOWN || msg->message == WM_SYSKEYDOWN)
    {
        UINT vk = (UINT)msg->wParam;
        if (vk == VK_ESCAPE)
        {
            CancelCapture(ui);
            return 1;
        }
        UINT scan = (UINT)((msg->lParam >> 16) & 0xFF);
        int extended = (int)((msg->lParam >> 24) & 1);
        char name[32];
        if (VkToKeyName(vk, scan, extended, name, sizeof(name)))
            AssignCapturedKey(ui, name);
        else
            SetStatus(ui, L"Tecla no compatible. Prueba otra tecla o botón (Esc cancela).");
        return 1;
    }
    if (msg->message == WM_LBUTTONDOWN)
    {
        AssignCapturedKey(ui, "Mouse0");
        return 1;
    }
    if (msg->message == WM_RBUTTONDOWN)
    {
        AssignCapturedKey(ui, "Mouse1");
        return 1;
    }
    if (msg->message == WM_MBUTTONDOWN)
    {
        AssignCapturedKey(ui, "Mouse2");
        return 1;
    }
    if (msg->message == WM_XBUTTONDOWN)
    {
        AssignCapturedKey(ui, (HIWORD(msg->wParam) == XBUTTON1) ? "Mouse3" : "Mouse4");
        return 1;
    }
    if (msg->message == WM_KEYUP || msg->message == WM_SYSKEYUP ||
        msg->message == WM_SYSCHAR)
        return 1;
    return 0;
}

static int ValidateAndSave(UiState *ui)
{
    int width = 0, height = 0;
    if (!ParseEditInt(ui->widthEdit, &width) || !ParseEditInt(ui->heightEdit, &height) ||
        width < 640 || width > 7680 || height < 360 || height > 4320)
    {
        MessageBoxW(ui->hwnd,
                    L"Resolución no válida.\n\nAncho: 640 a 7680 píxeles.\nAlto: 360 a 4320 píxeles.",
                    L"Los Angeles Crimes", MB_OK | MB_ICONWARNING);
        FocusControl(ParseEditInt(ui->widthEdit, &width) &&
                             width >= 640 && width <= 7680 ? ui->heightEdit : ui->widthEdit);
        return 0;
    }
    double sensitivity = 0, volume = 0;
    if (!ParseEditDouble(ui->sensEdit, &sensitivity) ||
        sensitivity < 0.05 || sensitivity > 10.0)
    {
        MessageBoxW(ui->hwnd,
                    L"La sensibilidad del ratón debe estar entre 0.05 y 10.0.",
                    L"Los Angeles Crimes", MB_OK | MB_ICONWARNING);
        FocusControl(ui->sensEdit);
        return 0;
    }
    if (!ParseEditDouble(ui->volumeEdit, &volume) || volume < 0.0 || volume > 1.0)
    {
        MessageBoxW(ui->hwnd, L"El volumen debe estar entre 0.0 y 1.0.",
                    L"Los Angeles Crimes", MB_OK | MB_ICONWARNING);
        FocusControl(ui->volumeEdit);
        return 0;
    }

    int apiSel = (int)SendMessageW(ui->apiCombo, CB_GETCURSEL, 0, 0);
    if (apiSel < 0 || apiSel >= kApiCount)
        apiSel = 0;
    int rendSel = (int)SendMessageW(ui->rendererCombo, CB_GETCURSEL, 0, 0);
    if (rendSel < 0 || rendSel >= kRendererCount)
        rendSel = 0;
    int fps = (int)SendMessageW(ui->fpsCombo, CB_GETITEMDATA,
                               SendMessageW(ui->fpsCombo, CB_GETCURSEL, 0, 0), 0);
    if (fps == CB_ERR)
        fps = 60;

    CopyAscii(ui->cfg.profile, sizeof(ui->cfg.profile), "lac");
    CopyAscii(ui->cfg.graphicsApi, sizeof(ui->cfg.graphicsApi), kApiValues[apiSel]);
    CopyAscii(ui->cfg.renderer, sizeof(ui->cfg.renderer),
              ApiIndexUsesVulkan(apiSel) ? kRendererValues[rendSel] : "auto");
    ui->cfg.width = width;
    ui->cfg.height = height;
    ui->cfg.fullscreen = SendMessageW(ui->fullscreenCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;
    ui->cfg.fpsLimit = fps;
    ui->cfg.volume = volume;
    ui->cfg.mouseSensitivity = sensitivity;
    ui->cfg.invertY = SendMessageW(ui->invertCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;

    wchar_t path[32768];
    if (swprintf(path, sizeof(path) / sizeof(path[0]), L"%ls\\PCSettings.json", ui->folder) < 0)
        return 0;
    if (!LacConfigSave(path, &ui->cfg))
    {
        MessageBoxW(ui->hwnd,
                    L"No se pudo guardar PCSettings.json.\nComprueba que la carpeta del juego no sea de solo lectura.",
                    L"Los Angeles Crimes", MB_OK | MB_ICONERROR);
        return 0;
    }
    ui->startGame = 1;
    DestroyWindow(ui->hwnd);
    return 1;
}

static void CreateControls(UiState *ui)
{
    AddCtl(ui, L"BUTTON", L"Gráficos", BS_GROUPBOX, 16, 10, 588, 202, 0);
    AddCtl(ui, L"STATIC", L"API gráfica:", SS_LEFT, 32, 38, 110, 18, 0);
    ui->apiCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                          148, 34, 320, 200, IDC_GFX_API);
    for (int i = 0; i < kApiCount; ++i)
        SendMessageW(ui->apiCombo, CB_ADDSTRING, 0, (LPARAM)kApiLabels[i]);
    AddCtl(ui, L"STATIC",
           L"GLES = Mesa/D3D12 (experimental). D3D11/D3D12/GL Core no tienen shaders.",
           SS_LEFT, 148, 58, 430, 18, 0);

    AddCtl(ui, L"STATIC", L"Modo Vulkan (ICD):", SS_LEFT, 32, 86, 114, 18, 0);
    ui->rendererCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                               148, 82, 320, 200, IDC_RENDERER);
    for (int i = 0; i < kRendererCount; ++i)
        SendMessageW(ui->rendererCombo, CB_ADDSTRING, 0, (LPARAM)kRendererLabels[i]);

    AddCtl(ui, L"STATIC", L"Resolución:", SS_LEFT, 32, 122, 110, 18, 0);
    ui->presetCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                             148, 118, 150, 200, IDC_PRESET);
    for (int i = 0; i < kPresetCount; ++i)
        SendMessageW(ui->presetCombo, CB_ADDSTRING, 0, (LPARAM)kPresetLabels[i]);
    ui->widthEdit = AddCtl(ui, L"EDIT", L"", ES_LEFT | ES_NUMBER | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                           312, 118, 64, 24, IDC_WIDTH);
    AddCtl(ui, L"STATIC", L"x", SS_LEFT, 380, 122, 12, 18, 0);
    ui->heightEdit = AddCtl(ui, L"EDIT", L"", ES_LEFT | ES_NUMBER | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                            396, 118, 64, 24, IDC_HEIGHT);
    AddCtl(ui, L"STATIC", L"ancho x alto", SS_LEFT, 468, 122, 120, 18, 0);
    SendMessageW(ui->widthEdit, EM_SETLIMITTEXT, 5, 0);
    SendMessageW(ui->heightEdit, EM_SETLIMITTEXT, 5, 0);

    ui->fullscreenCheck = AddCtl(ui, L"BUTTON", L"Pantalla completa al iniciar",
                                 BS_AUTOCHECKBOX | WS_TABSTOP, 148, 152, 320, 20, IDC_FULLSCREEN);

    AddCtl(ui, L"STATIC", L"Límite de FPS:", SS_LEFT, 32, 184, 110, 18, 0);
    ui->fpsCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                          148, 180, 100, 200, IDC_FPS);
    for (int i = 0; i < kFpsCount; ++i)
    {
        int item = (int)SendMessageW(ui->fpsCombo, CB_ADDSTRING, 0, (LPARAM)kFpsLabels[i]);
        SendMessageW(ui->fpsCombo, CB_SETITEMDATA, (WPARAM)item, (LPARAM)kFpsValues[i]);
    }
    AddCtl(ui, L"STATIC", L"Volumen:", SS_LEFT, 270, 184, 70, 18, 0);
    ui->volumeEdit = AddCtl(ui, L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                            344, 180, 64, 24, IDC_VOLUME);
    SendMessageW(ui->volumeEdit, EM_SETLIMITTEXT, 8, 0);
    AddCtl(ui, L"STATIC", L"0.0 a 1.0", SS_LEFT, 416, 184, 120, 18, 0);

    AddCtl(ui, L"BUTTON", L"Controles", BS_GROUPBOX, 16, 220, 588, 328, 0);
    AddCtl(ui, L"STATIC", L"Acción — tecla asignada", SS_LEFT, 32, 244, 300, 18, 0);
    ui->actionList = AddCtl(ui, L"LISTBOX", L"",
                            LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                            32, 266, 355, 226, IDC_ACTIONS);
    AddCtl(ui, L"BUTTON", L"Cambiar tecla...", BS_PUSHBUTTON | WS_TABSTOP,
           400, 266, 188, 30, IDC_CHANGE_KEY);
    AddCtl(ui, L"BUTTON", L"Restablecer este control", BS_PUSHBUTTON | WS_TABSTOP,
           400, 302, 188, 30, IDC_RESET_ONE);
    AddCtl(ui, L"BUTTON", L"Restablecer todos", BS_PUSHBUTTON | WS_TABSTOP,
           400, 338, 188, 30, IDC_RESET_ALL);
    AddCtl(ui, L"STATIC",
           L"Selecciona una acción, pulsa «Cambiar tecla» y luego pulsa la nueva tecla o botón del ratón.\n\nEsc cancela el cambio.",
           SS_LEFT, 400, 378, 188, 120, 0);

    AddCtl(ui, L"STATIC", L"Sensibilidad (0.05 a 10):", SS_LEFT, 32, 510, 155, 18, 0);
    ui->sensEdit = AddCtl(ui, L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                          192, 506, 58, 24, IDC_SENS);
    SendMessageW(ui->sensEdit, EM_SETLIMITTEXT, 8, 0);
    ui->invertCheck = AddCtl(ui, L"BUTTON", L"Invertir eje Y", BS_AUTOCHECKBOX | WS_TABSTOP,
                             264, 508, 150, 20, IDC_INVERT);

    ui->statusLabel = AddCtl(ui, L"STATIC", L"Listo. Los cambios se guardan al pulsar Jugar.",
                             SS_LEFT | SS_NOPREFIX, 16, 558, 588, 22, 0);
    ui->playButton = AddCtl(ui, L"BUTTON", L"Jugar", BS_DEFPUSHBUTTON | WS_TABSTOP,
                            408, 590, 92, 32, IDOK);
    AddCtl(ui, L"BUTTON", L"Salir", BS_PUSHBUTTON | WS_TABSTOP,
           512, 590, 92, 32, IDCANCEL);
}

static void LoadIntoControls(UiState *ui)
{
    ui->loading = 1;
    SendMessageW(ui->apiCombo, CB_SETCURSEL, 0, 0);
    ComboSelectValue(ui->apiCombo, ui->cfg.graphicsApi, kApiValues, kApiCount);
    SendMessageW(ui->rendererCombo, CB_SETCURSEL, 0, 0);
    ComboSelectValue(ui->rendererCombo, ui->cfg.renderer, kRendererValues, kRendererCount);

    SetResolutionEdits(ui, ui->cfg.width, ui->cfg.height);
    SendMessageW(ui->fullscreenCheck, BM_SETCHECK,
                 ui->cfg.fullscreen ? BST_CHECKED : BST_UNCHECKED, 0);

    int fpsSel = 0;
    for (int i = 0; i < kFpsCount; ++i)
    {
        if (kFpsValues[i] == ui->cfg.fpsLimit)
        {
            fpsSel = i;
            break;
        }
    }
    int count = (int)SendMessageW(ui->fpsCombo, CB_GETCOUNT, 0, 0);
    if (fpsSel == 0 && kFpsValues[0] != ui->cfg.fpsLimit && ui->cfg.fpsLimit > 0)
    {
        wchar_t buf[32];
        swprintf(buf, sizeof(buf) / sizeof(buf[0]), L"%d", ui->cfg.fpsLimit);
        int item = (int)SendMessageW(ui->fpsCombo, CB_ADDSTRING, 0, (LPARAM)buf);
        SendMessageW(ui->fpsCombo, CB_SETITEMDATA, (WPARAM)item, (LPARAM)ui->cfg.fpsLimit);
        fpsSel = item;
    }
    else if (fpsSel == 0 && ui->cfg.fpsLimit == 0)
    {
        fpsSel = -1;
        for (int i = 0; i < count; ++i)
        {
            if ((int)SendMessageW(ui->fpsCombo, CB_GETITEMDATA, (WPARAM)i, 0) == 0)
            {
                fpsSel = i;
                break;
            }
        }
        if (fpsSel < 0)
            fpsSel = 0;
    }
    SendMessageW(ui->fpsCombo, CB_SETCURSEL, (WPARAM)fpsSel, 0);

    wchar_t buf[64];
    FormatEditDouble(ui->cfg.volume, buf, (int)(sizeof(buf) / sizeof(buf[0])));
    SetWindowTextW(ui->volumeEdit, buf);
    FormatEditDouble(ui->cfg.mouseSensitivity, buf, (int)(sizeof(buf) / sizeof(buf[0])));
    SetWindowTextW(ui->sensEdit, buf);
    SendMessageW(ui->invertCheck, BM_SETCHECK,
                 ui->cfg.invertY ? BST_CHECKED : BST_UNCHECKED, 0);
    RefreshActionList(ui, 0);
    UpdateRendererAvailability(ui);
    ui->loading = 0;
    UpdatePresetSelection(ui);
}

static LRESULT CALLBACK MenuWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    UiState *ui = (UiState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg)
    {
    case WM_CREATE:
    {
        ui = (UiState *)((CREATESTRUCTW *)lParam)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)ui);
        ui->hwnd = hwnd;
        ui->font = CreateUiFont();
        CreateControls(ui);
        LoadIntoControls(ui);
        SetFocus(ui->playButton);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    {
        HDC dc = (HDC)wParam;
        SetBkMode(dc, TRANSPARENT);
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    }
    case WM_COMMAND:
    {
        if (!ui)
            break;
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);
        if (id == IDOK)
        {
            ValidateAndSave(ui);
            return 0;
        }
        if (id == IDCANCEL)
        {
            DestroyWindow(hwnd);
            return 0;
        }
        if (id == IDC_GFX_API && code == CBN_SELCHANGE)
        {
            int sel = (int)SendMessageW(ui->apiCombo, CB_GETCURSEL, 0, 0);
            UpdateRendererAvailability(ui);
            if (sel == 1)
                SetStatus(ui, L"GLES 3.0 usa Mesa sobre D3D12 (experimental); pulsa Jugar para probarlo.");
            else if (!ApiIndexUsesVulkan(sel))
                SetStatus(ui, L"Esta API no trae shaders en el juego; usa Vulkan o GLES 3.0.");
            else
                SetStatus(ui, L"Vulkan usa la GPU; el modo de ICD se elige en «Modo Vulkan (ICD)».");
            return 0;
        }
        if (id == IDC_PRESET && code == CBN_SELCHANGE)
        {
            int sel = (int)SendMessageW(ui->presetCombo, CB_GETCURSEL, 0, 0);
            if (sel > 0 && sel < kPresetCount)
                SetResolutionEdits(ui, kPresetW[sel], kPresetH[sel]);
            return 0;
        }
        if ((id == IDC_WIDTH || id == IDC_HEIGHT) && code == EN_CHANGE)
        {
            UpdatePresetSelection(ui);
            return 0;
        }
        if (id == IDC_CHANGE_KEY && code == BN_CLICKED)
        {
            StartCapture(ui);
            return 0;
        }
        if (id == IDC_RESET_ONE && code == BN_CLICKED)
        {
            int sel = (int)SendMessageW(ui->actionList, LB_GETCURSEL, 0, 0);
            if (sel < 0 || sel >= LAC_ACTION_COUNT)
            {
                SetStatus(ui, L"Selecciona primero una acción de la lista.");
                return 0;
            }
            LacConfig def;
            LacConfigDefaults(&def);
            ui->cfg.actionCount[sel] = def.actionCount[sel];
            for (int k = 0; k < def.actionCount[sel]; ++k)
                CopyAscii(ui->cfg.actions[sel][k], LAC_KEY_NAME_MAX, def.actions[sel][k]);
            RefreshActionList(ui, sel);
            wchar_t status[200];
            swprintf(status, sizeof(status) / sizeof(status[0]),
                     L"Control restablecido: %ls.", LacActionLabels[sel]);
            SetStatus(ui, status);
            return 0;
        }
        if (id == IDC_RESET_ALL && code == BN_CLICKED)
        {
            if (MessageBoxW(hwnd, L"¿Restablecer todos los controles a los valores por defecto?",
                            L"Restablecer controles", MB_YESNO | MB_ICONQUESTION) == IDYES)
            {
                LacConfig def;
                LacConfigDefaults(&def);
                for (int i = 0; i < LAC_ACTION_COUNT; ++i)
                {
                    ui->cfg.actionCount[i] = def.actionCount[i];
                    for (int k = 0; k < def.actionCount[i]; ++k)
                        CopyAscii(ui->cfg.actions[i][k], LAC_KEY_NAME_MAX, def.actions[i][k]);
                }
                RefreshActionList(ui, 0);
                SetStatus(ui, L"Controles restablecidos a los valores por defecto.");
            }
            return 0;
        }
        if (id == IDC_ACTIONS && code == LBN_DBLCLK)
        {
            StartCapture(ui);
            return 0;
        }
        break;
    }
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE && ui && ui->captureAction >= 0)
            CancelCapture(ui);
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (ui && ui->font && ui->font != (HFONT)GetStockObject(DEFAULT_GUI_FONT))
            DeleteObject(ui->font);
        if (ui)
            ui->font = NULL;
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int LacShowLauncherMenu(HINSTANCE instance, const wchar_t *folder)
{
    UiState ui;
    memset(&ui, 0, sizeof(ui));
    ui.instance = instance;
    ui.captureAction = -1;
    wcsncpy(ui.folder, folder, sizeof(ui.folder) / sizeof(ui.folder[0]) - 1);
    ui.folder[sizeof(ui.folder) / sizeof(ui.folder[0]) - 1] = 0;

    wchar_t path[32768];
    if (swprintf(path, sizeof(path) / sizeof(path[0]), L"%ls\\PCSettings.json", folder) >= 0)
        LacConfigLoad(path, &ui.cfg);
    else
        LacConfigDefaults(&ui.cfg);

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MenuWndProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512)); // IDC_ARROW
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"LacLauncherMenu";
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return 0;

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc = {0, 0, CLIENT_W, CLIENT_H};
    AdjustWindowRectEx(&rc, style, FALSE, 0);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    HWND hwnd = CreateWindowExW(0, L"LacLauncherMenu", L"Los Angeles Crimes - Configuración",
                                style, x, y, w, h, NULL, NULL, instance, &ui);
    if (!hwnd)
        return 0;
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    if (ui.playButton)
        SetFocus(ui.playButton);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        if (ui.captureAction >= 0 && HandleCapturedMessage(&ui, &msg))
            continue;
        if (!IsDialogMessageW(hwnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return ui.startGame;
}
