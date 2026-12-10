static void bl_number(char *out, int number)
{
    char digits[12];
    unsigned n = 0;
    if (number < 0) {
        *out++ = '-';
        number = -number;
    }
    do {
        digits[n++] = (char)('0' + number % 10);
        number /= 10;
    } while (number);
    while (n)
        *out++ = digits[--n];
    *out = 0;
}

void app_say(const char *a, const char *b)
{
    unsigned n = 0;
    while (a && *a && n < sizeof bl_ui.message - 1u)
        bl_ui.message[n++] = *a++;
    if (b && *b && n < sizeof bl_ui.message - 1u)
        bl_ui.message[n++] = ' ';
    while (b && *b && n < sizeof bl_ui.message - 1u)
        bl_ui.message[n++] = *b++;
    bl_ui.message[n] = 0;
    bl_ui.msg_until = plat_ms() + 1400u;
    bl_ui.redraw = 1;
    if (ann_on())
        ann_say(bl_ui.message, 0, ANN_NOW);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    bl_ui.redraw = 1;
}

/* BlackLang's track columns, pattern cards and transport, sized for its 240px LCD. */
#define BL_BG RGB(20, 20, 20)
#define BL_BAR_BG RGB(30, 30, 30)
#define BL_COLUMN RGB(35, 35, 35)
#define BL_TRACK_BLUE RGB(20, 60, 100)
#define BL_SELECTED RGB(58, 123, 213)
#define BL_SLOT_BG RGB(60, 60, 60)
#define BL_EDGE RGB(100, 100, 100)
#define BL_GRAY RGB(130, 130, 130)
#define BL_LIGHT RGB(200, 200, 200)
#define BL_RED RGB(230, 41, 55)
#define BL_GREEN RGB(0, 228, 48)
#define BL_YELLOW RGB(253, 249, 0)
#define BL_ORANGE RGB(255, 161, 0)
#define BL_CYAN RGB(0, 180, 180)
#define BL_CLIP RGB(102, 191, 255)

/* Original bitmap wordmark. Rows are read from the most significant of five bits. */
static const uint8_t bl_wordmark_glyphs[][7] = {
    {14, 17, 17, 17, 21, 18, 13},
    {15, 16, 16, 16, 16, 16, 15},
    {0, 0, 0, 14, 0, 0, 0},
    {30, 1, 1, 14, 1, 1, 30},
    {30, 1, 1, 14, 1, 1, 30},
};
enum { BL_WORDMARK_WIDTH = 6 * (sizeof bl_wordmark_glyphs / sizeof bl_wordmark_glyphs[0]) - 1 };

static void bl_wordmark(int x, int y, int scale)
{
    for (unsigned i = 0; i < sizeof bl_wordmark_glyphs / sizeof bl_wordmark_glyphs[0]; i++) {
        for (unsigned row = 0; row < 7; row++)
            for (unsigned col = 0; col < 5; col++)
                if (bl_wordmark_glyphs[i][row] & (16u >> col))
                    cv_rect(x + (int)col * scale, y + (int)row * scale, scale, scale, C_WHITE);
        x += 6 * scale;
    }
}

static const felucca_font_t *bl_font(unsigned size)
{
    return size == 10 ? &FONT_T : size >= 13 ? &FONT_B : &FONT_XS;
}

static int bl_text(int x, int y, const char *s, unsigned size, uint16_t color, int limit)
{
    const felucca_font_t *font = bl_font(size);
    char fitted[42];
    unsigned n = 0;
    int end = x;
    while (*s && n < sizeof fitted - 1u) {
        unsigned c = (unsigned char)*s++;
        int advance = font->adv[glyph(font, c)];
        if (end + advance > limit)
            break;
        fitted[n++] = (char)c;
        end += advance;
    }
    fitted[n] = 0;
    return cv_text(x, y, font, fitted, color);
}

static void bl_border(int x, int y, int w, int h, uint16_t color)
{
    cv_rect(x, y, w, 1, color);
    cv_rect(x, y + h - 1, w, 1, color);
    cv_rect(x, y, 1, h, color);
    cv_rect(x + w - 1, y, 1, h, color);
}

static int bl_measure(const char *s, unsigned height)
{
    return text_w(bl_font(height), s);
}

