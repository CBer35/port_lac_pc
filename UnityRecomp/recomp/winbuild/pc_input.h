#pragma once
#include <filesystem>

struct MethodInfo;

namespace recomp::pc
{
    struct Swipe
    {
        int phase;
        float x, y, dx, dy;
    };

    bool Enabled();
    bool NativeInput();
    bool NativeMouseBlocked();
    bool TouchAllowed();
    bool KeepGameResolution(int* width, int* height, int* mode);
    void* WrapNativeInputIcall(const char* name, void* original);
    const std::filesystem::path& Root();
    void Tick();
    bool GetSwipe(Swipe& swipe);
    float Tilt();
    void OnUpdate(const MethodInfo* method, void* object);
    void AfterUpdate();
    void* Icall(const char* name);
    void* PreferenceIcall(const char* name);
}
