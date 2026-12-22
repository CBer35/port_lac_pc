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
#define IDC_LANGUAGE 114
#define IDC_QUALITY 115
#define IDC_DEV_MODE 116

#define CLIENT_W 620
#define CLIENT_H 708

typedef enum { LANG_ES = 0, LANG_EN = 1, LANG_PT = 2, LANG_COUNT = 3 } UiLang;

#define KEY_NAME_COUNT 29

typedef struct
{
    const wchar_t *windowTitle;
    const wchar_t *groupGraphics;
    const wchar_t *labelLanguage;
    const wchar_t *labelApi;
    const wchar_t *apiHint;
    const wchar_t *labelRenderer;
    const wchar_t *labelQuality;
    const wchar_t *labelResolution;
    const wchar_t *resolutionHint;
    const wchar_t *fullscreen;
    const wchar_t *devMode;
    const wchar_t *labelFps;
    const wchar_t *fpsUnlimited;
    const wchar_t *presetCustom;
    const wchar_t *labelVolume;
    const wchar_t *volumeHint;
    const wchar_t *groupControls;
    const wchar_t *actionHeader;
    const wchar_t *btnChangeKey;
    const wchar_t *btnResetOne;
    const wchar_t *btnResetAll;
    const wchar_t *controlsHint;
    const wchar_t *labelSensitivity;
    const wchar_t *invertY;
    const wchar_t *statusReady;
    const wchar_t *btnPlay;
    const wchar_t *btnExit;
    const wchar_t *noKey;
    const wchar_t *msgAssignedConflict;
    const wchar_t *msgAssigned;
    const wchar_t *msgCaptureCancelled;
    const wchar_t *msgSelectAction;
    const wchar_t *msgPressKey;
    const wchar_t *msgUnsupportedKey;
    const wchar_t *msgResetOne;
    const wchar_t *msgResetAllConfirm;
    const wchar_t *msgResetAllTitle;
    const wchar_t *msgResetAllDone;
    const wchar_t *msgInvalidResolution;
    const wchar_t *msgInvalidSensitivity;
    const wchar_t *msgInvalidVolume;
    const wchar_t *msgSaveFailed;
    const wchar_t *msgApiGles;
    const wchar_t *msgApiVulkan;
    const wchar_t *msgApiNoShaders;
    const wchar_t *apiLabels[6];
    const wchar_t *rendererLabels[3];
    const wchar_t *qualityLabels[4];
    const wchar_t *actionLabels[LAC_ACTION_COUNT];
} LangStrings;

static const char *const kLangCodes[LANG_COUNT] = {"es", "en", "pt"};
static const wchar_t *const kLangNames[LANG_COUNT] = {L"Español", L"English", L"Português"};