static void bl_center(int x, int y, int width, const char *s, unsigned height, uint16_t fg)
{
    int inset = (width - bl_measure(s, height)) / 2;
    bl_text(x + (inset > 0 ? inset : 0), y, s, height, fg, x + width);
}

static void bl_begin_screen_band(int row)
{
    /* cv_begin waits for the last LCD transfer before the buffer is reused. */
    cv_begin(240, BL_SCREEN_ROWS, BL_BG);
    cv_oy = -row;
}

static int bl_band_intersects(int y, int height)
{
    y += cv_oy;
    return y < cv_y1 && y + height > cv_y0;
}

void app_splash(void)
{
    const int scale = 4;
    for (int row = 0; row < 240; row += BL_SCREEN_ROWS) {
        bl_begin_screen_band(row);
        bl_wordmark((240 - BL_WORDMARK_WIDTH * scale) / 2, 94, scale);
        bl_center(0, 132, 240, "margeux.com", 13, BL_LIGHT);
        cv_blit(0, (unsigned)row);
    }
    cv_oy = 0;
}

static void bl_value(int x, int y, const char *label, int value, uint16_t fg)
{
    char n[12];
    bl_number(n, value);
    x = bl_text(x, y, label, 9, BL_LIGHT, 240);
    bl_text(x + 4, y, n, 9, fg, 240);
}

static void bl_pattern_name(char name[24], unsigned track, unsigned slot)
{
    if (labels.patterns[track][slot][0]) {
        memcpy(name, labels.patterns[track][slot], 24);
        return;
    }
    memcpy(name, "Pat", 3);
    bl_number(name + 3, (int)slot + 1);
}

static void bl_track_name(char name[16], unsigned track)
{
    if (labels.tracks[track][0]) {
        memcpy(name, labels.tracks[track], 16);
    } else {
        memcpy(name, "Track ", 6);
        bl_number(name + 6, (int)track + 1);
    }
}

typedef struct {
    unsigned first, instrument_cells;
    int active;
    uint8_t prepared, nudges[16], tails[16], focused_tails[16];
} bl_step_grid_t;

typedef struct {
    bl_step_grid_t grid;
    uint32_t tick;
    uint8_t playing, song;
    uint8_t armed[BL_TRACKS], queued[BL_TRACKS], audible[BL_TRACKS];
    int8_t play_step[BL_TRACKS];
} bl_panel_frame_t;

static int bl_active_step(const bl_panel_frame_t *frame, unsigned track, unsigned slot)
{
    return frame->playing && frame->audible[track] == slot ? frame->play_step[track] : -1;
}

static void bl_home_hints(const bl_panel_frame_t *frame)
{
    cv_rect(0, 209, 240, 31, BL_BAR_BG);
    if (bl_ui.view == VIEW_SONG) {
        bl_text(5, 211, "SELECT Track  PRESET Pattern", 9, BL_LIGHT, 153);
        bl_text(153, 211, frame->playing ? "HOME+PLAY Stop" : "PLAY Start", 9, frame->playing ? BL_GREEN : C_WHITE, 238);
        bl_text(5, 225, "White keys Place", 9, BL_LIGHT, 107);
        bl_text(112, 225, "GLO + key Remove", 9, BL_LIGHT, 238);
    } else {
        bl_text(5, 211, frame->playing && !frame->song ? "PLAY Queue" : "PLAY Launch", 9, C_WHITE, 78);
        bl_text(73, 211, "HOME+EDIT Delete", 9, C_WHITE, 161);
        bl_text(162, 211, "OCT+/- Pattern", 9, C_WHITE, 238);
        bl_text(5, 225, "FX Step FX", 9, BL_LIGHT, 72);
        bl_text(76, 225, "GLO Mixer", 9, BL_LIGHT, 138);
        bl_text(130, 225, "HOME+SAVE Projects", 9, BL_LIGHT, 238);
    }
}

