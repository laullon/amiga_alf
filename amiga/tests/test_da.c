#include "alf_da.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    uint8_t storage[513], *s = storage + 1; /* deliberately unaligned */
    struct alf_da_status status;
    size_t i;
    memset(storage, 0xee, sizeof(storage));
    assert(alf_da_encode(s, 512, ALF_DA_SELECT_SLOT, 0x1234) == 0);
    assert(!memcmp(s, "HxCFEDA\0\x04\x34\x12", 11));
    for (i = 11; i < 512; i++) assert(s[i] == 0);
    assert(storage[0] == 0xee);
    assert(alf_da_encode(s, 512, ALF_DA_SELECT_SLOT, 65536) == -1);
    assert(alf_da_encode(s, 511, ALF_DA_SELECT_SLOT, 1) == -1);
    assert(alf_da_encode(0, 512, ALF_DA_SELECT_SLOT, 1) == -1);
    assert(alf_da_encode(s, 512, 99, 1) == -1);
    assert(alf_da_encode(s, 512, ALF_DA_SET_LBA, 0x89abcdefu) == 0);
    assert(!memcmp(s + 8, "\x01\xef\xcd\xab\x89\xa5\x00", 7));
    memset(s, 0, 512);
    memcpy(s, "HxCFEDA", 8);
    memcpy(s + 8, "FF-test", 7);
    s[20] = 0x78; s[21] = 0x56; s[22] = 0x34; s[23] = 0x12;
    s[24] = 255; s[25] = 5; s[26] = 6; s[27] = 1;
    s[33] = 8; s[34] = 0x34; s[35] = 0x12;
    assert(alf_da_decode(s, 512, &status) == 0);
    assert(status.lba == 0x12345678u && status.selected_slot == 0x1234);
    assert(status.command_count == 255 && status.command_status == 1);
    assert(status.read_count == 5 && status.write_count == 6 && status.data_sectors == 8);
    assert(!strcmp(status.firmware, "FF-test"));
    memset(s + 8, 'X', 12);
    assert(alf_da_decode(s, 512, &status) == 0 && status.firmware[12] == 0);
    s[7] = 1; assert(alf_da_decode(s, 512, &status) == -1);
    assert(alf_da_decode(s, 511, &status) == -1);
    assert(alf_da_decode(0, 512, &status) == -1);
    assert(alf_da_decode(s, 512, 0) == -1);
    return 0;
}