static const LangStrings kStrings[LANG_COUNT] = {
    // ------------------------------------------------------------------ ES
    {
        .windowTitle = L"Los Angeles Crimes - Configuración",
        .groupGraphics = L"Gráficos",
        .labelLanguage = L"Idioma:",
        .labelApi = L"API gráfica:",
        .apiHint = L"GLES 3.0 (Mesa/D3D12): recomendada (estable).\nLas demás APIs son inestables/experimentales y tienen muchos crasheos.",
        .labelRenderer = L"Modo Vulkan (ICD):",
        .labelQuality = L"Calidad gráfica:",
        .labelResolution = L"Resolución:",
        .resolutionHint = L"ancho x alto",
        .fullscreen = L"Pantalla completa al iniciar",
        .devMode = L"Modo desarrollador (-console)",
        .labelFps = L"Límite de FPS:",
        .fpsUnlimited = L"Sin límite",
        .presetCustom = L"Personalizada",
        .labelVolume = L"Volumen:",
        .volumeHint = L"0.0 a 1.0",
        .groupControls = L"Controles",
        .actionHeader = L"Acción — tecla asignada",
        .btnChangeKey = L"Cambiar tecla...",
        .btnResetOne = L"Restablecer este control",
        .btnResetAll = L"Restablecer todos",
        .controlsHint = L"Selecciona una acción, pulsa «Cambiar tecla» y luego pulsa la nueva tecla o botón del ratón.\n\nEsc cancela el cambio.",
        .labelSensitivity = L"Sensibilidad (0.05 a 10):",
        .invertY = L"Invertir eje Y",
        .statusReady = L"Listo. Los cambios se guardan al pulsar Jugar.",
        .btnPlay = L"Jugar",
        .btnExit = L"Salir",
        .noKey = L"(sin tecla)",
        .msgAssignedConflict = L"%ls asignado a \"%ls\". Aviso: también está en \"%ls\".",
        .msgAssigned = L"%ls asignado a \"%ls\".",
        .msgCaptureCancelled = L"Cambio de tecla cancelado.",
        .msgSelectAction = L"Selecciona primero una acción de la lista.",
        .msgPressKey = L"Pulsa la nueva tecla o botón del ratón para \"%ls\" (Esc cancela)...",
        .msgUnsupportedKey = L"Tecla no compatible. Prueba otra tecla o botón (Esc cancela).",
        .msgResetOne = L"Control restablecido: %ls.",
        .msgResetAllConfirm = L"¿Restablecer todos los controles a los valores por defecto?",
        .msgResetAllTitle = L"Restablecer controles",
        .msgResetAllDone = L"Controles restablecidos a los valores por defecto.",
        .msgInvalidResolution = L"Resolución no válida.\n\nAncho: 640 a 7680 píxeles.\nAlto: 360 a 4320 píxeles.",
        .msgInvalidSensitivity = L"La sensibilidad del ratón debe estar entre 0.05 y 10.0.",
        .msgInvalidVolume = L"El volumen debe estar entre 0.0 y 1.0.",
        .msgSaveFailed = L"No se pudo guardar PCSettings.json.\nComprueba que la carpeta del juego no sea de solo lectura.",
        .msgApiGles = L"GLES 3.0 (Mesa/D3D12) es la opción recomendada; pulsa Jugar para iniciar.",
        .msgApiVulkan = L"Vulkan es inestable/experimental y puede crashear; el modo de ICD se elige en «Modo Vulkan (ICD)».",
        .msgApiNoShaders = L"Esta API es inestable/experimental y no trae shaders; usa GLES 3.0 (recomendada).",
        .apiLabels = {
            L"GLES 3.0 (Mesa/D3D12) — recomendada",
            L"Vulkan (GPU) — inestable, experimental",
            L"Direct3D 11 — inestable, experimental (sin shaders)",
            L"Direct3D 12 — inestable, experimental (sin shaders)",
            L"OpenGL Core — inestable, experimental (sin shaders)",
            L"Auto (boot.config) — inestable"
        },
        .rendererLabels = {
            L"Automático (GPU o CPU SwiftShader)",
            L"Solo GPU Vulkan",
            L"Solo CPU (SwiftShader)"
        },
        .qualityLabels = {
            L"Simple (recomendada — equilibrada)",
            L"Rápida (más FPS, luces simples)",
            L"Mínima (máx. FPS, sin sombras)",
            L"Original del juego (Good — más pesada)"
        },
        .actionLabels = {
            L"Avanzar", L"Retroceder", L"Izquierda", L"Derecha", L"Correr", L"Saltar", L"Agacharse",
            L"Disparar", L"Apuntar", L"Recargar", L"Interactuar", L"Vehículo (subir/bajar)",
            L"Cámara", L"Chat", L"Rueda de armas", L"Pausa", L"Bocina", L"Luces",
            L"Freno de mano", L"Pantalla completa", L"Cuerpo a cuerpo"
        }
    },
    // ------------------------------------------------------------------ EN
    {
        .windowTitle = L"Los Angeles Crimes - Settings",
        .groupGraphics = L"Graphics",
        .labelLanguage = L"Language:",
        .labelApi = L"Graphics API:",
        .apiHint = L"GLES 3.0 (Mesa/D3D12): recommended (stable).\nOther APIs are unstable/experimental and crash often.",
        .labelRenderer = L"Vulkan mode (ICD):",
        .labelQuality = L"Graphics quality:",
        .labelResolution = L"Resolution:",
        .resolutionHint = L"width x height",
        .fullscreen = L"Start in fullscreen",
        .devMode = L"Developer mode (-console)",
        .labelFps = L"FPS limit:",
        .fpsUnlimited = L"Unlimited",
        .presetCustom = L"Custom",
        .labelVolume = L"Volume:",
        .volumeHint = L"0.0 to 1.0",
        .groupControls = L"Controls",
        .actionHeader = L"Action — assigned key",
        .btnChangeKey = L"Change key...",
        .btnResetOne = L"Reset this control",
        .btnResetAll = L"Reset all",
        .controlsHint = L"Select an action, click \"Change key\" and then press the new key or mouse button.\n\nEsc cancels the change.",
        .labelSensitivity = L"Sensitivity (0.05 to 10):",
        .invertY = L"Invert Y axis",
        .statusReady = L"Ready. Changes are saved when you press Play.",
        .btnPlay = L"Play",
        .btnExit = L"Exit",
        .noKey = L"(no key)",
        .msgAssignedConflict = L"%ls assigned to \"%ls\". Warning: it is also bound to \"%ls\".",
        .msgAssigned = L"%ls assigned to \"%ls\".",
        .msgCaptureCancelled = L"Key change cancelled.",
        .msgSelectAction = L"Select an action from the list first.",
        .msgPressKey = L"Press the new key or mouse button for \"%ls\" (Esc cancels)...",
        .msgUnsupportedKey = L"Unsupported key. Try another key or button (Esc cancels).",
        .msgResetOne = L"Control reset: %ls.",
        .msgResetAllConfirm = L"Reset all controls to their default values?",
        .msgResetAllTitle = L"Reset controls",
        .msgResetAllDone = L"Controls reset to defaults.",
        .msgInvalidResolution = L"Invalid resolution.\n\nWidth: 640 to 7680 pixels.\nHeight: 360 to 4320 pixels.",
        .msgInvalidSensitivity = L"Mouse sensitivity must be between 0.05 and 10.0.",
        .msgInvalidVolume = L"Volume must be between 0.0 and 1.0.",
        .msgSaveFailed = L"Could not save PCSettings.json.\nCheck that the game folder is not read-only.",
        .msgApiGles = L"GLES 3.0 (Mesa/D3D12) is the recommended option; press Play to start.",
        .msgApiVulkan = L"Vulkan is unstable/experimental and may crash; choose the ICD mode in \"Vulkan mode (ICD)\".",
        .msgApiNoShaders = L"This API is unstable/experimental and has no shaders; use GLES 3.0 (recommended).",
        .apiLabels = {
            L"GLES 3.0 (Mesa/D3D12) — recommended",
            L"Vulkan (GPU) — unstable, experimental",
            L"Direct3D 11 — unstable, experimental (no shaders)",
            L"Direct3D 12 — unstable, experimental (no shaders)",
            L"OpenGL Core — unstable, experimental (no shaders)",
            L"Auto (boot.config) — unstable"
        },
        .rendererLabels = {
            L"Automatic (GPU or SwiftShader CPU)",
            L"Vulkan GPU only",
            L"CPU only (SwiftShader)"
        },
        .qualityLabels = {
            L"Simple (recommended — balanced)",
            L"Fast (more FPS, simple lighting)",
            L"Fastest (max FPS, no shadows)",
            L"Game original (Good — heaviest)"
        },
        .actionLabels = {
            L"Move forward", L"Move back", L"Left", L"Right", L"Sprint", L"Jump", L"Crouch",
            L"Fire", L"Aim", L"Reload", L"Interact", L"Vehicle (enter/exit)",
            L"Camera", L"Chat", L"Weapon wheel", L"Pause", L"Horn", L"Lights",
            L"Handbrake", L"Fullscreen", L"Melee"
        }
    },
    // ------------------------------------------------------------------ PT
    {
        .windowTitle = L"Los Angeles Crimes - Configurações",
        .groupGraphics = L"Gráficos",
        .labelLanguage = L"Idioma:",
        .labelApi = L"API gráfica:",
        .apiHint = L"GLES 3.0 (Mesa/D3D12): recomendada (estável).\nAs demais APIs são instáveis/experimentais e travam com frequência.",
        .labelRenderer = L"Modo Vulkan (ICD):",
        .labelQuality = L"Qualidade gráfica:",
        .labelResolution = L"Resolução:",
        .resolutionHint = L"largura x altura",
        .fullscreen = L"Iniciar em tela cheia",
        .devMode = L"Modo desenvolvedor (-console)",
        .labelFps = L"Limite de FPS:",
        .fpsUnlimited = L"Sem limite",
        .presetCustom = L"Personalizada",
        .labelVolume = L"Volume:",
        .volumeHint = L"0.0 a 1.0",
        .groupControls = L"Controles",
        .actionHeader = L"Ação — tecla atribuída",
        .btnChangeKey = L"Alterar tecla...",
        .btnResetOne = L"Redefinir este controle",
        .btnResetAll = L"Redefinir todos",
        .controlsHint = L"Selecione uma ação, clique em «Alterar tecla» e depois pressione a nova tecla ou botão do mouse.\n\nEsc cancela a alteração.",
        .labelSensitivity = L"Sensibilidade (0.05 a 10):",
        .invertY = L"Inverter eixo Y",
        .statusReady = L"Pronto. As alterações são salvas ao clicar em Jogar.",
        .btnPlay = L"Jogar",
        .btnExit = L"Sair",
        .noKey = L"(sem tecla)",
        .msgAssignedConflict = L"%ls atribuída a \"%ls\". Aviso: também está em \"%ls\".",
        .msgAssigned = L"%ls atribuída a \"%ls\".",
        .msgCaptureCancelled = L"Alteração de tecla cancelada.",
        .msgSelectAction = L"Selecione primeiro uma ação da lista.",
        .msgPressKey = L"Pressione a nova tecla ou botão do mouse para \"%ls\" (Esc cancela)...",
        .msgUnsupportedKey = L"Tecla não suportada. Tente outra tecla ou botão (Esc cancela).",
        .msgResetOne = L"Controle redefinido: %ls.",
        .msgResetAllConfirm = L"Redefinir todos os controles para os valores padrão?",
        .msgResetAllTitle = L"Redefinir controles",
        .msgResetAllDone = L"Controles redefinidos para os valores padrão.",
        .msgInvalidResolution = L"Resolução inválida.\n\nLargura: 640 a 7680 pixels.\nAltura: 360 a 4320 pixels.",
        .msgInvalidSensitivity = L"A sensibilidade do mouse deve estar entre 0.05 e 10.0.",
        .msgInvalidVolume = L"O volume deve estar entre 0.0 e 1.0.",
        .msgSaveFailed = L"Não foi possível salvar PCSettings.json.\nVerifique se a pasta do jogo não é somente leitura.",
        .msgApiGles = L"GLES 3.0 (Mesa/D3D12) é a opção recomendada; clique em Jogar para iniciar.",
        .msgApiVulkan = L"Vulkan é instável/experimental e pode travar; o modo ICD é escolhido em «Modo Vulkan (ICD)».",
        .msgApiNoShaders = L"Esta API é instável/experimental e não tem shaders; use GLES 3.0 (recomendada).",
        .apiLabels = {
            L"GLES 3.0 (Mesa/D3D12) — recomendada",
            L"Vulkan (GPU) — instável, experimental",
            L"Direct3D 11 — instável, experimental (sem shaders)",
            L"Direct3D 12 — instável, experimental (sem shaders)",
            L"OpenGL Core — instável, experimental (sem shaders)",
            L"Auto (boot.config) — instável"
        },
        .rendererLabels = {
            L"Automático (GPU ou CPU SwiftShader)",
            L"Somente GPU Vulkan",
            L"Somente CPU (SwiftShader)"
        },
        .qualityLabels = {
            L"Simples (recomendada — equilibrada)",
            L"Rápida (mais FPS, luzes simples)",
            L"Mínima (máx. FPS, sem sombras)",
            L"Original do jogo (Good — mais pesada)"
        },
        .actionLabels = {
            L"Avançar", L"Recuar", L"Esquerda", L"Direita", L"Correr", L"Pular", L"Agachar",
            L"Atirar", L"Mirar", L"Recarregar", L"Interagir", L"Veículo (entrar/sair)",
            L"Câmera", L"Chat", L"Roda de armas", L"Pausa", L"Buzina", L"Luzes",
            L"Freio de mão", L"Tela cheia", L"Corpo a corpo"
        }
    }
};