static void bl_header(const bl_panel_frame_t *frame)
{
    cv_rect(0, 0, 240, 27, BL_BAR_BG);
    bl_wordmark(6, 6, 2);
    if (bl_ui.view == VIEW_SONG)
        bl_text(80, 6, "Arrangement", 13, C_WHITE, 171);
    else if (frame->playing)
        bl_text(76, 8, "HOME+PLAY Stop", 9, BL_GREEN, 173);
    bl_text(174, 8, "BPM", 9, BL_LIGHT, 202);
    cv_rect(203, 4, 32, 19, BL_LIGHT);
    char tempo[12];
    bl_number(tempo, project.bpm);
    bl_center(203, 7, 32, tempo, 13, C_BLACK);
}

static uint16_t bl_step_color(const bl_step_t *step, int current)
{
    if (current)
        return step->velocity ? BL_ORANGE : BL_YELLOW;
    return step->velocity ? BL_RED : BL_SLOT_BG;
}

static void bl_pattern_nudges(unsigned track, unsigned slot, unsigned first, unsigned count, uint8_t *nudges)
{
    const bl_pattern_t *p = &project.patterns[track][slot];
    for (unsigned i = 0; i < count; i++) {
        const bl_step_t *step = &p->steps[first + i];
        nudges[i] = step->effect == BL_NUDGE ? step->a : 0;
    }
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *e = &extra_fx[i];
        if (e->track == track && e->slot == slot && e->effect == BL_NUDGE &&
            e->step >= first && e->step - first < count)
            nudges[e->step - first] = e->a;
    }
}

static void bl_step_face(int x, int y, int width, int height, uint16_t color, unsigned nudge)
{
    int trim = 0;
    if (nudge && width > 1) {
        trim = (int)((nudge * (unsigned)(width - 1) + 63u) / 127u);
        cv_rect(x, y, trim, height, BL_SLOT_BG);
    }
    cv_rect(x + trim, y, width - trim, height, color);
}

static uint32_t bl_tracks_draw(const bl_panel_frame_t *frame)
{
    unsigned first = bl_track_page();
    uint32_t lights = 0;
    for (unsigned column = 0; column < 3 && first + column < BL_TRACKS; column++) {
        unsigned track = first + column;
        int x = 4 + (int)column * 79;
        cv_rect(x, 32, 74, 171, BL_COLUMN);
        cv_rect(x, 32, 74, 17, BL_TRACK_BLUE);
        char title[16];
        bl_track_name(title, track);
        bl_text(x + 4, 32, title, 13, C_WHITE, x + 73);
        if (track == bl_ui.track)
            cv_rect(x, 47, 74, 2, BL_SELECTED);
        if (track == bl_ui.track && bl_ui.view == VIEW_MIX)
            continue;

        for (unsigned row = 0; row < BL_VISIBLE_PATTERNS; row++) {
            unsigned slot = bl_ui.first_slot[track] + row;
            const bl_pattern_t *p = &project.patterns[track][slot];
            int focused = slot == bl_ui.slot[track] && track == bl_ui.track;
            int armed = frame->armed[track] == slot;
            int queued = frame->queued[track] == slot;
            int stopping = armed && frame->queued[track] == BL_NO_SLOT;
            int y = 52 + (int)row * 38;
            int current = bl_active_step(frame, track, slot);
            int occupied = bl_has_pattern(track, slot) || armed || queued;
            if (!occupied) {
                cv_rect(x + 3, y, 68, 34, BL_BAR_BG);
                bl_border(x + 3, y, 68, 34, focused ? C_WHITE : BL_SLOT_BG);
                bl_center(x + 3, y + 11, 68, "-", 9, BL_GRAY);
                if (focused)
                    lights |= 1u << step_keys[column * BL_VISIBLE_PATTERNS + row];
                continue;
            }
            cv_rect(x + 3, y, 68, 34, armed || queued ? BL_SELECTED : BL_SLOT_BG);
            cv_rect(x + 4, y + 1, 66, 12, BL_BG);
            char name[24];
            bl_pattern_name(name, track, slot);
            const char *badge = stopping ? "OFF" : queued ? "Q" : current >= 0 ? "ON" : armed ? "ARM" : p->sync ? "S" : 0;
            bl_text(x + 7, y, name, 10, C_WHITE, x + (badge ? 51 : 69));
            if (badge) {
                cv_rect(x + 52, y + 2, 16, 9, stopping || queued ? BL_YELLOW : current >= 0 ? BL_GREEN : BL_LIGHT);
                bl_center(x + 52, y, 16, badge, 10, C_BLACK);
            }

            unsigned across = p->length <= 8 ? p->length : p->length <= 16 ? 8u : (p->length + 2u) / 3u;
            unsigned rows = (p->length + across - 1u) / across;
            int unit = (int)(62u / across);
            int height_limit = 18 / (int)rows;
            if (unit > height_limit)
                unit = height_limit;
            int left = x + (74 - (int)across * unit) / 2;
            int top = y + 14 + (18 - (int)rows * unit) / 2;
            if (bl_band_intersects(top, (int)rows * unit)) {
                uint8_t nudges[BL_STEPS];
                bl_pattern_nudges(track, slot, 0, p->length, nudges);
                for (unsigned i = 0; i < p->length; i++) {
                    int sx = left + (int)(i % across) * unit;
                    int sy = top + (int)(i / across) * unit;
                    const bl_step_t *step = &p->steps[i];
                    bl_step_face(sx, sy, unit - 1, unit - 1, bl_step_color(step, current == (int)i),
                                 step->velocity ? nudges[i] : 0);
                }
            }
            uint16_t edge = focused ? C_WHITE : queued || stopping ? BL_YELLOW :
                            armed || current >= 0 ? BL_GREEN : BL_EDGE;
            bl_border(x + 3, y, 68, 34, edge);
            if (focused || armed || queued || current >= 0)
                lights |= 1u << step_keys[column * BL_VISIBLE_PATTERNS + row];
        }
    }
    return lights;
}

