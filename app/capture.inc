/* Record into RAM, then publish the new sample through the bank's two-copy store. */

enum { BL_TAKE_BYTES = 11025, BL_TAKE_RATE_DIV = 4, BL_TAKE_FRAMES = BL_TAKE_BYTES * 2 };
static uint8_t bl_take[BL_TAKE_BYTES] PLAT_SPARE;
static struct {
    volatile unsigned count;
    unsigned limit, group;
    int sum, signal, predictor, index;
    uint8_t menu, usb, slot, last_sample;
} bl_capture;

static void bl_forget_capture(void)
{
    bl_capture.last_sample = 0;
}

static void bl_capture_reset(void)
{
    bl_capture_running = 0;
    memset(&bl_capture, 0, sizeof bl_capture);
    plat_usb_audio_route(0);
}

/* Standard IMA ADPCM, with an initial predictor and index of zero. */
static int bl_ima_step(int index)
{
    static const uint16_t steps[] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
        34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
        157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544,
        598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707,
        1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
        5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289,
        16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
    };
    return steps[index];
}

static int bl_ima_decode(unsigned code, int step, int *predictor, int *index)
{
    static const int8_t changes[] = {-1, -1, -1, -1, 2, 4, 6, 8};
    int delta = (step >> 3) + ((code & 4u) ? step : 0) +
                ((code & 2u) ? step >> 1 : 0) + ((code & 1u) ? step >> 2 : 0);
    *index = clamp(*index + changes[code & 7u], 0, 88);
    *predictor = clamp(*predictor + ((code & 8u) ? -delta : delta), -32768, 32767);
    return *predictor;
}

static void bl_capture_render(const int32_t *lr, unsigned n)
{
    if (!bl_capture_running)
        return;
    if (bl_capture.usb)
        lr = plat_usb_audio_in();
    unsigned count = bl_capture.count;
    for (unsigned i = 0; i < n && count < bl_capture.limit; i++) {
        if (lr)
            bl_capture.sum += lr[i * 2u] + lr[i * 2u + 1u];
        if (++bl_capture.group < BL_TAKE_RATE_DIV)
            continue;
        int pcm = clamp(bl_capture.sum / (512 * BL_TAKE_RATE_DIV), -32768, 32767);
        bl_capture.group = 0;
        bl_capture.sum = 0;
        bl_capture.signal |= pcm > 64 || pcm < -64;
        int step = bl_ima_step(bl_capture.index);
        int delta = pcm - bl_capture.predictor;
        unsigned code = delta < 0 ? 8u : 0;
        if (delta < 0)
            delta = -delta;
        for (unsigned bit = 4; bit; bit >>= 1) {
            int threshold = step >> (bit == 4 ? 0 : bit == 2 ? 1 : 2);
            if (delta >= threshold) {
                code |= bit;
                delta -= threshold;
            }
        }
        bl_ima_decode(code, step, &bl_capture.predictor, &bl_capture.index);
        if (count & 1u)
            bl_take[count / 2u] |= (uint8_t)(code << 4);
        else
            bl_take[count / 2u] = (uint8_t)code;
        count++;
    }
    bl_capture.count = count;
}

static uint8_t bl_encode_mulaw(int pcm)
{
    unsigned mag = (unsigned)clamp(pcm < 0 ? -pcm : pcm, 0, 32635) + 132u;
    unsigned exponent = 0;
    while (mag >> (exponent + 8u))
        exponent++;
    return (uint8_t)(255u ^ ((pcm < 0 ? 128u : 0u) | exponent << 4 |
                             ((mag >> (exponent + 3u)) & 15u)));
}