static const char *const kKeyIds[KEY_NAME_COUNT] = {
    "Space", "Escape", "Tab", "Enter", "Backspace", "Delete", "Insert", "Home", "End",
    "PgUp", "PgDn", "Up", "Down", "Left", "Right", "LeftShift", "RightShift", "Shift",
    "LeftCtrl", "RightCtrl", "Ctrl", "LeftAlt", "RightAlt", "Alt",
    "Mouse0", "Mouse1", "Mouse2", "Mouse3", "Mouse4"
};

static const wchar_t *const kKeyLabels[LANG_COUNT][KEY_NAME_COUNT] = {
    {
        L"Espacio", L"Esc", L"Tab", L"Intro", L"Retroceso", L"Supr", L"Insert",
        L"Inicio", L"Fin", L"RePág", L"AvPág", L"Flecha arriba", L"Flecha abajo",
        L"Flecha izq.", L"Flecha der.", L"Mayús izq.", L"Mayús der.", L"Mayús",
        L"Ctrl izq.", L"Ctrl der.", L"Ctrl", L"Alt izq.", L"Alt der.", L"Alt",
        L"Clic izq.", L"Clic der.", L"Clic central", L"Botón lateral 1", L"Botón lateral 2"
    },
    {
        L"Space", L"Esc", L"Tab", L"Enter", L"Backspace", L"Del", L"Ins",
        L"Home", L"End", L"PgUp", L"PgDn", L"Up arrow", L"Down arrow",
        L"Left arrow", L"Right arrow", L"Left Shift", L"Right Shift", L"Shift",
        L"Left Ctrl", L"Right Ctrl", L"Ctrl", L"Left Alt", L"Right Alt", L"Alt",
        L"Left click", L"Right click", L"Middle click", L"Side button 1", L"Side button 2"
    },
    {
        L"Espaço", L"Esc", L"Tab", L"Enter", L"Backspace", L"Del", L"Ins",
        L"Home", L"End", L"PgUp", L"PgDn", L"Seta para cima", L"Seta para baixo",
        L"Seta esq.", L"Seta dir.", L"Shift esq.", L"Shift dir.", L"Shift",
        L"Ctrl esq.", L"Ctrl dir.", L"Ctrl", L"Alt esq.", L"Alt dir.", L"Alt",
        L"Clique esq.", L"Clique dir.", L"Clique do meio", L"Botão lateral 1", L"Botão lateral 2"
    }
};

