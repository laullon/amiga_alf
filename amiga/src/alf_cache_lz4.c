/* Small bounded LZ4 encoder for infrequent cache saves. Loading reuses the
 * existing native decoder. One recent match per 12-bit hash bounds memory and
 * work; the desktop encoder may find better matches, using the same format. */
#include "alf_packed.h"
#define HASH_SLOTS 4096u
static unsigned int hash4(const uint8_t *p)
{ return (((unsigned int)p[0]<<4)^((unsigned int)p[1]<<1)^((unsigned int)p[2]<<8)^p[3])&(HASH_SLOTS-1u); }
static int byte(uint8_t *out,size_t cap,size_t *at,unsigned int value)
{ if(*at==cap)return -1;out[(*at)++]=(uint8_t)value;return 0; }
static int extension(uint8_t *out,size_t cap,size_t *at,size_t value)
{
    while(value>=255) { if(byte(out,cap,at,255))return -1;value-=255; }
    return byte(out,cap,at,(unsigned int)value);
}
int alf_cache_lz4_encode(const uint8_t *input,size_t size,uint8_t *out,
                         size_t capacity,uint16_t table[4096])
{
    if(!input||!out||!table||!size||size>ALF_PACK_BLOCK)return -1;
    for(unsigned int i=0;i<HASH_SLOTS;i++)table[i]=UINT16_MAX;
    size_t at=0,position=0,anchor=0;
    while(position+12<=size) {
        unsigned int hash=hash4(input+position),previous=table[hash];
        table[hash]=(uint16_t)position;
        if(previous==UINT16_MAX||previous>=position
            ||input[previous]!=input[position]||input[previous+1]!=input[position+1]
            ||input[previous+2]!=input[position+2]||input[previous+3]!=input[position+3]) {
            position++;continue;
        }
        size_t length=4,maximum=size-5-position;
        while(length<maximum&&input[previous+length]==input[position+length])length++;
        size_t literals=position-anchor,match=length-4,distance=position-previous;
        if(byte(out,capacity,&at,(unsigned int)((literals<15?literals:15)<<4)|(unsigned int)(match<15?match:15)))return -1;
        if(literals>=15&&extension(out,capacity,&at,literals-15))return -1;
        if(literals>capacity-at)return -1;
        while(anchor<position)out[at++]=input[anchor++];
        if(byte(out,capacity,&at,(unsigned int)distance)||byte(out,capacity,&at,(unsigned int)(distance>>8)))return -1;
        if(match>=15&&extension(out,capacity,&at,match-15))return -1;
        size_t stop=position+length;
        while(position<stop) {
            if(position+4<=size)table[hash4(input+position)]=(uint16_t)position;
            position++;
        }
        anchor=position;
    }
    size_t literals=size-anchor;
    if(byte(out,capacity,&at,(unsigned int)(literals<15?literals:15)<<4))return -1;
    if(literals>=15&&extension(out,capacity,&at,literals-15))return -1;
    if(literals>capacity-at)return -1;
    while(anchor<size)out[at++]=input[anchor++];
    return (int)at;
}