static int bl_capture_layout(bl_bank_t *bank, unsigned *stride)
{
    *bank = (bl_bank_t){.magic = sample_bank ? sample_bank->magic : BL_BANK_MULAW};
    *stride = bank->magic == BL_BANK_MULAW ? 1u : 2u;
    unsigned available = bl_files[FILE_BANK].n - PLAT_FILE_HEAD - sizeof *bank;
    unsigned out = sizeof *bank;
    int slot = -1;
    for (unsigned i = 0; i < BL_TRACKS; i++) {
        uint32_t frames;
        if (bl_pcm((uint8_t)i, &frames)) {
            bank->samples[i] = (bl_sample_t){out, frames};
            out += frames * *stride;
        } else if (slot < 0) {
            slot = (int)i;
        }
    }
    if (slot < 0 || out - sizeof *bank >= available)
        return 0;
    bl_capture.slot = (uint8_t)slot;
    bl_capture.limit = (available - (out - sizeof *bank)) / (2u * *stride);
    if (bl_capture.limit > BL_TAKE_FRAMES)
        bl_capture.limit = BL_TAKE_FRAMES;
    return bl_capture.limit >= 1102u;
}

static unsigned bl_capture_free_slots(void)
{
    unsigned count = 0;
    for (unsigned i = 0; i < BL_TRACKS; i++) {
        uint32_t frames;
        count += bl_pcm((uint8_t)i, &frames) == 0;
    }
    return count;
}

static int bl_capture_write(const plat_file_t *file, unsigned *offset, uint32_t *crc,
                            const void *data, unsigned bytes)
{
    if (plat_file_write(file, *offset, data, bytes))
        return 0;
    *offset += bytes;
    *crc = bl_crc_add(*crc, data, bytes);
    return 1;
}

static int bl_capture_save(void)
{
    bl_bank_t bank;
    unsigned stride;
    if (!bl_capture_layout(&bank, &stride) || bl_capture.count > bl_capture.limit)
        return 0;
    bank.samples[bl_capture.slot].frames = 2u * bl_capture.count;
    unsigned size = sizeof bank;
    for (unsigned i = 0; i < BL_TRACKS; i++)
        if (bank.samples[i].frames) {
            bank.samples[i].offset = size;
            size += stride * bank.samples[i].frames;
        }
    const plat_file_t *file = &bl_files[FILE_BANK];
    unsigned offset = 0;
    uint32_t crc = 0xffffffffu;
    if (plat_file_begin(file, size) || !bl_capture_write(file, &offset, &crc, &bank, sizeof bank))
        return 0;
    union { uint8_t bytes[256]; int16_t pcm[128]; } chunk;
    int predictor = 0, index = 0;
    for (unsigned i = 0; i < BL_TRACKS; i++) {
        unsigned frames = bank.samples[i].frames;
        if (!frames)
            continue;
        uint32_t old_frames;
        const void *old = bl_pcm((uint8_t)i, &old_frames);
        int previous = 0;
        for (unsigned first = 0; first < frames;) {
            unsigned n = frames - first;
            if (n > sizeof chunk.bytes / stride)
                n = sizeof chunk.bytes / stride;
            if (i != bl_capture.slot) {
                memcpy(chunk.bytes, (const uint8_t *)old + first * stride, n * stride);
            } else {
                for (unsigned j = 0; j < n; j++) {
                    unsigned at = first + j;
                    int pcm;
                    if (!(at & 1u)) {
                        unsigned code = (bl_take[at / 4u] >> ((at & 2u) * 2u)) & 15u;
                        pcm = (previous + bl_ima_decode(code, bl_ima_step(index), &predictor, &index)) / 2;
                        previous = predictor;
                    } else {
                        pcm = previous;
                    }
                    if (stride == 1)
                        chunk.bytes[j] = bl_encode_mulaw(pcm);
                    else
                        chunk.pcm[j] = (int16_t)pcm;
                }
            }
            if (!bl_capture_write(file, &offset, &crc, chunk.bytes, n * stride))
                return 0;
            first += n;
        }
    }
    if (offset != size || plat_file_commit(file, size, ~crc))
        return 0;
    uint32_t lock = plat_lock();
    bl_load_bank();
    plat_unlock(lock);
    return sample_bank != 0;
}