typedef struct
{
    HINSTANCE instance;
    HWND hwnd;
    HFONT font;
    wchar_t folder[32768];
    LacConfig cfg;
    int lang;
    HWND lblLanguage;
    HWND langCombo;
    HWND gfxGroup;
    HWND lblApi;
    HWND apiCombo;
    HWND apiHint;
    HWND lblRenderer;
    HWND rendererCombo;
    HWND lblQuality;
    HWND qualityCombo;
    HWND lblResolution;
    HWND presetCombo;
    HWND widthEdit;
    HWND heightEdit;
    HWND lblResolutionHint;
    HWND fullscreenCheck;
    HWND devModeCheck;
    HWND lblFps;
    HWND fpsCombo;
    HWND lblVolume;
    HWND volumeEdit;
    HWND lblVolumeHint;
    HWND controlsGroup;
    HWND lblActionHeader;
    HWND actionList;
    HWND btnChangeKey;
    HWND btnResetOne;
    HWND btnResetAll;
    HWND lblControlsHint;
    HWND lblSensitivity;
    HWND sensEdit;
    HWND invertCheck;
    HWND statusLabel;
    HWND playButton;
    HWND exitButton;
    int captureAction;
    int loading;
    int startGame;
} UiState;

static const char *const kApiValues[] = {"gles", "vulkan", "d3d11", "d3d12", "glcore", "auto"};
static const int kApiCount = (int)(sizeof(kApiValues) / sizeof(kApiValues[0]));

static const char *const kRendererValues[] = {"auto", "gpu", "swiftshader"};
static const int kRendererCount = (int)(sizeof(kRendererValues) / sizeof(kRendererValues[0]));

static const char *const kQualityValues[] = {"simple", "fast", "fastest", "original"};
static const int kQualityCount = (int)(sizeof(kQualityValues) / sizeof(kQualityValues[0]));

static const int kFpsValues[] = {30, 60, 90, 120, 144, 240, 0};
static const wchar_t *const kFpsNumericLabels[] = {L"30", L"60", L"90", L"120", L"144", L"240"};
static const int kFpsCount = (int)(sizeof(kFpsValues) / sizeof(kFpsValues[0]));

static const int kPresetW[] = {0, 800, 1024, 1280, 1366, 1600, 1920, 2560, 3840};
static const int kPresetH[] = {0, 600, 576, 720, 768, 900, 1080, 1440, 2160};
static const wchar_t *const kPresetLabels[] = {
    NULL, L"800 x 600", L"1024 x 576", L"1280 x 720",
    L"1366 x 768", L"1600 x 900", L"1920 x 1080", L"2560 x 1440",
    L"3840 x 2160"
};
static const int kPresetCount = (int)(sizeof(kPresetW) / sizeof(kPresetW[0]));

static const LangStrings *S(const UiState *ui)
{
    int lang = ui->lang;
    if (lang < 0 || lang >= LANG_COUNT)
        lang = LANG_ES;
    return &kStrings[lang];
}

static int LanguageFromCode(const char *code)
{
    for (int i = 0; i < LANG_COUNT; ++i)
    {
        if (code && _stricmp(code, kLangCodes[i]) == 0)
            return i;
    }
    return LANG_ES;
}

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

static const wchar_t *ActionLabel(const UiState *ui, int action)
{
    if (action < 0 || action >= LAC_ACTION_COUNT)
        return L"";
    return S(ui)->actionLabels[action];
}

static const wchar_t *KeyFriendly(const UiState *ui, const char *key, wchar_t *buf, int cap)
{
    for (int i = 0; i < KEY_NAME_COUNT; ++i)
    {
        if (_stricmp(key, kKeyIds[i]) == 0)
            return kKeyLabels[ui->lang][i];
    }
    AsciiToWide(key, buf, cap);
    return buf;
}

