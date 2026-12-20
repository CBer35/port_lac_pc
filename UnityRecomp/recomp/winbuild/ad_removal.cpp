// Ads removal (LAC): native overrides for every game/C# SDK method of the
// ad subsystem (AdManager, YodoAdsManager, TemplateNativeAd, Yodo1AdsTest and
// the Yodo1.MAS SDK helpers). The method list is in jogos/LAC/pc_hooks.json.
// The bodies become empty; value-returning methods return zero/null/false.

#include "recomp_ctx.h"

namespace recomp
{
    void ad_removal_void(Ctx& c)
    {
        (void)c;
    }

    void ad_removal_zero(Ctx& c)
    {
        c.x[0] = 0;
        c.v[0].u64[0] = 0;
        c.v[0].u64[1] = 0;
    }
}
