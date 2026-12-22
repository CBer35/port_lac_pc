// Lectura/escritura de PCSettings.json para el menú del lanzador.
#pragma once

#include <stddef.h>

#define LAC_ACTION_COUNT 21
#define LAC_MAX_BINDINGS 4
#define LAC_KEY_NAME_MAX 32

typedef struct
{
    char profile[32];
    char language[16];
    char renderer[32];
    char graphicsApi[32];
    char quality[16];
    int width;
    int height;
    int fullscreen;
    int devMode;
    int fpsLimit;
    double volume;
    double mouseSensitivity;
    int invertY;
    int actionCount[LAC_ACTION_COUNT];
    char actions[LAC_ACTION_COUNT][LAC_MAX_BINDINGS][LAC_KEY_NAME_MAX];
} LacConfig;

// Identificadores usados por pc_input.cpp en "actions" y etiquetas visibles.
extern const char *const LacActionIds[LAC_ACTION_COUNT];
extern const wchar_t *const LacActionLabels[LAC_ACTION_COUNT];

void LacConfigDefaults(LacConfig *cfg);
int LacConfigLoad(const wchar_t *path, LacConfig *cfg);
int LacConfigSave(const wchar_t *path, const LacConfig *cfg);