static void BuildActionLine(int action, const LacConfig *cfg, int lang, wchar_t *out, int cap)
{
    UiState tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.lang = lang;
    const LangStrings *s = S(&tmp);
    wchar_t line[300];
    swprintf(line, sizeof(line) / sizeof(line[0]), L"%ls: ", s->actionLabels[action]);
    int count = cfg->actionCount[action];
    if (count <= 0)
    {
        wcsncat(line, s->noKey, sizeof(line) / sizeof(line[0]) - wcslen(line) - 1);
    }
    else
    {
        for (int k = 0; k < count; ++k)
        {
            wchar_t kb[64];
            const wchar_t *friendly = KeyFriendly(&tmp, cfg->actions[action][k], kb,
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
        BuildActionLine(i, &ui->cfg, ui->lang, line, (int)(sizeof(line) / sizeof(line[0])));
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

static void RebuildApiCombo(UiState *ui, int sel)
{
    const LangStrings *s = S(ui);
    SendMessageW(ui->apiCombo, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < kApiCount; ++i)
        SendMessageW(ui->apiCombo, CB_ADDSTRING, 0, (LPARAM)s->apiLabels[i]);
    if (sel < 0 || sel >= kApiCount)
        sel = 0;
    SendMessageW(ui->apiCombo, CB_SETCURSEL, (WPARAM)sel, 0);
}

static void RebuildRendererCombo(UiState *ui, int sel)
{
    const LangStrings *s = S(ui);
    SendMessageW(ui->rendererCombo, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < kRendererCount; ++i)
        SendMessageW(ui->rendererCombo, CB_ADDSTRING, 0, (LPARAM)s->rendererLabels[i]);
    if (sel < 0 || sel >= kRendererCount)
        sel = 0;
    SendMessageW(ui->rendererCombo, CB_SETCURSEL, (WPARAM)sel, 0);
}

static void RebuildQualityCombo(UiState *ui, int sel)
{
    const LangStrings *s = S(ui);
    SendMessageW(ui->qualityCombo, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < kQualityCount; ++i)
        SendMessageW(ui->qualityCombo, CB_ADDSTRING, 0, (LPARAM)s->qualityLabels[i]);
    if (sel < 0 || sel >= kQualityCount)
        sel = 0;
    SendMessageW(ui->qualityCombo, CB_SETCURSEL, (WPARAM)sel, 0);
}

static void RebuildPresetCombo(UiState *ui, int sel)
{
    const LangStrings *s = S(ui);
    SendMessageW(ui->presetCombo, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < kPresetCount; ++i)
    {
        const wchar_t *label = (i == 0) ? s->presetCustom : kPresetLabels[i];
        SendMessageW(ui->presetCombo, CB_ADDSTRING, 0, (LPARAM)label);
    }
    if (sel < 0 || sel >= kPresetCount)
        sel = 0;
    SendMessageW(ui->presetCombo, CB_SETCURSEL, (WPARAM)sel, 0);
}

static void RebuildFpsCombo(UiState *ui, int selectedFps)
{
    const LangStrings *s = S(ui);
    SendMessageW(ui->fpsCombo, CB_RESETCONTENT, 0, 0);
    int sel = -1;
    for (int i = 0; i < kFpsCount; ++i)
    {
        const wchar_t *label = (i == kFpsCount - 1) ? s->fpsUnlimited : kFpsNumericLabels[i];
        int item = (int)SendMessageW(ui->fpsCombo, CB_ADDSTRING, 0, (LPARAM)label);
        SendMessageW(ui->fpsCombo, CB_SETITEMDATA, (WPARAM)item, (LPARAM)kFpsValues[i]);
        if (kFpsValues[i] == selectedFps)
            sel = item;
    }
    if (sel < 0 && selectedFps > 0)
    {
        wchar_t buf[32];
        swprintf(buf, sizeof(buf) / sizeof(buf[0]), L"%d", selectedFps);
        int item = (int)SendMessageW(ui->fpsCombo, CB_ADDSTRING, 0, (LPARAM)buf);
        SendMessageW(ui->fpsCombo, CB_SETITEMDATA, (WPARAM)item, (LPARAM)selectedFps);
        sel = item;
    }
    if (sel < 0)
        sel = 0;
    SendMessageW(ui->fpsCombo, CB_SETCURSEL, (WPARAM)sel, 0);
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

    const LangStrings *s = S(ui);
    wchar_t kbuf[64], status[360];
    const wchar_t *friendly = KeyFriendly(ui, keyName, kbuf, (int)(sizeof(kbuf) / sizeof(kbuf[0])));
    if (conflict >= 0)
    {
        swprintf(status, sizeof(status) / sizeof(status[0]), s->msgAssignedConflict,
                 friendly, ActionLabel(ui, idx), ActionLabel(ui, conflict));
    }
    else
    {
        swprintf(status, sizeof(status) / sizeof(status[0]), s->msgAssigned,
                 friendly, ActionLabel(ui, idx));
    }
    SetStatus(ui, status);
}

static void CancelCapture(UiState *ui)
{
    if (ui->captureAction < 0)
        return;
    ui->captureAction = -1;
    SetFocus(ui->actionList);
    SetStatus(ui, S(ui)->msgCaptureCancelled);
}

static void StartCapture(UiState *ui)
{
    int sel = (int)SendMessageW(ui->actionList, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= LAC_ACTION_COUNT)
    {
        SetStatus(ui, S(ui)->msgSelectAction);
        SetFocus(ui->actionList);
        return;
    }
    ui->captureAction = sel;
    SetFocus(ui->hwnd);
    wchar_t status[300];
    swprintf(status, sizeof(status) / sizeof(status[0]), S(ui)->msgPressKey,
             ActionLabel(ui, sel));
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
            SetStatus(ui, S(ui)->msgUnsupportedKey);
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
    const LangStrings *s = S(ui);
    int width = 0, height = 0;
    if (!ParseEditInt(ui->widthEdit, &width) || !ParseEditInt(ui->heightEdit, &height) ||
        width < 640 || width > 7680 || height < 360 || height > 4320)
    {
        MessageBoxW(ui->hwnd, s->msgInvalidResolution,
                    L"Los Angeles Crimes", MB_OK | MB_ICONWARNING);
        FocusControl(ParseEditInt(ui->widthEdit, &width) &&
                             width >= 640 && width <= 7680 ? ui->heightEdit : ui->widthEdit);
        return 0;
    }
    double sensitivity = 0, volume = 0;
    if (!ParseEditDouble(ui->sensEdit, &sensitivity) ||
        sensitivity < 0.05 || sensitivity > 10.0)
    {
        MessageBoxW(ui->hwnd, s->msgInvalidSensitivity,
                    L"Los Angeles Crimes", MB_OK | MB_ICONWARNING);
        FocusControl(ui->sensEdit);
        return 0;
    }
    if (!ParseEditDouble(ui->volumeEdit, &volume) || volume < 0.0 || volume > 1.0)
    {
        MessageBoxW(ui->hwnd, s->msgInvalidVolume,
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
    int qualSel = (int)SendMessageW(ui->qualityCombo, CB_GETCURSEL, 0, 0);
    if (qualSel < 0 || qualSel >= kQualityCount)
        qualSel = 0;
    int fps = (int)SendMessageW(ui->fpsCombo, CB_GETITEMDATA,
                               SendMessageW(ui->fpsCombo, CB_GETCURSEL, 0, 0), 0);
    if (fps == CB_ERR)
        fps = 60;
    int langSel = (int)SendMessageW(ui->langCombo, CB_GETCURSEL, 0, 0);
    if (langSel < 0 || langSel >= LANG_COUNT)
        langSel = ui->lang;

    CopyAscii(ui->cfg.profile, sizeof(ui->cfg.profile), "lac");
    CopyAscii(ui->cfg.language, sizeof(ui->cfg.language), kLangCodes[langSel]);
    CopyAscii(ui->cfg.graphicsApi, sizeof(ui->cfg.graphicsApi), kApiValues[apiSel]);
    CopyAscii(ui->cfg.renderer, sizeof(ui->cfg.renderer),
              ApiIndexUsesVulkan(apiSel) ? kRendererValues[rendSel] : "auto");
    CopyAscii(ui->cfg.quality, sizeof(ui->cfg.quality), kQualityValues[qualSel]);
    ui->cfg.width = width;
    ui->cfg.height = height;
    ui->cfg.fullscreen = SendMessageW(ui->fullscreenCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;
    ui->cfg.devMode = SendMessageW(ui->devModeCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;
    ui->cfg.fpsLimit = fps;
    ui->cfg.volume = volume;
    ui->cfg.mouseSensitivity = sensitivity;
    ui->cfg.invertY = SendMessageW(ui->invertCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;

    wchar_t path[32768];
    if (swprintf(path, sizeof(path) / sizeof(path[0]), L"%ls\\PCSettings.json", ui->folder) < 0)
        return 0;
    if (!LacConfigSave(path, &ui->cfg))
    {
        MessageBoxW(ui->hwnd, s->msgSaveFailed,
                    L"Los Angeles Crimes", MB_OK | MB_ICONERROR);
        return 0;
    }
    ui->startGame = 1;
    DestroyWindow(ui->hwnd);
    return 1;
}

static void CreateControls(UiState *ui)
{
    const LangStrings *s = S(ui);

    ui->lblLanguage = AddCtl(ui, L"STATIC", s->labelLanguage, SS_LEFT,
                             32, 17, 90, 18, 0);
    ui->langCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                           126, 13, 170, 200, IDC_LANGUAGE);
    for (int i = 0; i < LANG_COUNT; ++i)
        SendMessageW(ui->langCombo, CB_ADDSTRING, 0, (LPARAM)kLangNames[i]);
    SendMessageW(ui->langCombo, CB_SETCURSEL, (WPARAM)ui->lang, 0);

    ui->gfxGroup = AddCtl(ui, L"BUTTON", s->groupGraphics, BS_GROUPBOX, 16, 42, 588, 240, 0);
    ui->lblApi = AddCtl(ui, L"STATIC", s->labelApi, SS_LEFT, 32, 70, 110, 18, 0);
    ui->apiCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                          148, 66, 440, 200, IDC_GFX_API);
    RebuildApiCombo(ui, 0);
    ui->apiHint = AddCtl(ui, L"STATIC", s->apiHint, SS_LEFT | SS_NOPREFIX,
                         148, 90, 440, 32, 0);

    ui->lblRenderer = AddCtl(ui, L"STATIC", s->labelRenderer, SS_LEFT, 32, 128, 114, 18, 0);
    ui->rendererCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                               148, 124, 440, 200, IDC_RENDERER);
    RebuildRendererCombo(ui, 0);

    ui->lblQuality = AddCtl(ui, L"STATIC", s->labelQuality, SS_LEFT, 32, 160, 114, 18, 0);
    ui->qualityCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                              148, 156, 440, 200, IDC_QUALITY);
    RebuildQualityCombo(ui, 0);

    ui->lblResolution = AddCtl(ui, L"STATIC", s->labelResolution, SS_LEFT, 32, 192, 110, 18, 0);
    ui->presetCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                             148, 188, 150, 200, IDC_PRESET);
    RebuildPresetCombo(ui, 0);
    ui->widthEdit = AddCtl(ui, L"EDIT", L"", ES_LEFT | ES_NUMBER | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                           312, 188, 64, 24, IDC_WIDTH);
    AddCtl(ui, L"STATIC", L"x", SS_LEFT, 380, 192, 12, 18, 0);
    ui->heightEdit = AddCtl(ui, L"EDIT", L"", ES_LEFT | ES_NUMBER | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                            396, 188, 64, 24, IDC_HEIGHT);
    ui->lblResolutionHint = AddCtl(ui, L"STATIC", s->resolutionHint, SS_LEFT,
                                   468, 192, 120, 18, 0);
    SendMessageW(ui->widthEdit, EM_SETLIMITTEXT, 5, 0);
    SendMessageW(ui->heightEdit, EM_SETLIMITTEXT, 5, 0);

    ui->fullscreenCheck = AddCtl(ui, L"BUTTON", s->fullscreen,
                                 BS_AUTOCHECKBOX | WS_TABSTOP, 148, 220, 210, 20, IDC_FULLSCREEN);
    ui->devModeCheck = AddCtl(ui, L"BUTTON", s->devMode,
                              BS_AUTOCHECKBOX | WS_TABSTOP, 366, 220, 222, 20, IDC_DEV_MODE);

    ui->lblFps = AddCtl(ui, L"STATIC", s->labelFps, SS_LEFT, 32, 250, 110, 18, 0);
    ui->fpsCombo = AddCtl(ui, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                          148, 246, 100, 200, IDC_FPS);
    RebuildFpsCombo(ui, 60);
    ui->lblVolume = AddCtl(ui, L"STATIC", s->labelVolume, SS_LEFT, 270, 250, 70, 18, 0);
    ui->volumeEdit = AddCtl(ui, L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                            344, 246, 64, 24, IDC_VOLUME);
    SendMessageW(ui->volumeEdit, EM_SETLIMITTEXT, 8, 0);
    ui->lblVolumeHint = AddCtl(ui, L"STATIC", s->volumeHint, SS_LEFT, 416, 250, 120, 18, 0);

    ui->controlsGroup = AddCtl(ui, L"BUTTON", s->groupControls, BS_GROUPBOX, 16, 290, 588, 328, 0);
    ui->lblActionHeader = AddCtl(ui, L"STATIC", s->actionHeader, SS_LEFT, 32, 314, 300, 18, 0);
    ui->actionList = AddCtl(ui, L"LISTBOX", L"",
                            LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                            32, 336, 355, 226, IDC_ACTIONS);
    ui->btnChangeKey = AddCtl(ui, L"BUTTON", s->btnChangeKey, BS_PUSHBUTTON | WS_TABSTOP,
                              400, 336, 188, 30, IDC_CHANGE_KEY);
    ui->btnResetOne = AddCtl(ui, L"BUTTON", s->btnResetOne, BS_PUSHBUTTON | WS_TABSTOP,
                             400, 372, 188, 30, IDC_RESET_ONE);
    ui->btnResetAll = AddCtl(ui, L"BUTTON", s->btnResetAll, BS_PUSHBUTTON | WS_TABSTOP,
                             400, 408, 188, 30, IDC_RESET_ALL);
    ui->lblControlsHint = AddCtl(ui, L"STATIC", s->controlsHint, SS_LEFT,
                                 400, 448, 188, 120, 0);

    ui->lblSensitivity = AddCtl(ui, L"STATIC", s->labelSensitivity, SS_LEFT,
                                32, 580, 155, 18, 0);
    ui->sensEdit = AddCtl(ui, L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                          192, 576, 58, 24, IDC_SENS);
    SendMessageW(ui->sensEdit, EM_SETLIMITTEXT, 8, 0);
    ui->invertCheck = AddCtl(ui, L"BUTTON", s->invertY, BS_AUTOCHECKBOX | WS_TABSTOP,
                             264, 578, 150, 20, IDC_INVERT);

    ui->statusLabel = AddCtl(ui, L"STATIC", s->statusReady,
                             SS_LEFT | SS_NOPREFIX, 16, 626, 588, 22, 0);
    ui->playButton = AddCtl(ui, L"BUTTON", s->btnPlay, BS_DEFPUSHBUTTON | WS_TABSTOP,
                            408, 658, 92, 32, IDOK);
    ui->exitButton = AddCtl(ui, L"BUTTON", s->btnExit, BS_PUSHBUTTON | WS_TABSTOP,
                            512, 658, 92, 32, IDCANCEL);
}

static void ApplyLanguage(UiState *ui, int lang)
{
    if (lang < 0 || lang >= LANG_COUNT)
        lang = LANG_ES;

    int apiSel = (int)SendMessageW(ui->apiCombo, CB_GETCURSEL, 0, 0);
    int rendSel = (int)SendMessageW(ui->rendererCombo, CB_GETCURSEL, 0, 0);
    int qualSel = (int)SendMessageW(ui->qualityCombo, CB_GETCURSEL, 0, 0);
    int presetSel = (int)SendMessageW(ui->presetCombo, CB_GETCURSEL, 0, 0);
    int fpsSel = (int)SendMessageW(ui->fpsCombo, CB_GETCURSEL, 0, 0);
    int fpsVal = fpsSel >= 0
                     ? (int)SendMessageW(ui->fpsCombo, CB_GETITEMDATA, (WPARAM)fpsSel, 0)
                     : ui->cfg.fpsLimit;
    if (fpsVal == CB_ERR)
        fpsVal = ui->cfg.fpsLimit;
    int actionSel = (int)SendMessageW(ui->actionList, LB_GETCURSEL, 0, 0);

    ui->lang = lang;
    CopyAscii(ui->cfg.language, sizeof(ui->cfg.language), kLangCodes[lang]);
    const LangStrings *s = S(ui);

    SetWindowTextW(ui->hwnd, s->windowTitle);
    SetWindowTextW(ui->lblLanguage, s->labelLanguage);
    SendMessageW(ui->langCombo, CB_SETCURSEL, (WPARAM)lang, 0);
    SetWindowTextW(ui->gfxGroup, s->groupGraphics);
    SetWindowTextW(ui->lblApi, s->labelApi);
    SetWindowTextW(ui->apiHint, s->apiHint);
    SetWindowTextW(ui->lblRenderer, s->labelRenderer);
    SetWindowTextW(ui->lblQuality, s->labelQuality);
    SetWindowTextW(ui->lblResolution, s->labelResolution);
    SetWindowTextW(ui->lblResolutionHint, s->resolutionHint);
    SetWindowTextW(ui->fullscreenCheck, s->fullscreen);
    SetWindowTextW(ui->devModeCheck, s->devMode);
    SetWindowTextW(ui->lblFps, s->labelFps);
    SetWindowTextW(ui->lblVolume, s->labelVolume);
    SetWindowTextW(ui->lblVolumeHint, s->volumeHint);
    SetWindowTextW(ui->controlsGroup, s->groupControls);
    SetWindowTextW(ui->lblActionHeader, s->actionHeader);
    SetWindowTextW(ui->btnChangeKey, s->btnChangeKey);
    SetWindowTextW(ui->btnResetOne, s->btnResetOne);
    SetWindowTextW(ui->btnResetAll, s->btnResetAll);
    SetWindowTextW(ui->lblControlsHint, s->controlsHint);
    SetWindowTextW(ui->lblSensitivity, s->labelSensitivity);
    SetWindowTextW(ui->invertCheck, s->invertY);
    SetWindowTextW(ui->playButton, s->btnPlay);
    SetWindowTextW(ui->exitButton, s->btnExit);

    RebuildApiCombo(ui, apiSel);
    RebuildRendererCombo(ui, rendSel);
    RebuildQualityCombo(ui, qualSel);
    RebuildPresetCombo(ui, presetSel);
    RebuildFpsCombo(ui, fpsVal);
    RefreshActionList(ui, actionSel);
    SetStatus(ui, s->statusReady);
    UpdateRendererAvailability(ui);
}

static void LoadIntoControls(UiState *ui)
{
    ui->loading = 1;
    ui->lang = LanguageFromCode(ui->cfg.language);
    SendMessageW(ui->langCombo, CB_SETCURSEL, (WPARAM)ui->lang, 0);
    SendMessageW(ui->apiCombo, CB_SETCURSEL, 0, 0);
    ComboSelectValue(ui->apiCombo, ui->cfg.graphicsApi, kApiValues, kApiCount);
    SendMessageW(ui->rendererCombo, CB_SETCURSEL, 0, 0);
    ComboSelectValue(ui->rendererCombo, ui->cfg.renderer, kRendererValues, kRendererCount);
    SendMessageW(ui->qualityCombo, CB_SETCURSEL, 0, 0);
    ComboSelectValue(ui->qualityCombo, ui->cfg.quality, kQualityValues, kQualityCount);

    SetResolutionEdits(ui, ui->cfg.width, ui->cfg.height);
    SendMessageW(ui->fullscreenCheck, BM_SETCHECK,
                 ui->cfg.fullscreen ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(ui->devModeCheck, BM_SETCHECK,
                 ui->cfg.devMode ? BST_CHECKED : BST_UNCHECKED, 0);
    RebuildFpsCombo(ui, ui->cfg.fpsLimit);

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
    SetStatus(ui, S(ui)->statusReady);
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
        ui->lang = LanguageFromCode(ui->cfg.language);
        CreateControls(ui);
        LoadIntoControls(ui);
        SetWindowTextW(hwnd, S(ui)->windowTitle);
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
        if (id == IDC_LANGUAGE && code == CBN_SELCHANGE)
        {
            int sel = (int)SendMessageW(ui->langCombo, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && sel < LANG_COUNT && sel != ui->lang)
                ApplyLanguage(ui, sel);
            return 0;
        }
        if (id == IDC_GFX_API && code == CBN_SELCHANGE)
        {
            int sel = (int)SendMessageW(ui->apiCombo, CB_GETCURSEL, 0, 0);
            UpdateRendererAvailability(ui);
            const LangStrings *s = S(ui);
            if (sel >= 0 && sel < kApiCount && strcmp(kApiValues[sel], "gles") == 0)
                SetStatus(ui, s->msgApiGles);
            else if (!ApiIndexUsesVulkan(sel))
                SetStatus(ui, s->msgApiNoShaders);
            else
                SetStatus(ui, s->msgApiVulkan);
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
                SetStatus(ui, S(ui)->msgSelectAction);
                return 0;
            }
            LacConfig def;
            LacConfigDefaults(&def);
            ui->cfg.actionCount[sel] = def.actionCount[sel];
            for (int k = 0; k < def.actionCount[sel]; ++k)
                CopyAscii(ui->cfg.actions[sel][k], LAC_KEY_NAME_MAX, def.actions[sel][k]);
            RefreshActionList(ui, sel);
            wchar_t status[200];
            swprintf(status, sizeof(status) / sizeof(status[0]), S(ui)->msgResetOne,
                     ActionLabel(ui, sel));
            SetStatus(ui, status);
            return 0;
        }
        if (id == IDC_RESET_ALL && code == BN_CLICKED)
        {
            if (MessageBoxW(hwnd, S(ui)->msgResetAllConfirm, S(ui)->msgResetAllTitle,
                            MB_YESNO | MB_ICONQUESTION) == IDYES)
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
                SetStatus(ui, S(ui)->msgResetAllDone);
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
    ui.lang = LanguageFromCode(ui.cfg.language);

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
    HWND hwnd = CreateWindowExW(0, L"LacLauncherMenu", S(&ui)->windowTitle,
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
