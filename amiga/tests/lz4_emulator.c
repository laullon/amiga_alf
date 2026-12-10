/* Native differential bounds/overlap/ABI tests. Corpus is host-generated,
 * with independent zlib CRCs; no game data is part of these vectors. */
#include "alf_packed.h"
#include "alf_adf.h"
#include <exec/memory.h>
#include <proto/exec.h>
#include "alf_lz4_fixture.inc"
int alf_lz4_reference_decode(const uint8_t *,uint32_t,uint8_t *,uint32_t);
void alf_packed_copy_68000(const uint8_t *,uint8_t *,uint32_t);
uint32_t alf_packed_crc32_68000(const uint8_t *,uint32_t);
int alf_mfm_abi_check(void (*)(void),uint32_t,uint32_t,uint32_t,uint32_t);
#define CHECK(x) do { if (!(x)) { failure=__LINE__; goto done; } } while (0)
int alf_lz4_smoke(void)
{
    int failure=0;
    const unsigned int space=ALF_PACK_BLOCK+4;
    uint8_t *memory=AllocMem(2*space+ALF_PACK_INPUT+4,MEMF_PUBLIC);
    if(!memory)return __LINE__;
    uint8_t *before=memory,*after=memory+space,*input=memory+2*space;
    for(unsigned int c=0;c<sizeof(lz4_cases)/sizeof(lz4_cases[0]);c++) {
        uint32_t packed=lz4_cases[c][1],raw=lz4_cases[c][2];
        for(unsigned int odd=0;odd<4;odd++) {
            uint8_t *src=input+1+(odd&1),*a=before+1+((odd>>1)&1),*b=after+1+((odd>>1)&1);
            for(unsigned int i=0;i<packed;i++)src[i]=lz4_fixture[lz4_cases[c][0]+i];
            a[-1]=b[-1]=0xa5;a[raw]=b[raw]=0x5a;
            CHECK(alf_lz4_reference_decode(src,packed,a,raw)==0);
            CHECK(alf_lz4_decode(src,packed,b,raw)==0);
            for(unsigned int i=0;i<raw;i++)CHECK(a[i]==b[i]);
            CHECK(a[-1]==0xa5&&b[-1]==0xa5&&a[raw]==0x5a&&b[raw]==0x5a);
            CHECK(alf_packed_crc32_68000(b,raw)==lz4_cases[c][3]);
            CHECK(alf_adf_crc(b,raw)==lz4_cases[c][3]);
        }
    }
    /* Mutate the offset/extension-rich repeated-byte block and truncate it. */
    uint32_t packed=lz4_cases[4][1],raw=lz4_cases[4][2];
    for(unsigned int trial=0;trial<96;trial++) {
        for(unsigned int i=0;i<packed;i++)input[i]=lz4_fixture[lz4_cases[4][0]+i];
        input[trial%packed]^=(uint8_t)(trial+1);
        uint32_t take=trial&1?packed:trial%packed;
        before[raw+1]=after[raw+1]=0x5a;before[0]=after[0]=0xa5;
        int a=alf_lz4_reference_decode(input,take,before+1,raw),b=alf_lz4_decode(input,take,after+1,raw);
        CHECK(a==b);
        if(!a)for(unsigned int i=0;i<raw;i++)CHECK(before[i+1]==after[i+1]);
        CHECK(before[0]==0xa5&&after[0]==0xa5&&before[raw+1]==0x5a&&after[raw+1]==0x5a);
    }
    static const uint8_t good[]={0x50,'A','B','C','D','E'},bad[]={0,0,0};
    CHECK(alf_mfm_abi_check((void (*)(void))alf_lz4_decode,(uint32_t)good,6,(uint32_t)after,5)==0);
    CHECK(alf_mfm_abi_check((void (*)(void))alf_lz4_decode,(uint32_t)bad,3,(uint32_t)after,5)==0);
    CHECK(alf_mfm_abi_check((void (*)(void))alf_packed_crc32_68000,(uint32_t)good,6,0,0)==0);
    CHECK(alf_mfm_abi_check((void (*)(void))alf_packed_crc32_68000,(uint32_t)good,0,0,0)==0);
    CHECK(alf_mfm_abi_check((void (*)(void))alf_packed_copy_68000,(uint32_t)(good+1),(uint32_t)(after+1),5,0)==0);
    for(unsigned int i=0;i<5;i++)CHECK(after[i+1]==good[i+1]);
    CHECK(alf_mfm_abi_check((void (*)(void))alf_packed_copy_68000,(uint32_t)good,(uint32_t)after,0,0)==0);
done:
    FreeMem(memory,2*space+ALF_PACK_INPUT+4);
    return failure;
}
