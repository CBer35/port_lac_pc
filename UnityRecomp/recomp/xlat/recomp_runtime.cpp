#include "recomp_ctx.h"
#include "recomp_bridge.h"
#include "recomp_log.h"
#include "elf_planned_link.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <unordered_map>
#include <unordered_set>

namespace recomp
{
    uint64_t g_imageBase = 0;
    uint64_t g_imageSize = 0;
    bool (*g_typedNativeCall)(Ctx& c, uint64_t target) = nullptr;

    namespace
    {
        std::unordered_map<uint64_t, Function>& ImportHandlers()
        {
            static std::unordered_map<uint64_t, Function> handlers;
            return handlers;
        }
    }

    void RegisterImport(uint64_t guestAddress, Function handler)
    {
        ImportHandlers()[guestAddress] = handler;
    }

    Function RegisteredImport(uint64_t guestAddress)
    {
        auto it = ImportHandlers().find(guestAddress);
        return it == ImportHandlers().end() ? nullptr : it->second;
    }

    namespace
    {
        Function Lookup(const FunctionEntry* table, size_t count, uint64_t guestAddress)
        {
            auto end = table + count;
            auto it = std::lower_bound(table, end, guestAddress,
                [](const FunctionEntry& e, uint64_t a) { return e.address < a; });
            return (it != end && it->address == guestAddress) ? it->function : nullptr;
        }
    }

    Function FindFunction(uint64_t guestAddress)
    {
        if (Function f = Lookup(kFunctionTable, kFunctionCount, guestAddress))
            return f;
        return Lookup(kExtraFunctionTable, kExtraFunctionCount, guestAddress);
    }

    void CallImport(Ctx& c, uint64_t guestAddress)
    {
        if (ElfExecution::TryImport(c, guestAddress))
            return;
        // A supplemental translation can provide the body of a function an
        // earlier batch still calls through its import slot.
        if (Function f = Lookup(kExtraFunctionTable, kExtraFunctionCount, guestAddress))
        {
            f(c);
            return;
        }

        auto it = ImportHandlers().find(guestAddress);
        if (it != ImportHandlers().end())
        {
            it->second(c);
            return;
        }

        if (Function f = FindFunction(guestAddress))
        {
            f(c);
            return;
        }

        fprintf(stderr, "recomp: call to unhandled import 0x%" PRIx64 "\n", guestAddress);
        abort();
    }

    // Implemented next to libil2cpp (it needs its headers): names the class of
    // the object in x0 and what the bad pointer points at.
    void DescribeBadCall(Ctx& c, uint64_t target);

    namespace
    {
        // Integer/pointer arguments only: x0-x7 go to RCX, RDX, R8, R9 and the
        // stack in order, which matches for every signature without floating
        // point parameters. The result comes back in RAX (x0).
        void CallNativeFallback(Ctx& c, uint64_t target)
        {
            if (g_typedNativeCall && g_typedNativeCall(c, target))
                return;
            // The checks below (first-call log, executable-memory check) run once per
            // target and thread: VirtualQuery on every call took ~60% of the main
            // thread in Free Fire's login screen (sample_profiler, reflection invokes).
            thread_local std::unordered_set<uint64_t> verified;
            if (verified.count(target))
            {
                SetGuestStackPointer(c.sp);
                using Fn = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
                c.x[0] = reinterpret_cast<Fn>(target)(c.x[0], c.x[1], c.x[2], c.x[3], c.x[4], c.x[5], c.x[6], c.x[7]);
                return;
            }
            static std::mutex lock;
            static std::unordered_set<uint64_t> seen;
            {
                std::lock_guard<std::mutex> guard(lock);
                if (seen.insert(target).second && getenv("GOSR_VERBOSE"))
                {
                    char module[MAX_PATH] = "?";
                    uint64_t base = 0;
#ifdef _WIN32
                    HMODULE m = nullptr;
                    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                           reinterpret_cast<LPCSTR>(target), &m))
                    {
                        GetModuleFileNameA(m, module, sizeof module);
                        base = reinterpret_cast<uint64_t>(m);
                    }
#endif
                    fprintf(stderr, "recomp: native call through a method pointer to %p = %s+0x%" PRIx64 " from guest 0x%" PRIx64 " (integer arguments)\n",
                            reinterpret_cast<void*>(target), module, target - base, c.x[30] - g_imageBase);
                    fflush(stderr);
                }
            }
#ifdef _WIN32
            MEMORY_BASIC_INFORMATION mbi{};
            if (!VirtualQuery(reinterpret_cast<void*>(target), &mbi, sizeof(mbi)) ||
                !(mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
            {
                DescribeBadCall(c, target);
                abort();
            }
#endif
            verified.insert(target);
            SetGuestStackPointer(c.sp);
            using Fn = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
            c.x[0] = reinterpret_cast<Fn>(target)(c.x[0], c.x[1], c.x[2], c.x[3], c.x[4], c.x[5], c.x[6], c.x[7]);
        }
    }

    namespace custom { bool TryUnityTlsNativeCall(Ctx& c, uint64_t target); }

