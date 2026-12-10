/* Host-only bounded stream adapter, used by Python tests and sanitizers. */
#include "alf_packed.h"
int alf_test_packed(const uint8_t *input, size_t length, size_t chunk,
                      size_t capacity, unsigned int *parsed)
{
    struct alf_packed_stream stream;
    struct alf_catalog_parser parser;
    struct alf_catalog_game games[4096];
    if (!chunk || capacity > 4096) return -1;
    alf_catalog_begin(&parser,games,capacity); alf_packed_begin(&stream,&parser);
    for(size_t at=0;at<length;at+=chunk) {
        size_t take=length-at<chunk?length-at:chunk;
        if(alf_packed_feed(&stream,input+at,take)) { *parsed=parser.count; return -1; }
    }
    *parsed=parser.count;
    if(alf_packed_finish(&stream))return -1;
    return alf_catalog_finish(&parser);
}