enum { BL_ARR_X = 44, BL_ARR_Y = 42, BL_ARR_ROW = 17, BL_ARR_BAR = 12, BL_ARR_TICKS_PER_PIXEL = BL_BAR / BL_ARR_BAR };
_Static_assert(BL_BAR % BL_ARR_BAR == 0, "bar grid uses exact integer pixels");

static int bl_song_playhead_pixel(uint32_t time, uint32_t page_start, int playing_song)
{
    if (!playing_song || time < page_start || time - page_start >= BL_SONG_BARS * BL_BAR)
        return -1;
    return BL_ARR_X + (int)((time - page_start) / BL_ARR_TICKS_PER_PIXEL);
}

static uint32_t bl_arrangement_draw(const bl_panel_frame_t *frame)
{
    const uint32_t start = bl_song_page_start(), end = start + BL_SONG_BARS * BL_BAR;
    const int width = BL_SONG_BARS * BL_ARR_BAR, height = BL_TRACKS * BL_ARR_ROW;
    uint32_t lights = 0;
    for (unsigned track = 0; track < BL_TRACKS; track++) {
        int y = BL_ARR_Y + (int)track * BL_ARR_ROW;
        if (track == bl_ui.track)
            cv_rect(BL_ARR_X + 1, y + 1, width - 1, BL_ARR_ROW - 1, RGB(24, 32, 40));
        cv_rect(3, y + 1, BL_ARR_X - 3, BL_ARR_ROW - 1, track == bl_ui.track ? BL_TRACK_BLUE : BL_COLUMN);
        char title[16];
        bl_track_name(title, track);
        bl_text(6, y + 1, title, 9, C_WHITE, BL_ARR_X - 2);
    }
    for (unsigned row = 0; row <= BL_TRACKS; row++)
        cv_rect(BL_ARR_X, BL_ARR_Y + (int)row * BL_ARR_ROW, width + 1, 1, BL_SLOT_BG);
    for (unsigned bar = 0; bar <= BL_SONG_BARS; bar++) {
        int x = BL_ARR_X + (int)bar * BL_ARR_BAR;
        cv_rect(x, BL_ARR_Y, 1, height, !(bar % 4u) ? BL_SLOT_BG : BL_COLUMN);
        unsigned number = start / BL_BAR + bar + 1u;
        if (bar < BL_SONG_BARS && (number < 100u || !(bar % 2u) || bar == bl_ui.song_bar)) {
            char label[12];
            bl_number(label, (int)number);
            if (bar == bl_ui.song_bar)
                cv_rect(x + 1, BL_ARR_Y - 14, BL_ARR_BAR - 1, 13, BL_TRACK_BLUE);
            bl_center(x + 1, BL_ARR_Y - 14, number < 100u ? BL_ARR_BAR - 1 : 17,
                      label, 10, bar == bl_ui.song_bar ? C_WHITE : BL_LIGHT);
        }
    }

    /* Paint late-starting clips last, matching the voice chosen on overlapping lanes. */
    uint8_t order[BL_CLIPS];
    for (unsigned i = 0; i < project.clip_count; i++) {
        unsigned j = i;
        while (j && project.clips[order[j - 1]].start > project.clips[i].start) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = (uint8_t)i;
    }
    for (unsigned i = 0; i < project.clip_count; i++) {
        const bl_clip_t *clip = &project.clips[order[i]];
        uint32_t clip_end = clip->start + clip->duration;
        if (clip_end <= start || clip->start >= end)
            continue;
        uint32_t a = clip->start > start ? clip->start - start : 0;
        uint32_t b = (clip_end < end ? clip_end : end) - start;
        int x = BL_ARR_X + (int)(a / BL_ARR_TICKS_PER_PIXEL);
        int right = BL_ARR_X + (int)((b + BL_ARR_TICKS_PER_PIXEL - 1u) / BL_ARR_TICKS_PER_PIXEL);
        if (!(a % BL_BAR) && right - x > 1)
            x++;
        int w = right - x;
        int y = BL_ARR_Y + (int)clip->track * BL_ARR_ROW + 1;
        uint16_t color = clip->track == bl_ui.track && clip->pattern == bl_ui.slot[bl_ui.track] ? BL_ORANGE : BL_CLIP;
        cv_rect(x, y, w, BL_ARR_ROW - 1, color);
        if (w >= 28) {
            char name[24];
            bl_pattern_name(name, clip->track, clip->pattern);
            bl_text(x + 2, y + 1, name, 10, C_BLACK, right - 1);
        } else if (w >= 7) {
            char slot[12];
            bl_number(slot, clip->pattern + 1);
            bl_center(x, y + 1, w, slot, 10, C_BLACK);
        }
        if (clip->track == bl_ui.track && clip->start >= start)
            lights |= 1u << step_keys[a / BL_BAR];
    }

    uint32_t time = frame->tick;
    int playhead = bl_song_playhead_pixel(time, start, frame->playing && frame->song);
    if (playhead >= 0) {
        cv_rect(playhead, BL_ARR_Y, 1, height, BL_RED);
        lights |= 1u << step_keys[(time - start) / BL_BAR];
    }
    char name[24];
    unsigned slot = bl_ui.slot[bl_ui.track];
    bl_pattern_name(name, bl_ui.track, slot);
    bl_text(5, 180, "Place", 9, BL_LIGHT, 37);
    bl_text(40, 180, name, 9, BL_ORANGE, 174);
    bl_value(183, 180, "Slot", (int)slot + 1, C_WHITE);
    bl_value(5, 194, "K3 Clip beats", bl_ui.song_length, C_WHITE);
    if (bl_ui.song_bar < BL_SONG_BARS)
        bl_value(111, 194, "Bar", (int)(start / BL_BAR + bl_ui.song_bar + 1u), C_WHITE);
    bl_value(183, 194, "Page", bl_ui.page + 1, C_WHITE);
    return lights;
}

