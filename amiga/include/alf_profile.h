#ifndef ALF_PROFILE_H
#define ALF_PROFILE_H
#include <stdint.h>

/* Exclusive PAL VBlank ticks (20 ms nominal). The observer never borrows CIA
 * timers and never changes drive pacing. OTHER explicitly accounts for all
 * uninstrumented work. Each enter returns the parent bucket for leave.
 * Main-task use only; the ISR updates the clock, never these counters. */
enum alf_phase {
    ALF_P_OTHER, ALF_P_SPLASH, ALF_P_BOOT_READ, ALF_P_OWNER, ALF_P_MOTOR,
    ALF_P_SEEK_OUT, ALF_P_ENCODE, ALF_P_WRITE_DMA, ALF_P_ACK_WAIT,
    ALF_P_STATUS_DMA, ALF_P_STATUS_DECODE, ALF_P_DATA_DMA, ALF_P_DATA_DECODE,
    ALF_P_PARSE, ALF_P_SEEK_BACK, ALF_P_RESTORE, ALF_P_MODEL, ALF_P_DRAW,
    ALF_P_UNPACK, ALF_P_BLOCK_CRC, ALF_P_COUNT
};
enum alf_counter {
    ALF_C_MBR, ALF_C_BPB, ALF_C_ROOT, ALF_C_FAT, ALF_C_FILE,
    ALF_C_REQUESTS, ALF_C_SET_LBA, ALF_C_CACHE_HIT, ALF_C_CACHE_MISS,
    ALF_C_STATUS_CAPTURE, ALF_C_DATA_CAPTURE, ALF_C_DMA_TIMEOUT,
    ALF_C_ACK_RETRY, ALF_C_DECODE_FAIL, ALF_C_COMMANDS,
    ALF_C_STEPS_OUT, ALF_C_STEPS_BACK, ALF_C_BYTES, ALF_C_INPUT_BYTES, ALF_C_BLOCKS, ALF_C_COUNT
};
#define ALF_PROFILE_TRACE 128u
struct alf_profile_report {
    uint32_t version, kind, running, total, ticks[ALF_P_COUNT], count[ALF_C_COUNT];
    uint32_t trace_used, trace_dropped, lba[ALF_PROFILE_TRACE];
};
extern struct alf_profile_report alf_metrics;
void alf_profile_begin(uint32_t (*clock)(void), uint32_t kind);
unsigned int alf_profile_enter(unsigned int phase);
void alf_profile_leave(unsigned int parent);
void alf_profile_end(void);
void alf_profile_request(uint32_t lba);
#endif
