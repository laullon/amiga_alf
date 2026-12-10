#include "alf_profile.h"
#include <assert.h>
static uint32_t now;
static uint32_t clock_tick(void) { return now; }
int main(void)
{
    now = UINT32_MAX - 10;
    alf_profile_begin(clock_tick, 0);
    now += 5;
    unsigned int outer = alf_profile_enter(ALF_P_OWNER);
    now += 8;
    unsigned int inner = alf_profile_enter(ALF_P_DATA_DECODE);
    now += 9;
    alf_profile_leave(inner);
    now += 3;
    alf_profile_leave(outer);
    now += 7;
    for (unsigned int i = 0; i < ALF_PROFILE_TRACE + 50; i++) alf_profile_request(i);
    alf_profile_end();
    assert(alf_metrics.total == 32);
    assert(alf_metrics.ticks[ALF_P_OTHER] == 12);
    assert(alf_metrics.ticks[ALF_P_OWNER] == 11);
    assert(alf_metrics.ticks[ALF_P_DATA_DECODE] == 9);
    assert(alf_metrics.trace_used == ALF_PROFILE_TRACE && alf_metrics.trace_dropped == 50);
    assert(alf_metrics.count[ALF_C_REQUESTS] == ALF_PROFILE_TRACE + 50);
    assert(alf_metrics.lba[ALF_PROFILE_TRACE - 1] == ALF_PROFILE_TRACE - 1);
    now += 100;
    alf_profile_end();
    assert(alf_metrics.total == 32);
    alf_profile_begin(clock_tick, 1);
    assert(alf_metrics.kind == 1 && alf_metrics.trace_used == 0);
    now += 100;
    alf_profile_end();
    assert(alf_metrics.total == 100 && alf_metrics.ticks[ALF_P_OTHER] == 100);
    return 0;
}
