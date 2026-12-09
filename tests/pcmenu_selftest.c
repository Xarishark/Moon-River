/* Self-test of the PC settings menu without the game: graphics.ini rewritten in place (gfx_option_set, gfx_ini_get) and the
 * panel drawn at two window sizes (pcmenu.c), the pictures written as BMP into the folder given (for a look).
 *   clang -D_GNU_SOURCE -D'__declspec(x)=' -Iruntime/posix -Iruntime -Iruntime/gen tests/pcmenu_selftest.c runtime/gfx_options.c \
 *         runtime/plat_posix.c -lSDL3 -lm -o /tmp/pcmenu_selftest && /tmp/pcmenu_selftest /tmp/pcmenu_test */
#include "../runtime/pcmenu.c"
#include <assert.h>
#include <sys/stat.h>

volatile LONG g_guest_frozen, g_display_close;
static int g_vsync_applied, g_win_applied;
void nnhid_menu_read(uint64_t *b, int *lx, int *ly, int swap_ab) { (void)swap_ab; *b = 0; *lx = *ly = 0; }
int nnhid_menu_key(int vk) { (void)vk; return 0; }
static int g_any_vk;
int nnhid_menu_any_vk(void) { return g_any_vk; }
int nvn_front_post_pcmenu(void) { return 1; }
static int g_hdr_on;
int nvn_vk_hdr_on(void) { return g_hdr_on; }
void display_vsync_apply(void) { g_vsync_applied++; }
int display_window_apply(void) { g_win_applied++; return 1; }
void display_quit(void) {}
void display_mouse_want(int on) { (void)on; }
int display_mouse_wheel_take(void) { return 0; }
static int g_mcam = 1, g_minv = 0, g_mspin = 1;
static float g_msens = 1.0f;
int nnpad_mouse_cfg(float *s, int *i) { if (s) *s = g_msens; if (i) *i = g_minv; return g_mcam; }
int nnpad_mouse_cam_set(const char *val) { g_mcam = !strcmp(val, "on"); return 1; }
int nnpad_mouse_sens_set(const char *val) { g_msens = (float)atof(val); return 1; }
int nnpad_mouse_inv_set(const char *val) { g_minv = !strcmp(val, "on"); return 1; }
int nnpad_mouse_spin(void) { return g_mspin; }
int nnpad_mouse_spin_set(const char *val) { g_mspin = !strcmp(val, "on"); return 1; }
static const char *g_prompts = "playstation";
const char *nnpad_prompts_setting(void) { return g_prompts; }
int nnpad_prompts_set(const char *val) { g_prompts = val; return 1; }
static const char *g_menu_swap = "off";
const char *nnpad_menu_swap_setting(void) { return g_menu_swap; }
int nnpad_menu_swap_set(const char *val) { g_menu_swap = val; return 1; }
int nnpad_menu_swapped(void) { return !strcmp(g_menu_swap, "on"); }
static const char *g_deadzone = "0.10";
const char *nnpad_deadzone_setting(void) { return g_deadzone; }
int nnpad_deadzone_set(const char *val) { g_deadzone = val; return 1; }
int nnpad_button_prompts(void) { return 3; }
int nnpad_prompts_by_letter(void) { return 1; }
static unsigned char g_bind[16];
static int g_bind_on, g_ctrl_type = 1;
int nnpad_bind_get(unsigned char *out) { if (!g_bind_on) return 0; if (out) memcpy(out, g_bind, 16); return 1; }
int nnpad_bind_set(const unsigned char *b) {
    if (!b) { g_bind_on = 0; return 1; }
    if (!rb_valid(b)) return 0;
    memcpy(g_bind, b, 16); g_bind_on = 1; return 1;
}
#define TKB2(a, b) ((a) | ((b) << 8))
static const int g_tkb_def[25] = {
    TKB2(VK_RBUTTON, VK_RETURN), TKB2(VK_SPACE, VK_BACK), VK_LBUTTON, 'E', 'C', TKB2(VK_MBUTTON, 'V'),
    'R', TKB2('Q', VK_XBUTTON1), 'F', VK_LSHIFT, VK_ESCAPE, VK_TAB,
    TKB2(VK_LEFT, '1'), TKB2(VK_UP, '2'), TKB2(VK_RIGHT, '3'), TKB2(VK_DOWN, 'T'),
    'A', 'W', 'D', 'S', 'J', 'I', 'L', 'K', VK_LCONTROL
};
static int g_tkb[25] = {
    TKB2(VK_RBUTTON, VK_RETURN), TKB2(VK_SPACE, VK_BACK), VK_LBUTTON, 'E', 'C', TKB2(VK_MBUTTON, 'V'),
    'R', TKB2('Q', VK_XBUTTON1), 'F', VK_LSHIFT, VK_ESCAPE, VK_TAB,
    TKB2(VK_LEFT, '1'), TKB2(VK_UP, '2'), TKB2(VK_RIGHT, '3'), TKB2(VK_DOWN, 'T'),
    'A', 'W', 'D', 'S', 'J', 'I', 'L', 'K', VK_LCONTROL
};
int nnpad_kb_vk(int idx) { return idx >= 0 && idx < 25 ? g_tkb[idx] : 0; }
int nnpad_kb_default_vk(int idx) { return idx >= 0 && idx < 25 ? g_tkb_def[idx] : 0; }
int nnpad_kb_set(int idx, int vk) {
    if (idx < 0 || idx >= 25) return 0;
    int k1 = vk & 0xff, k2 = (vk >> 8) & 0xff;
    if (!k1 && k2) { k1 = k2; k2 = 0; }
    if (k1 && k1 == k2) k2 = 0;
    g_tkb[idx] = k1 | (k2 << 8);
    return 1;
}
int nnpad_kb_is_default(void) {
    if (!g_mcam || g_minv || !g_mspin || fabsf(g_msens - 1.0f) >= 0.01f) return 0;
    for (int i = 0; i < 25; i++) if (g_tkb[i] != g_tkb_def[i]) return 0;
    return 1;
}
int nnpad_kb_reset(void) {
    memcpy(g_tkb, g_tkb_def, sizeof g_tkb);
    g_mcam = 1; g_msens = 1.0f; g_minv = 0; g_mspin = 1;
    return 1;
}
int prompts_control_type(void) { return g_ctrl_type; }
static uint32_t g_pad;
static int row_of(const char *key) { for (int i = 0; i < NROW; i++) if (!strcmp(k_rows[i].key, key)) return i; return -1; }
uint32_t nnhid_menu_pad(void) { return g_pad; }
int display_mouse_pixels(int *x, int *y) { *x = *y = -1; return 0; }
SHORT GetAsyncKeyState(int vk) { (void)vk; return 0; }