    namespace
    {
        // Diagnostics: DUR_TRACE_UI=1 logs indirect calls into the UI layout
        // pipeline (delegate invocations and interface dispatch).
        const char* UiTraceName(uint64_t g)
        {
            switch (g)
            {
            case 0x2ad5bec: return "CanvasUpdateRegistry::PerformUpdate";
            case 0x2ce80e4: return "LayoutRebuilder::Rebuild";
            case 0x2ce8390: return "LayoutRebuilder::PerformLayoutCalculation";
            case 0x2ce8654: return "LayoutRebuilder::PerformLayoutControl";
            case 0x2ce4c54: return "LayoutGroup::CalculateLayoutInputHorizontal";
            case 0x2ce5d2c: return "HorizontalLayoutGroup::CalculateLayoutInputHorizontal";
            case 0x2ce5fec: return "HorizontalLayoutGroup::CalculateLayoutInputVertical";
            case 0x2ce5ff8: return "HorizontalLayoutGroup::SetLayoutHorizontal";
            case 0x2ce667c: return "HorizontalLayoutGroup::SetLayoutVertical";
            case 0x2ce5d4c: return "HorizontalOrVerticalLayoutGroup::CalcAlongAxis";
            case 0x2ce6004: return "HorizontalOrVerticalLayoutGroup::SetChildrenAlongAxis";
            case 0x2ce5000: return "LayoutGroup::SetLayoutInputForAxis";
            case 0x2ce5c64: return "LayoutGroup::SetChildAlongAxis";
            case 0x2ce7864: return "LayoutGroup::SetChildAlongAxisWithScale";
            case 0x2ce71e4: return "LayoutElement::CalculateLayoutInputVertical";
            case 0x2ce71e8: return "LayoutElement::CalculateLayoutInputHorizontal";
            case 0x2ce94c8: return "LayoutUtility::GetPreferredHeight";
            case 0x2ce9660: return "LayoutUtility::GetPreferredWidth";
            case 0x2ce99c8: return "LayoutUtility::GetLayoutProperty";
            case 0x2ce99dc: return "LayoutUtility::GetLayoutProperty2";
            case 0x2ce3da4: return "CanvasScaler::Canvas_preWillRenderCanvases";
            case 0x2ce3eec: return "CanvasScaler::Handle";
            case 0x2ce3ff0: return "CanvasScaler::HandleWorldCanvas";
            case 0x2ce4010: return "CanvasScaler::HandleConstantPixelSize";
            case 0x2ce4030: return "CanvasScaler::HandleScaleWithScreenSize";
            case 0x2ce4268: return "CanvasScaler::HandleConstantPhysicalSize";
            case 0x2cd8db0: return "Canvas/WillRenderCanvases::Invoke";
            default: return nullptr;
            }
        }

        void TraceUiCall(uint64_t hostAddress, Ctx& c)
        {
            static const bool on = getenv("DUR_TRACE_UI") != nullptr;
            if (!on || !g_imageBase || hostAddress < g_imageBase || hostAddress - g_imageBase >= g_imageSize)
                return;
            const char* name = UiTraceName(hostAddress - g_imageBase);
            if (!name)
                return;
            static std::mutex lock;
            static std::unordered_map<uint64_t, int> counts;
            std::lock_guard<std::mutex> guard(lock);
            int& n = counts[hostAddress - g_imageBase];
            if (n++ < 400)
                Log("ui: %s this=%llx x1=%llx x2=%llx x3=%llx", name,
                    (unsigned long long)c.x[0], (unsigned long long)c.x[1],
                    (unsigned long long)c.x[2], (unsigned long long)c.x[3]);
        }
    }

    void CallIndirect(Ctx& c, uint64_t hostAddress)
    {
        TraceUiCall(hostAddress, c);
        if (ElfTlsThread::TryResolve(c, hostAddress))
            return;
        if (ElfExecution::TryIndirect(c, hostAddress))
            return;
        // Pointers read from patched tables are entry thunks: call the
        // recompiled function directly instead of bouncing through native code.
        if (Function f = FunctionForThunk(hostAddress))
        {
            f(c);
            return;
        }

        uint64_t guest = hostAddress - g_imageBase;
        if (Function f = FindFunction(guest))
        {
            f(c);
            return;
        }

        // Host code outside the game image: method pointers IL2CPP sets to
        // native functions itself (engine icalls of extern methods without a
        // generated body), reached through invokers and delegates.
        if (g_imageSize && guest >= g_imageSize && !ImportHandlers().count(guest))
        {
            if (!custom::TryUnityTlsNativeCall(c, hostAddress))
                CallNativeFallback(c, hostAddress);
            return;
        }

        CallImport(c, guest);
    }

    void Trap(Ctx&, uint64_t guestAddress, uint32_t code)
    {
        fprintf(stderr, "recomp: trap %u at 0x%" PRIx64 "\n", code, guestAddress);
        abort();
    }

    void Unimplemented(Ctx&, uint64_t guestAddress, const char* instruction)
    {
        fprintf(stderr, "recomp: unimplemented instruction at 0x%" PRIx64 ": %s\n", guestAddress, instruction);
        abort();
    }
}