static void bl_audio_graph(const bl_pattern_t *p, int y, int h, int cursor, int end_cursor)
{
    if (!bl_band_intersects(y, h))
        return;
    const int x = 10, width = 220;
    unsigned span = 65536u >> (end_cursor >= 0 ? 0 : bl_ui.slice_zoom);
    unsigned first = (unsigned)clamp(cursor - (int)span / 2, 0, (int)(65536u - span));
    cv_rect(x, y, width, h, BL_BG);
    cv_rect(x + 1, y + h / 2, width - 2, 1, BL_COLUMN);
    uint32_t frames = 0;
    const void *pcm = p->source == BL_SAMPLE ? bl_pcm(p->sample, &frames) : 0;
    if (pcm) {
        int compressed = bl_samples_are_mulaw();
        unsigned from = (unsigned)((float)frames * first / 65536.0f);
        unsigned to = (unsigned)((float)frames * (first + span) / 65536.0f);
        unsigned visible = to > from ? to - from : 1u;
        for (int col = 1; col < width - 1; col++) {
            int lo = 0, hi = 0;
            uint32_t start = from + (uint32_t)(col - 1) * visible / (width - 2);
            uint32_t end = from + (uint32_t)col * visible / (width - 2);
            uint32_t stride = (end - start) / 6u + 1u;
            for (uint32_t i = start; i < frames && (i == start || i < end); i += stride) {
                int value;
                if (compressed) {
                    unsigned bits = ((const uint8_t *)pcm)[i] ^ 255u;
                    value = (int)(((bits & 15u) * 8u + 132u) << ((bits >> 4u) & 7u)) - 132;
                    if (bits & 128u)
                        value = -value;
                } else {
                    value = ((const int16_t *)pcm)[i];
                }
                if (value < lo) lo = value;
                if (value > hi) hi = value;
            }
            int mid = y + h / 2;
            int top = mid - hi * (h / 2 - 2) / 32768;
            int bottom = mid - lo * (h / 2 - 2) / 32768;
            cv_rect(x + col, top, 1, bottom - top + 1, BL_CLIP);
        }
        for (unsigned i = 0; i < p->slice_count; i++)
            if (p->slices[i] >= first && p->slices[i] - first < span)
                cv_rect(x + 1 + (int)((p->slices[i] - first) * (width - 3) / span), y + 1, 1, h - 2, BL_ORANGE);
    } else {
        bl_center(x, y + h / 2 - 7, width, "No sample loaded", 9, BL_LIGHT);
    }
    if (pcm && cursor >= 0) {
        int start_x = x + 1 + (int)(((unsigned)cursor - first) * (width - 3) / (span - 1u));
        cv_rect(start_x, y + 1, 1, h - 2, end_cursor >= 0 ? BL_GREEN : C_WHITE);
        if (end_cursor >= 0) {
            int end_x = x + 1 + end_cursor * (width - 3) / 65535;
            cv_rect(end_x, y + 1, 1, h - 2, BL_YELLOW);
            cv_rect(start_x, y + h - 3, end_x - start_x + 1, 2, BL_GREEN);
        }
    }
    bl_border(x, y, width, h, BL_EDGE);
}