static char *slurp(const char *path) { FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); long z = ftell(f); fseek(f, 0, SEEK_SET); char *b = malloc((size_t)z + 1); size_t n = fread(b, 1, (size_t)z, f); fclose(f); b[n] = 0; return b; }      /* whole: graphics.ini is past 16 KB */
static void spit(const char *path, const char *s) { FILE *f = fopen(path, "wb"); fputs(s, f); fclose(f); }
static void save_bmp(const char *path, const uint8_t *px, int w, int h) {
    FILE *f = fopen(path, "wb");
    uint8_t head[54] = {'B', 'M'};
    uint32_t row = ((uint32_t)w * 3 + 3) & ~3u, size = 54 + row * (uint32_t)h, v;
    memcpy(head + 2, &size, 4); v = 54; memcpy(head + 10, &v, 4); v = 40; memcpy(head + 14, &v, 4); memcpy(head + 18, &w, 4); memcpy(head + 22, &h, 4); head[26] = 1; head[28] = 24;
    fwrite(head, 1, 54, f);
    uint8_t *r = calloc(1, row);
    for (int y = h - 1; y >= 0; y--) { for (int x = 0; x < w; x++) memcpy(r + x * 3, px + ((size_t)y * w + x) * 4, 3); fwrite(r, 1, row, f); }
    free(r); fclose(f);
}
static void panel(const char *dir, const char *name, int W, int H) {
    int r[4]; unsigned gen;
    assert(pcmenu_panel_size(W, H, r, &gen));
    assert(r[0] >= 0 && r[1] >= 0 && r[0] + r[2] <= W && r[1] + r[3] <= H && r[2] > 100 && r[3] > 100);
    uint8_t *px = malloc((size_t)r[2] * r[3] * 4);
    pcmenu_panel_read(px, r[2], r[3]);
    char path[300]; snprintf(path, sizeof path, "%s/%s.bmp", dir, name);
    save_bmp(path, px, r[2], r[3]);
    printf("panel %dx%d in a %dx%d window: %s\n", r[2], r[3], W, H, path);
    free(px);
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : "/tmp";
    char ini[300], buf[64];
    snprintf(ini, sizeof ini, "%s/graphics_test.ini", dir);
    mkdir(dir, 0755);
    /* a file of CRLF lines with comments, an unknown key, a key twice, no newline at the end */
    spit(ini, "; comment = not a key\r\nwindow = windowed\r\nvsync   =   auto   \r\nmystery = 7\r\naspect_ratio = 21:9\r\nhud_area = 16:9\r\n[section]\r\nvsync = clock\r\nresolution_scale = 1.0");
    setenv("MR_GRAPHICS_CONFIG", ini, 1);
    /* a value not in a row's list (v0.5.2's 1.4, a hand-edited 16:10): the nearest one that way; none: left / right stay */
    int rs = row_of("resolution_scale"), ws = row_of("size");
    const char *const want_rs[] = {"360p", "540p", "720p", "900p", "1080p", "1440p", "1800p", "4K"};
    assert(row_count(rs) == 8);
    for (int i = 0; i < 8; i++) assert(!strcmp(k_rows[rs].name[i], want_rs[i]));
    snprintf(g_raw[rs], sizeof g_raw[rs], "1.4");
    assert(!strcmp(k_rows[rs].val[nearest(rs, 1, 0)], "1.5") && !strcmp(k_rows[rs].val[nearest(rs, -1, 0)], "1.25"));
    snprintf(g_raw[rs], sizeof g_raw[rs], "9");
    assert(nearest(rs, 1, 0) == -1 && nearest(rs, 1, 1) == 0 && !strcmp(k_rows[rs].val[nearest(rs, -1, 0)], "3.0"));
    snprintf(g_raw[ws], sizeof g_raw[ws], "1280x800");
    assert(!strcmp(k_rows[ws].val[nearest(ws, -1, 0)], "1280x720") && !strcmp(k_rows[ws].val[nearest(ws, 1, 0)], "1600x900"));
    int vs = row_of("vsync");                              /* a number in a row of words: the ends, as before */
    snprintf(g_raw[vs], sizeof g_raw[vs], "1");
    assert(nearest(vs, 1, 0) == 0 && nearest(vs, -1, 0) == row_count(vs) - 1);
    g_raw[rs][0] = g_raw[ws][0] = g_raw[vs][0] = 0;
    assert(gfx_options()->present == 0);                   /* the last vsync line wins: clock */
    assert(gfx_ini_get("vsync", buf, sizeof buf) && !strcmp(buf, "clock"));
    assert(fabsf(gfx_options()->aspect_ratio - 21.0f / 9.0f) < 1e-5f && fabs(atof(getenv("RECOMPS_ASPECT")) - 21.0 / 9.0) < 1e-5);      /* <w>:<h>, handed on */
    assert(gfx_options()->hud_centre == 1 && !strcmp(getenv("RECOMPS_HUD_CENTRE"), "1"));
    assert(!gfx_ini_get("aspect", buf, sizeof buf));
    assert(gfx_option_set("vsync", "off") && gfx_options()->present == 2);
    char *s = slurp(ini);
    assert(!strcmp(s, "; comment = not a key\r\nwindow = windowed\r\nvsync   =   off   \r\nmystery = 7\r\naspect_ratio = 21:9\r\nhud_area = 16:9\r\n[section]\r\nvsync = off\r\nresolution_scale = 1.0"));
    free(s);
    assert(gfx_option_set("aspect", "stretch") && gfx_options()->aspect_stretch == 1);
    s = slurp(ini);
    assert(strstr(s, "resolution_scale = 1.0\r\naspect = stretch\r\n") && strstr(s, "mystery = 7\r\n"));
    free(s);
    assert(gfx_option_set("resolution_scale", "2.4") && gfx_options()->scale == 2.4f);
    assert(gfx_options()->cutscene_fps == 30 && !strcmp(getenv("MR_CUTSCENE_FPS"), "30"));
    assert(gfx_option_set("cutscene_fps", "60") && gfx_options()->cutscene_fps == 60 && !strcmp(getenv("MR_CUTSCENE_FPS"), "60"));
    assert(gfx_option_set("cutscene_fps", "30") && gfx_options()->cutscene_fps == 30 && !strcmp(getenv("MR_CUTSCENE_FPS"), "30"));
    /* issue 36: audio_output (next start) and volume (live, 0 .. 200 %) */
    assert(!gfx_options()->surround && gfx_options()->volume == 1.0f);
    assert(gfx_option_set("volume", "150") && gfx_options()->volume == 1.5f && gfx_option_set("volume", "999") && gfx_options()->volume == 2.0f);
    assert(gfx_option_set("volume", "100") && gfx_options()->volume == 1.0f);
    /* HDR's format and gamma are live too (nvn_vk_draw.c makes a new swapchain for a new format) */
    assert(gfx_option_set("hdr_format", "scrgb") && gfx_options()->hdr_scrgb == 1 && gfx_option_set("hdr_gamma", "srgb") && gfx_options()->hdr_srgb == 1);
    assert(gfx_option_set("hdr_format", "hdr10") && gfx_options()->hdr_scrgb == 0 && gfx_option_set("hdr_gamma", "2.2") && gfx_options()->hdr_srgb == 0);
    { int ao = row_of("audio_output"), vo = row_of("volume"); assert(ao >= 0 && row_count(ao) == 2 && k_rows[ao].apply == A_RESTART && vo >= 0 && row_count(vo) == 9 && k_rows[vo].apply == A_LIVE); }
    { int cf = row_of("cutscene_fps"); assert(cf >= 0 && row_count(cf) == 2 && !strcmp(k_rows[cf].val[0], "30") && !strcmp(k_rows[cf].val[1], "60")); }
    spit(ini, "window = windowed\nwidth = 1280\nheight = 720\nvsync = auto\nresolution_scale = 1.5\nanisotropic_filtering = 8\n");      /* LF file */
    assert(gfx_option_set("width", "1920") && gfx_option_set("height", "1080") && gfx_options()->width == 1920 && gfx_options()->height == 1080);
    s = slurp(ini);
    assert(!strcmp(s, "window = windowed\nwidth = 1920\nheight = 1080\nvsync = auto\nresolution_scale = 1.5\nanisotropic_filtering = 8\n"));
    free(s);
    /* opening from the pad: Start + Select together, not one of them and not the sticks */
    assert(pcmenu_gate(0, 0x30) == 0 && pcmenu_gate(0, 0) == 0 && pcmenu_gate(0, 1u << 10) == 0 && pcmenu_gate(0, 1u << 11) == 0 && !g_open);
    assert(pcmenu_gate(0, 0) == 0 && pcmenu_gate(0, 0xc00) == 1 && g_open);
    InterlockedExchange(&g_open, 0); Sleep(200);
    /* the menu's rows from that file; changes through the menu */
    menu_open("test");                              /* (its thread runs on with the stubs' idle input) */
    int vsr = row_of("vsync");
    assert(!strcmp(k_rows[rs].val[g_cur[rs]], "1.5"));
    assert(gfx_options()->aniso == 16 && gfx_options()->texture_lod_bias == -1.0f);      /* fixed: the file's anisotropic_filtering = 8 is not used */
    change(vsr, 1, 0); assert(gfx_options()->present == 4 && g_vsync_applied == 1 && (g_work & 2));      /* auto -> display */
    pcmenu_take_work(); change(rs, 1, 0); assert(row_restart(rs) && !(g_work & 4));      /* 1.5 -> 2.0: applies when the panel closes */
    change(rs, 1, 0); change(rs, 1, 0); assert(g_cur[rs] == 7);              /* 3.0, the last: right stops there */
    change(rs, 1, 1); assert(g_cur[rs] == 0);              /* A goes round */
    /* aspect: keep <-> stretch is live, switching to wide applies at the next start */
    int asr = row_of("aspect");
    assert(asr >= 0 && !row_restart(asr));
    change(asr, 1, 0); assert(!strcmp(k_rows[asr].val[g_cur[asr]], "stretch") && gfx_options()->aspect_stretch == 1 && !row_restart(asr));
    change(asr, 1, 0); assert(!strcmp(k_rows[asr].val[g_cur[asr]], "wide") && gfx_options()->aspect_stretch == 0 && row_restart(asr));
    change(asr, -1, 0); change(asr, -1, 0); assert(!strcmp(k_rows[asr].val[g_cur[asr]], "keep") && !row_restart(asr));
    /* aspect_ratio: 16:9 / auto (others from graphics.ini), applies at next start */
    int arr = row_of("aspect_ratio");
    assert(arr >= 0 && row_count(arr) == 2 && !strcmp(k_rows[arr].val[g_cur[arr]], "16:9") && !row_restart(arr));
    set_value(arr, 1); assert(!strcmp(k_rows[arr].val[g_cur[arr]], "auto") && row_restart(arr));
    set_value(arr, 0); assert(!strcmp(k_rows[arr].val[g_cur[arr]], "16:9") && !row_restart(arr));
    /* shadow_scale: 1x / 2x / 4x, applies when panel closes (A_SCALE) */
    int shr = row_of("shadow_scale");
    assert(shr >= 0 && row_count(shr) == 3 && gfx_options()->shadow_scale == 1.0f && !row_restart(shr));
    change(shr, 1, 0); assert(gfx_options()->shadow_scale == 2.0f && row_restart(shr));
    change(shr, 1, 0); assert(gfx_options()->shadow_scale == 4.0f && row_restart(shr));
    set_value(shr, 0); assert(gfx_options()->shadow_scale == 1.0f && !row_restart(shr));
    /* ambient_occlusion (issue #90): off / on, applies live (gfx_option_set's copy into the running options) */
    int aor = row_of("ambient_occlusion");
    assert(aor >= 0 && row_count(aor) == 2 && gfx_options()->ambient_occlusion == 0 && !row_restart(aor));
    change(aor, 1, 0); assert(gfx_options()->ambient_occlusion == 1 && !row_restart(aor) && gfx_ini_get("ambient_occlusion", buf, sizeof buf) && !strcmp(buf, "on"));
    set_value(aor, 0); assert(gfx_options()->ambient_occlusion == 0);
    /* hud_area: live toggle between Centered (16:9) and Full screen */
    int hdr_row = row_of("hud_area");
    assert(hdr_row >= 0 && !strcmp(k_rows[hdr_row].val[g_cur[hdr_row]], "screen") && gfx_options()->hud_centre == 0 && !row_restart(hdr_row));
    change(hdr_row, -1, 0); assert(!strcmp(k_rows[hdr_row].val[g_cur[hdr_row]], "16:9") && gfx_options()->hud_centre == 1 && !row_restart(hdr_row));
    change(hdr_row, 1, 0); assert(!strcmp(k_rows[hdr_row].val[g_cur[hdr_row]], "screen") && gfx_options()->hud_centre == 0 && !row_restart(hdr_row));
    /* upscaler, sharpness, frame_generation, frame_time_overlay, language, frame_rate */
    int ur = row_of("upscaler"), sr = row_of("sharpness"), fgr = row_of("frame_generation"), fgt = row_of("frame_generator"), fgh = row_of("frame_generation_hud");
    int po = row_of("frame_time_overlay"), lr = row_of("language"), fr = row_of("frame_rate");
    assert(ur >= 0 && row_count(ur) == 21 && sr >= 0 && fgr >= 0 && fgt >= 0 && fgh >= 0 && po >= 0 && lr >= 0 && row_count(lr) == 15 && fr >= 0 && row_count(fr) == 8);
    change(ur, 1, 0); assert(gfx_options()->upscaler == 1 && row_restart(ur));
    set_value(ur, 6); assert(gfx_options()->upscaler == 6);
    set_value(ur, 11); assert(gfx_options()->upscaler == 11);
    set_value(ur, 20); assert(gfx_options()->upscaler == 20 && !strcmp(val_name(ur), "XeSS Ultra Performance"));      /* XeSS: the last of the 21 values */
    set_value(ur, 0); assert(gfx_options()->upscaler == 0);
    change(sr, 1, 0); assert(fabsf(gfx_options()->sharpness - 0.2f) < 1e-5f && !row_restart(sr));
    set_value(sr, 0); assert(gfx_options()->sharpness == 0.0f);
    change(fgr, 1, 0); assert(gfx_options()->frame_gen == 1 && !row_restart(fgr));
    change(fgt, 1, 0); assert(gfx_options()->frame_gen == 2 && !row_restart(fgt));
    change(fgh, 1, 0); assert(gfx_options()->frame_gen_no_hud == 1 && !row_restart(fgh));
    set_value(fgr, 0); set_value(fgt, 0); set_value(fgh, 0);
    change(po, 1, 0); assert(gfx_options()->overlay == 1 && !row_restart(po));
    set_value(po, 0); assert(gfx_options()->overlay == 0);
    change(lr, 1, 0); assert(!strcmp(k_rows[lr].val[g_cur[lr]], "en-US") && row_restart(lr));
    set_value(lr, 0); assert(!strcmp(k_rows[lr].val[g_cur[lr]], "auto") && !row_restart(lr));
    g_sel = rs; g_ver++;
    panel(dir, "pcmenu_1280x720", 1280, 720);
    panel(dir, "pcmenu_3840x2160", 3840, 2160);
    g_sel = vsr; g_ver++;
    panel(dir, "pcmenu_1920x1080", 1920, 1080);
    /* page 0's tabs: Graphics and Controls (Quit on both); one row size on every page, and a longer page scrolls */
    int row_h0;
    {
        int bp = row_of("button_prompts"), qr = row_of("quit"), wr = row_of("window");
        assert(g_sec == 0 && row_on(vsr) && !row_on(bp) && row_on(qr));
        sec_go(1); g_ver++;
        assert(g_sec == 1 && g_page == 0 && g_sel == bp && !row_on(vsr) && row_on(qr));
        int dz = row_of("deadzone");                       /* controllers.ini's [general] deadzone, 0 .. 50 % */
        assert(dz >= 0 && row_on(dz) && row_count(dz) == 11 && !strcmp(k_rows[dz].val[g_cur[dz]], "0.10"));
        change(dz, 1, 0); assert(!strcmp(g_deadzone, "0.15") && !row_restart(dz));
        set_value(dz, 2); assert(!strcmp(g_deadzone, "0.10"));
        panel(dir, "pcmenu_tab_controls_1280x720", 1280, 720);
        row_h0 = g_row_h;
        assert(g_scroll == 0 && !g_bar_n);
        sec_go(0); assert(g_sec == 0 && g_sel == wr);
        g_sel = qr; g_ver++;
        panel(dir, "pcmenu_scroll_1280x720", 1280, 720);
        assert(g_row_h == row_h0 && g_scroll > 0 && g_row_y[wr] < 0 && g_row_y[qr] >= 0 && g_bar_n > g_vis);
        g_sel = wr; g_ver++;
        panel(dir, "pcmenu_1280x720", 1280, 720);
        assert(g_scroll == 0);
        /* HDR on: its format, white, peak and gamma rows appear on the Graphics tab, and the list still scrolls to them */
        int hr = row_of("hdr"), hf = row_of("hdr_format"), hg = row_of("hdr_gamma");
        assert(hf == hr + 1 && hg >= 0 && row_on(hr) && !row_on(hf) && !row_on(hg));
        g_hdr_on = 1;
        assert(row_on(hf) && row_on(row_of("hdr_paper_white")) && row_on(row_of("hdr_peak")) && row_on(hg));
        g_sel = hg; g_ver++;
        panel(dir, "pcmenu_hdr_1280x720", 1280, 720);
        assert(g_row_y[hg] >= 0 && g_row_h == row_h0);
        change(hf, 1, 0); assert(gfx_options()->hdr_scrgb == 1 && !row_restart(hf));
        set_value(hf, 0); assert(gfx_options()->hdr_scrgb == 0);
        Sleep(60);                                         /* the menu's thread sees HDR go off: the chosen row steps back to a shown one */
        g_hdr_on = 0; Sleep(80);
        assert(row_on(g_sel) && g_sel == hr);
        /* scRGB on a driver without it leaves HDR off: the format row stays, the way back to HDR10 */
        set_value(hf, 1); assert(row_on(hf) && !row_on(hg));
        g_sel = hf; g_ver++;
        set_value(hf, 0); assert(!row_on(hf));
        Sleep(80); assert(g_sel == hr);                     /* HDR10 picked back with HDR still off: the format row hides, the choice steps back to HDR */
        g_sel = wr; g_ver++;
    }
    /* Controls subpage: open, cycle Preset, capture a button via pad with swap-on-conflict, return to page 0 */
    {
        int ctr = row_of("controls"), pr = row_of("bind_preset"), dr = row_of("bind_dodge"), jr = row_of("bind_jump");
        int lockr = row_of("bind_lock"), wepr = row_of("bind_weapon");
        assert(ctr >= 0 && pr >= 0 && dr >= 0 && jr >= 0 && lockr >= 0 && wepr >= 0);
        assert(activate(ctr, 1) == 1 && g_page == 1 && g_sel == pr);
        assert(!g_bind_on && !strcmp(val_name(pr), "Game (Type B)"));
        /* Type B (from Game's setting): Lock-On = R, Weapon Set = ZL */
        assert(g_cur[lockr] == RB_R && g_cur[wepr] == RB_ZL);
        /* Preset: Game -> Type A (Lock-On = ZL, Weapon Set = R) -> Type B -> Type C */
        change(pr, 1, 0); assert(g_bind_on && g_cur[pr] == 1 && g_cur[dr] == RB_ZR && g_cur[lockr] == RB_ZL && g_cur[wepr] == RB_R);
        change(pr, 1, 0); assert(g_cur[pr] == 2 && g_cur[lockr] == RB_R && g_cur[wepr] == RB_ZL);
        change(pr, 1, 0); assert(g_cur[pr] == 3 && g_cur[dr] == RB_R && g_cur[lockr] == RB_L && g_cur[wepr] == RB_ZR);
        /* Reset to Type A, then arm capture on Dodge and press B on the pad -> swaps Dodge(ZR) <-> Jump(B) */
        set_value(pr, 1); assert(g_cur[dr] == RB_ZR && g_cur[jr] == RB_B);
        AcquireSRWLockExclusive(&g_lock);
        g_sel = dr; activate(dr, 1); g_ver++;
        ReleaseSRWLockExclusive(&g_lock);
        assert(g_cap == dr);
        g_pad = 0; Sleep(40);                              /* arm (all buttons released) */
        g_pad = 1u << RB_B; Sleep(60);                     /* press B */
        g_pad = 0;
        assert(g_cap == -1 && g_cur[dr] == RB_B && g_cur[jr] == RB_ZR && g_cur[pr] == -1 && !strcmp(val_name(pr), "Custom"));
        assert(g_bind_on && g_bind[RB_ZR] == RB_B && g_bind[RB_B] == RB_ZR);
        g_sel = dr; g_ver++;
        panel(dir, "pcmenu_controls_1280x720", 1280, 720);
        assert(g_row_h == row_h0);                         /* the same row size as page 0's */
        /* Reset Preset back to Game's setting and return to page 0 */
        set_value(pr, 0); assert(!g_bind_on && g_cur[pr] == 0);
        sec_go(0);
        page_go(0, 1); assert(g_page == 0 && g_sec == 1 && g_sel == ctr);      /* back from the page: the Controls tab */
    }
    /* Keyboard & Mouse secondary page: open, mouse settings, primary/secondary capture with menu-key preservation, scroll, reset */
    {
        int kbr = row_of("kb_controls"), rsr = row_of("kb_reset");
        int mcam = row_of("mouse_camera"), msens = row_of("mouse_sensitivity"), minv = row_of("mouse_invert_y"), mspin = row_of("mouse_spin");
        int kick = row_of("kb_kick"), dodge = row_of("kb_dodge"), jump = row_of("kb_jump"), move_u = row_of("kb_move_u");
        int kblock = row_of("kb_lock"), kbweap = row_of("kb_weapon");
        assert(kbr >= 0 && rsr >= 0 && mcam >= 0 && msens >= 0 && minv >= 0 && mspin >= 0 && kick >= 0 && dodge >= 0 && jump >= 0 && move_u >= 0 && kblock >= 0 && kbweap >= 0);
        assert(k_rows[kblock].slot == RB_ZL && k_rows[kbweap].slot == RB_R);
        assert(g_tkb[RB_ZL] == 'F' && g_tkb[RB_R] == TKB2('Q', VK_XBUTTON1));
        assert(activate(kbr, 1) == 1 && g_page == 2 && g_sel == rsr);
        /* Mouse camera settings */
        change(msens, 1, 0); assert(fabsf(g_msens - 1.25f) < 0.01f && !nnpad_kb_is_default());
        change(minv, 1, 0); assert(g_minv == 1);
        change(mspin, -1, 0); assert(g_mspin == 0);
        change(mcam, -1, 0); assert(g_mcam == 0);
        /* Capture Mouse 2 on Dodge Primary -> swaps with Kick/Confirm Primary (Mouse 2 <-> LShift) while preserving Kick/Confirm Secondary (Enter)! */
        AcquireSRWLockExclusive(&g_lock);
        g_sel = dodge; g_kb_col = 0; activate(dodge, 1); g_ver++;
        ReleaseSRWLockExclusive(&g_lock);
        assert(g_cap == dodge && g_cap_col == 0);
        g_any_vk = 0; Sleep(40);                           /* arm */
        g_any_vk = VK_RBUTTON; Sleep(60);                  /* press Mouse 2 */
        g_any_vk = 0; Sleep(40);                           /* release -> clears g_cap_cool */
        assert(g_cap == -1 && !g_cap_cool);
        assert(g_tkb[RB_ZR] == VK_RBUTTON && g_tkb[RB_A] == TKB2(VK_LSHIFT, VK_RETURN));
        /* Assign Mouse 5 to Jump/Back Secondary? No, verify Jump/Back still has Space + Backspace, then clear Secondary on Kick/Confirm */
        assert(g_tkb[RB_B] == TKB2(VK_SPACE, VK_BACK));
        AcquireSRWLockExclusive(&g_lock);
        g_sel = dodge; g_kb_col = 0; g_ver++;
        ReleaseSRWLockExclusive(&g_lock);
        panel(dir, "pcmenu_kb_top_1280x720", 1280, 720);
        /* Self-swap Kick/Confirm Primary (LShift) <-> Secondary (Enter), then clear Secondary */
        kb_assign(RB_A, 0, VK_RETURN);
        assert(g_tkb[RB_A] == TKB2(VK_RETURN, VK_LSHIFT));
        kb_assign(RB_A, 1, 0);
        assert(g_tkb[RB_A] == VK_RETURN);
        /* Scroll down to Movement / Camera keys and render screenshot */
        AcquireSRWLockExclusive(&g_lock);
        g_sel = move_u; g_kb_col = 0; scroll_ensure(g_vis); g_ver++;
        ReleaseSRWLockExclusive(&g_lock);
        assert(g_scroll > 0);
        panel(dir, "pcmenu_kb_scroll_1280x720", 1280, 720);
        /* Reset to defaults requires two activations (confirm) */
        assert(activate(rsr, 1) == 1 && g_kb_reset_ask == 1 && !nnpad_kb_is_default());
        assert(activate(rsr, 1) == 1 && g_kb_reset_ask == 0 && nnpad_kb_is_default());
        assert(g_tkb[RB_A] == TKB2(VK_RBUTTON, VK_RETURN) && g_tkb[RB_ZR] == VK_LSHIFT && g_mcam == 1 && g_minv == 0 && g_mspin == 1 && fabsf(g_msens - 1.0f) < 0.01f);
        /* Return to Page 0 focuses Keyboard & mouse row */
        page_go(0, 2); assert(g_page == 0 && g_sec == 1 && g_sel == kbr);
    }
    /* closing: every player reads an idle pad until that player has let go (player 2 = a keyboard holding Esc = Plus) */
    InterlockedExchange(&g_open, 0); Sleep(200);           /* the menu's thread ends: what it does at a close */
    assert(g_release == 0xff && !g_guest_frozen && (g_work & 4) && !row_restart(rs));
    pcmenu_take_work();
    assert(pcmenu_gate(1, 1u << 10) == 1);                 /* player 2 still holds Plus: not given */
    assert(pcmenu_gate(0, 0) == 0);                        /* player 1 let go: its input is back at once */
    assert(pcmenu_gate(1, 1u << 10) == 1);                 /* player 1's release does not free player 2 */
    assert(pcmenu_gate(1, 0) == 0 && pcmenu_gate(1, 1u << 10) == 0);      /* let go, then a new press reaches the game */
    assert(pcmenu_gate(0, 1u << 0) == 0);
    /* performance overlay (kind 2, issue #26): renders opaque top-right pixels, updates on 1 Hz text & resize, no ghosting */
    {
        int r[4], r2[4];
        unsigned g1 = 0, g2 = 0, g3 = 0;
        assert(pcmenu_kind() == 0 && !pcmenu_panel_size(1280, 720, r, &g1));
        assert(gfx_option_set("frame_time_overlay", "on") && gfx_options()->overlay == 1);
        assert(pcmenu_kind() == 0);                        /* still 0 until display.c reports the first second */
        pcmenu_perf(60, 16.67, 0);
        assert(pcmenu_kind() == 2);
        assert(pcmenu_panel_size(1280, 720, r, &g1) == 2);
        assert(r[0] > 0 && r[1] > 0 && r[2] > 0 && r[3] > 0 && r[0] + r[2] <= 1280 && r[1] + r[3] <= 720);
        uint8_t *px = malloc((size_t)r[2] * r[3] * 4);
        assert(px != NULL);
        pcmenu_panel_read(px, r[2], r[3]);
        /* every pixel must have opaque alpha (255) and interior background pixels must match C_SKY0 cleanly */
        int bright = 0;
        for (int i = 0; i < r[2] * r[3]; i++) {
            assert(px[i * 4 + 3] == 255);
            if (px[i * 4 + 0] > 180 && px[i * 4 + 1] > 180 && px[i * 4 + 2] > 180) bright++;
        }
        assert(bright > 20);                               /* text glyphs actually rendered */
        assert(px[((size_t)2 * r[2] + 1) * 4 + 0] == C_SKY0.b && px[((size_t)2 * r[2] + 1) * 4 + 1] == C_SKY0.g && px[((size_t)2 * r[2] + 1) * 4 + 2] == C_SKY0.r);
        /* poison g_px and redraw with updated text: no uninitialized/previous-frame bleed */
        memset(g_px, 0xAA, (size_t)g_pw * g_ph * 4);
        pcmenu_perf(59, 16.95, 0);
        assert(pcmenu_panel_size(1280, 720, r2, &g2) == 2 && g2 != g1);
        uint8_t *px2 = malloc((size_t)r2[2] * r2[3] * 4);
        assert(px2 != NULL);
        pcmenu_panel_read(px2, r2[2], r2[3]);
        assert(px2[((size_t)2 * r2[2] + 1) * 4 + 0] == C_SKY0.b && px2[((size_t)2 * r2[2] + 1) * 4 + 1] == C_SKY0.g && px2[((size_t)2 * r2[2] + 1) * 4 + 2] == C_SKY0.r && px2[((size_t)2 * r2[2] + 1) * 4 + 3] == 255);
        { char ppath[300]; snprintf(ppath, sizeof ppath, "%s/pcmenu_perf_1280x720.bmp", dir); save_bmp(ppath, px2, r2[2], r2[3]); }
        /* resize repositions to top-right of new window size and bumps gen */
        assert(pcmenu_panel_size(1920, 1080, r2, &g3) == 2 && g3 != g2 && r2[0] > r[0] && r2[0] + r2[2] <= 1920);
        free(px); free(px2);
        pcmenu_perf(59, 16.67, 60); assert(!strcmp(g_perf, "119(59) fps  16.7 ms"));      /* frame generation: on screen (the game's own) */
        assert(gfx_option_set("frame_time_overlay", "off") && gfx_options()->overlay == 0);
        assert(pcmenu_kind() == 0 && !pcmenu_panel_size(1920, 1080, r2, &g3));
    }
    /* a new version over a player's file: its comments and keys, the player's values and keys, the old file kept */
    char old[320], bak[330];
    snprintf(old, sizeof old, "%s/graphics_old.ini", dir); snprintf(bak, sizeof bak, "%s.bak", old);
    const char *player = "; my note\r\n;   The small \"PC SETTINGS  F1 L3 + R3\" note\r\nvsync = off\r\nVSYNC = on\r\nmystery = 7\r\nwindow=borderless\r\nanisotropic_filtering = 8";
    remove(old);
    assert(gfx_ini_refresh(old) == 0);                     /* no file: nothing to do */
    spit(old, player);
    assert(gfx_ini_refresh(old) == 1);
    s = slurp(old);
    assert(!strstr(s, "L3 + R3") && !strstr(s, "my note"));
    assert(strstr(s, "\r\nvsync = on\r\n") && strstr(s, "\r\nwindow = borderless\r\n") && strstr(s, "\r\nanisotropic_filtering = 8\r\n"));      /* the last line with a key won */
    assert(strstr(s, "\r\nhdr = auto\r\n") && strstr(s, "\r\n\r\nmystery = 7\r\n") && !strcmp(slurp(bak), player));
    assert(gfx_ini_refresh(old) == 0 && !strcmp(slurp(old), s));      /* once */
    spit(old, "; my note\r\n"); { FILE *f = fopen(old, "ab"); fputs(s, f); fclose(f); }
    assert(gfx_ini_refresh(old) == 0 && strstr(slurp(old), "my note"));      /* the player's comment stays while the defaults stand */
    s = slurp("config/graphics.ini");                      /* the shipped file: LF, and nothing to do at a new install's first start */
    assert(!strstr(s, "\r\n"));
    spit(old, s);
    assert(gfx_ini_refresh(old) == 0);
    { char *d = strstr(s, "\nvsync = auto\n") + 1; memmove(d, d + 13, strlen(d + 13) + 1); }      /* a key gone: LF stays */
    spit(old, s);
    assert(gfx_ini_refresh(old) == 1 && !strstr(slurp(old), "\r\n") && strstr(slurp(old), "\nvsync = auto\n"));
    printf("pcmenu self-test: all checks passed\n");
    return 0;
}
