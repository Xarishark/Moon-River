/* Track O (options), first set: config\graphics.ini. See gfx_options.c and plan\phases\O1_options.md. */
#ifndef GFX_OPTIONS_H
#define GFX_OPTIONS_H
typedef struct {
    char path[260];
    int renderer;            /* 0 Vulkan (default), 1 OpenGL                               env MR_RENDERER=vk|gl wins */
    int window_mode;         /* 0 windowed, 1 borderless (desktop size), 2 fullscreen (borderless, topmost, covering the monitor) */
    int width, height;       /* client size of the windowed mode */
    int present;             /* 0 clock (mailbox, else immediate, paced by our 60 Hz clock), 1 vsync on (fifo), 2 vsync off (immediate), 3 mailbox;   env MR_VK_PRESENT wins */
    char gpu[64];            /* "" = discrete first; an index of the printed list, or a part of the device name   env MR_VK_DEVICE wins */
    float scale;             /* internal resolution scale asked for (Vulkan: nvn_vk_draw.c rs_scale, 0.25 .. 2.0 since PR #8 (stephenjayakar); env MR_VK_SCALE wins) */
    int handheld;            /* 1: the game is told it runs handheld = it makes its own 1280x720 render targets instead of 1920x1080 */
    int aniso;               /* 0 = the game's own value; 2, 4, 8, 16 = at least that on samplers that filter between mip levels */
    int overlay;             /* 1: frame time in the title bar and a "frame-time:" log line every second */
    int shader_skip;         /* shader_wait: 0 hold (a draw waits for its shader or pipeline: the frame is late), 1 skip (near a fight the draw is left out until they are ready; nvn_vk_m4.c skip_on; env MR_VK_NOHOLD wins) */
    int bc7_textures;       /* #54: 1 (default) = textures from `mrbuild textures`' pack where it has them (nvn_gl.c pack_on); env MR_BC7_TEXTURES wins */
    int profile;            /* 0 custom (the keys as written), 1 low: scale, aniso and present are set by the profile (gfx_options.c) */
    int shader_prepare;     /* track V session 14 (appended: older objects keep their offsets): 0 first_run (the game is held at its first frame until every shader of the game's data is prepared, once per GPU + driver), 1 background (as before), 2 off;  env MR_VK_PREPARE wins */
    int aspect_stretch;     /* [Recomps#1] aspect = keep (0, default: the picture keeps its shape, black bars on a wider or taller
                               window, e.g. an ultrawide monitor) | stretch (1: it fills the window); nvn_vk_draw.c present (Vulkan) */
    int frame_rate;         /* [Recomps#1] frame_rate = 30 .. 960 (default 60): paced there, keeping real time */
    int hdr;                /* [Recomps#1] hdr = auto (0: HDR output while Windows HDR is on for the window's monitor) | off (1) | on (2: always);
                               nvn_vk_draw.c hdr_* (Vulkan on Windows; finding 147) */
    int hdr_scrgb;          /* [Recomps#1] hdr_format = hdr10 (0: 10-bit PQ, BT.2020) | scrgb (1: 16-bit floating point, linear) */
    float hdr_paper_white;  /* [Recomps#1] hdr_paper_white: the game's white in nits (80 .. 1000); 0 = auto: Windows' SDR content brightness */
    int hdr_srgb;           /* [Recomps#1] hdr_gamma = 2.2 (0: the game's values read as an SDR monitor shows them) | srgb (1: as Windows shows SDR apps) */
    float texture_lod_bias; /* [moonriver] the mip bias, -1 (0 = the game's own; no key since 2026-11-10); added to every sampler that uses
                             * mip maps (nvn_vk_draw.c sampler_get); env MR_TEXTURE_LOD_BIAS wins */
    int model_lod_high;     /* [moonriver] model_lod = game (0) | highest (1); game_shim_eh.c h_model_lod through MR_MODEL_LOD */
    int no_film_grain;      /* [moonriver] film_grain = on (the game's own) | off; nvn_vk_m4.c stage_fx */
    int no_deband;          /* [moonriver] issue #74: deband = on (default) | off; nvn_vk_draw.c deband_want (env MR_DEBAND wins) */
    int ambient_occlusion;  /* [moonriver] issue #90: ambient_occlusion = off (0, default) | on (1); nvn_vk_ao.c ao_want (env MR_AO wins) */
    float aspect_ratio;     /* [moonriver] aspect_ratio = 16:9 (0: the game's own) | auto (-1: the window's shape, gfx_aspect_window) | <w>:<h>: the shape of the game's screen, at the next start; handed on as
                             * RECOMPS_ASPECT (game_shim_eh.c, r2_imports.c, nvn_vk_draw.c rs_xstretch), which wins when set */
    int hud_centre;         /* [moonriver] hud_area = screen (0: wider than 16:9 the HUD's corners go to the screen's edges) | 16:9 (1: kept in the middle);
                             * handed on as RECOMPS_HUD_CENTRE=1 (game_shim_eh.c h_ui_element) */
    int upscaler;           /* [moonriver] issue 118: upscaler = off (0) | fsr3..fsr3_ultra_performance (1..5) | dlaa..dlss_ultra_performance (6..10) | fsr4..fsr4_ultra_performance (11..15) | xess..xess_ultra_performance (16..20); env MR_UPSCALER wins */
    float sharpness;        /* [moonriver] sharpness = 0 .. 100 in the file, 0 .. 1 here; 0 = off. RCAS sharpening after the upscaler (nvn_vk_fsr.c); env MR_SHARPNESS wins */
    int frame_gen_no_hud;   /* [moonriver] frame_generation_hud = on | off: off = generator is not given the picture without the HUD (nvn_vk_fg.c fg_draw) */
    int frame_gen_on, frame_gen_kind;      /* [moonriver] the file's frame_generation = off | on and frame_generator = fsr (1) | dlss (2) */
    int frame_gen;          /* [moonriver] what runs: 0 off | 1 fsr | 2 dlss (nvn_vk_fg.c); env MR_FRAMEGEN = off | on | fsr | dlss | test (3) wins */
    float hdr_peak;         /* [moonriver] hdr_peak: the scene's brightest parts in nits with HDR on (80 .. 10000); 0 = auto (nvn_vk_draw.c hdr_var) */
    int wide_width;         /* [Recomps#1] aspect = wide: the game's render width on an ultrawide monitor (0 = 16:9) */
    int wide_height;        /* [moonriver] aspect = wide: the game's render height on a taller monitor such as 16:10 (0 = 720) */
    float shadow_scale;     /* [moonriver] shadow_scale = 1 .. 4 (default 1.0): Bayonetta 2's 1024x2048 shadow map multiplier (Vulkan; env MR_SHADOW_SCALE wins) */
    char language[16];      /* [moonriver] language = auto ("") or a language code (en-US, fr, ...); env MR_LANGUAGE wins (nnmisc.c) */
    int cutscene_fps;       /* [moonriver] cutscene_fps = 30 (default) | 60: real-time cutscenes in Bayonetta 2's 60 fps mode (game_shim_eh.c via MR_CUTSCENE_FPS) */
    int surround;           /* [moonriver] issue 36: audio_output = stereo (0) | surround (1: the game's own 5.1 mix goes to the device, nnaudio.c); at the next start; env MR_AUDIO_CHANNELS wins */
    float volume;           /* [moonriver] issue 36: volume = 0 .. 200 in the file, 0 .. 2 here (1 = the game's own level; above it loud passages can clip); live (nnaudio.c convert) */
} GfxOptions;
const GfxOptions *gfx_options(void);      /* any thread; read once (the file is written with defaults when it does not exist) */
int gfx_pace_rate(void);                  /* [Recomps#1] the rate display.c paces the game at: frame_rate (30 .. 960; MR_PACE_120=0 above 60: 60) */
int gfx_ini_refresh(const char *path);                   /* [moonriver] a new version's comments and keys in the player's file, values kept; 1 = rewritten */
void gfx_aspect_window(int w, int h);     /* [moonriver] aspect_ratio = auto: the window's client size, before the game starts (display.c) */
int gfx_ini_get(const char *key, char *out, size_t n);      /* [moonriver] graphics.ini's value of a key as the reader sees it; 0 = not in the file */
int gfx_option_set(const char *key, const char *val);     /* [moonriver] rewrite the key in graphics.ini (comments and other keys kept), take over the live keys; 0 = not written */
#endif