static int bl_draw_step_wave(int y, int height, int follow_playback, unsigned *step, unsigned *source)
{
    if (!bl_band_intersects(y, height))
        return 0;
    int16_t low[BL_WAVE_COLUMNS], high[BL_WAVE_COLUMNS];
    uint32_t lock = plat_lock();
    unsigned count = bl_wave.count;
    if (bl_wave.track != bl_ui.track || bl_wave.slot != bl_ui.slot[bl_ui.track] ||
        (!follow_playback && bl_wave.step != bl_ui.step))
        count = 0;
    if (count) {
        *step = bl_wave.step;
        *source = bl_wave.source;
        memcpy(low, bl_wave.low, count * sizeof low[0]);
        memcpy(high, bl_wave.high, count * sizeof high[0]);
    }
    plat_unlock(lock);
    if (!count)
        return 0;
    const int x = 10, width = 220, mid = y + height / 2, amplitude = height / 2 - 2;
    int peak = 64;
    for (unsigned i = 0; i < count; i++) {
        if (-low[i] > peak)
            peak = -low[i];
        if (high[i] > peak)
            peak = high[i];
    }
    cv_rect(x, y, width, height, BL_BG);
    cv_rect(x + 1, mid, width - 2, 1, BL_COLUMN);
    for (unsigned i = 0; i < count; i++) {
        int left = 1 + (int)(i * (width - 2) / BL_WAVE_COLUMNS);
        int right = 1 + (int)((i + 1u) * (width - 2) / BL_WAVE_COLUMNS);
        int top = mid - high[i] * amplitude / peak;
        int bottom = mid - low[i] * amplitude / peak;
        cv_rect(x + left, top, right - left, bottom - top + 1, BL_CLIP);
    }
    bl_border(x, y, width, height, BL_EDGE);
    return 1;
}

