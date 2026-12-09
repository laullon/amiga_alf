#include "alf_mfm.h"
#include "alf_adf.h"
#include <assert.h>
#include <string.h>

/* Recorded CRC constants were generated independently with binascii.crc_hqx. */
static const uint8_t payload[512] = {
    'H', 'x', 'C', 'F', 'E', 'D', 'A', 0,
    'F', 'F', '-', '3', '.', '4', '4',
    [33] = 8, [34] = 0x34, [35] = 0x12
};

static uint16_t *field(uint16_t *out, const uint8_t *bytes, size_t count, uint16_t crc)
{
    /* Encode the clock bits as well as the data, using A1's final data bit. */
    unsigned int previous = 1;
    size_t i;
    *out++ = 0x4489;
    *out++ = 0x4489;
    *out++ = 0x4489;
    for (i = 0; i < count + 2; i++) {
        unsigned int byte = i < count ? bytes[i] : (i == count ? crc >> 8 : crc & 255);
        unsigned int bit;
        uint16_t word = 0;
        for (bit = 128; bit; bit >>= 1) {
            unsigned int data = (byte & bit) != 0;
            word = (word << 2) | ((!previous && !data) << 1) | data;
            previous = data;
        }
        *out++ = word;
    }
    return out;
}

static void test_command(void)
{
    static const uint8_t expected[514] = {1, 0, 'H', 'x', 'C', 'F', 'E', 'D',
        'A', 0, 10, 'A', 'L', 'F', 'T', 'G', 'T', '.', 'A', 'D', 'F', 0};
    uint16_t words[ALF_MFM_COMMAND_WORDS], reference[ALF_MFM_COMMAND_WORDS];
    uint8_t packet[ALF_DA_SECTOR_SIZE];
    unsigned int i;

    assert(alf_da_encode_name(packet, sizeof(packet), "") == -1);
    assert(alf_da_encode_name(packet, sizeof(packet) - 1, "ALFTGT.ADF") == -1);
    assert(alf_da_encode_name(packet, sizeof(packet), "ALFTGT.ADF") == 0);
    assert(memcmp(expected + 2, packet, sizeof(packet)) == 0);
    assert(alf_mfm_command(words, ALF_MFM_COMMAND_WORDS - 1, packet) == -1);
    assert(alf_mfm_command(words, ALF_MFM_COMMAND_WORDS, packet) == 0);
    for (i = 0; i < 12; i++)
        assert(words[i] == 0xaaaa);
    /* Golden CRC is calculated independently using Python binascii.crc_hqx. */
    field(reference + 12, expected, sizeof(expected), 0x79d3);
    for (i = 12; i < ALF_MFM_COMMAND_WORDS - 4; i++)
        assert(words[i] == reference[i]);
}

static void test_adf_cylinder(void)
{
    static uint8_t data[ALF_ADF_CYLINDER_BYTES];
    assert(alf_adf_crc(data, sizeof(data)) == UINT32_C(0xe32b3905));
    data[ALF_ADF_CYLINDER_BYTES - 1] = 0xff;
    assert(alf_adf_crc(data, sizeof(data)) == UINT32_C(0xce29d688));
}

int main(void)
{
    uint16_t track[1400] = {0};
    uint8_t id[] = {0xfe, 255, 0, 0, 2};
    uint8_t data[513] = {0xfb};
    struct alf_da_status status;
    uint16_t *after_id, *after_data, *second;
    uint16_t *start = track + 20;
    memcpy(data + 1, payload, sizeof(payload));
    after_id = field(start, id, sizeof(id), 0xb2fd);
    after_data = field(after_id + 34, data, sizeof(data), 0xb5e2);

    assert(alf_mfm_status(track, after_data - track, &status) == 0);
    assert(strcmp(status.firmware, "FF-3.44") == 0);
    assert(status.selected_slot == 0x1234 && status.data_sectors == 8);
    assert(alf_mfm_status(track, after_data - track - 1, &status) == -1);
    assert(alf_mfm_status(after_id, after_data - after_id, &status) == -1);
    assert(alf_mfm_status(NULL, 0, &status) == -1);

    after_data[-1] ^= 1;
    assert(alf_mfm_status(track, after_data - track, &status) == -1);
    second = field(after_data + 20, id, sizeof(id), 0xb2fd);
    second = field(second + 34, data, sizeof(data), 0xb5e2);
    assert(alf_mfm_status(track, second - track, &status) == 0);

    after_data[-1] ^= 1;
    after_id[-1] ^= 1;
    assert(alf_mfm_status(track, after_data - track, &status) == -1);
    id[3] = 1;
    field(start, id, sizeof(id), 0x81cc);
    assert(alf_mfm_status(track, after_data - track, &status) == -1);

    id[3] = 0;
    field(start, id, sizeof(id), 0xb2fd);
    data[1] = 'Y';
    field(after_id + 34, data, sizeof(data), 0x144a);
    assert(alf_mfm_status(track, after_data - track, &status) == -1);
    id[3] = 1;
    field(start, id, sizeof(id), 0x81cc);
    assert(alf_mfm_sector(track, after_data - track, 1, data + 1) == 0);
    assert(data[1] == 'Y');
    assert(alf_mfm_sector(track, after_data - track, 2, data + 1) == -1);
    test_command();
    test_adf_cylinder();
    return 0;
}
