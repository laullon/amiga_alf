/* Constant-space timing ledger. Bucket boundaries share the same timestamp,
 * so totals reconcile exactly, including nested scopes and uint32 rollover.
 * Quantization moves at most one tick between adjacent buckets; single short
 * calls can read zero. Accumulated ticks include interrupts and scheduler waits.
 */
#include "alf_profile.h"
struct alf_profile_report alf_metrics;
static uint32_t (*read_clock)(void);
static uint32_t started, previous;
static unsigned int current;

void alf_profile_begin(uint32_t (*clock)(void), uint32_t kind)
{
    unsigned int i;
    uint8_t *bytes = (uint8_t *)&alf_metrics;
    for (i = 0; i < sizeof(alf_metrics); i++) bytes[i] = 0;
    read_clock = clock;
    current = ALF_P_OTHER;
    started = previous = clock();
    alf_metrics.version = 2;
    alf_metrics.kind = kind; /* 0=startup, 1=last launch attempt */
    alf_metrics.running = 1;
}
unsigned int alf_profile_enter(unsigned int phase)
{
    unsigned int parent = current;
    if (alf_metrics.running && phase < ALF_P_COUNT) {
        uint32_t now = read_clock();
        alf_metrics.ticks[current] += now - previous;
        previous = now;
        current = phase;
    }
    return parent;
}
void alf_profile_leave(unsigned int parent) { (void)alf_profile_enter(parent); }
void alf_profile_end(void)
{
    if (alf_metrics.running) {
        (void)alf_profile_enter(ALF_P_OTHER);
        alf_metrics.total = previous - started;
        alf_metrics.running = 0;
    }
}
void alf_profile_request(uint32_t lba)
{
    alf_metrics.count[ALF_C_REQUESTS]++;
    if (alf_metrics.trace_used < ALF_PROFILE_TRACE)
        alf_metrics.lba[alf_metrics.trace_used++] = lba;
    else alf_metrics.trace_dropped++;
}