static void bl_synth_meter(int x, const char *label, unsigned value)
{
    char number[12];
    bl_number(number, (int)value);
    bl_text(x, 88, label, 9, BL_LIGHT, x + 82);
    bl_text(x + 83, 88, number, 9, C_WHITE, x + 106);
    cv_rect(x, 104, 103, 5, BL_SLOT_BG);
    cv_rect(x, 104, (int)(value * 103u / 127u), 5, BL_CLIP);
}

#include "editor.inc"

static uint32_t bl_project_draw(void)
{
    static const char *const actions[PROJECT_ACTIONS] = {"Save project", "Load saved project", "New blank project"};
    bl_text(9, 35, "Projects", 13, C_WHITE, 231);
    for (unsigned row = 0; row < PROJECT_ACTIONS; row++) {
        int y = 69 + (int)row * 35;
        cv_rect(9, y, 222, 29, row == bl_ui.project_action ? BL_TRACK_BLUE : BL_SLOT_BG);
        bl_text(16, y + 5, actions[row], 13, C_WHITE, 228);
    }
    if (bl_ui.project_confirm)
        bl_text(9, 183, "SEL again to discard unsaved changes", 9, BL_ORANGE, 231);
    else if (bl_ui.dirty)
        bl_text(9, 183, "Unsaved changes", 9, BL_ORANGE, 231);
    bl_text(9, 204, "SELECT Move     SEL Open     HOME Back", 9, BL_LIGHT, 231);
    return 0;
}

static uint32_t bl_draw_panel(bl_panel_frame_t *frame, int message)
{
    bl_header(frame);
    uint32_t lights = bl_ui.view == VIEW_TRACKS ? bl_tracks_draw(frame) :
                      bl_ui.view == VIEW_SONG ? bl_arrangement_draw(frame) :
                      bl_ui.view == VIEW_PROJECT ? bl_project_draw() :
                      bl_ui.view == VIEW_MIX ? bl_mixer_draw(frame) : bl_editor_draw(frame);
    if (bl_ui.view == VIEW_TRACKS || bl_ui.view == VIEW_SONG) {
        bl_home_hints(frame);
    }
    if (message) {
        cv_rect(0, 221, 240, 19, BL_BAR_BG);
        bl_text(5, 222, bl_ui.message, 9, C_WHITE, 237);
    }
    return lights;
}

static void bl_draw(void)
{
    bl_panel_frame_t frame = {0};
    /* Keep both bands on the same transport state while the LCD transfer runs. */
    uint32_t lock = plat_lock();
    frame.playing = playing;
    frame.song = transport_song;
    frame.tick = tick;
    for (unsigned track = 0; track < BL_TRACKS; track++) {
        int clip = playing_clip[track];
        frame.armed[track] = current_slot[track];
        frame.queued[track] = queued_slot[track];
        frame.audible[track] = frame.song ? (clip < 0 ? BL_NO_SLOT : project.clips[clip].pattern) : frame.armed[track];
        frame.play_step[track] = play_step[track];
    }
    plat_unlock(lock);
    uint32_t lights = 0;
    int message = (int32_t)(bl_ui.msg_until - plat_ms()) > 0;
    for (int row = 0; row < 240; row += BL_SCREEN_ROWS) {
        bl_begin_screen_band(row);
        lights = bl_draw_panel(&frame, message);
        if (!cv_overflow) {
            cv_blit(0, (unsigned)row);
            continue;
        }
        cv_fallbacks++;
        for (int y = row; y < row + BL_SCREEN_ROWS; y += CV_STRIPE_ROWS) {
            cv_begin_rgb_stripe(240, CV_STRIPE_ROWS, BL_BG);
            cv_oy = -y;
            lights = bl_draw_panel(&frame, message);
            cv_blit(0, (unsigned)y);
        }
    }
    cv_oy = 0;
    static const uint8_t mode_button[] = {B_HOME, B_ENV, B_SEQ, B_FX, B_LFO, B_GLO, B_SEL, B_SAVE};
    uint32_t leds = 1u << mode_button[bl_ui.view];
    if (frame.playing)
        leds |= LED_PLAY_GREEN;
    if (bl_ui.record || bl_capture_running)
        leds |= 1u << B_REC;
    if (bl_ui.dirty)
        leds |= 1u << B_SAVE;
    plat_lights(leds, lights, 0, 0, 1);
}
