#include "wm.h"

#include <string.h>
#include <util/font12x16.h>

#include "logo.h"

#define LOG_TAG "wm"
#include <util/log.h>

#define FADE_IN_MS 900U
#define FADE_OUT_MS 600U
#define DESKTOP_FADE_MS 500U
#define GIVE_UP_MS 30000U
#define PANEL_WAIT_MS 3000U
#define LOGO_LIFT 90
#define WORD_SCALE 3
#define WORD_BELOW 28
#define STATUS_BELOW 32
#define BAR_BELOW 18
#define BAR_W 240
#define BAR_H 18
#define CHUNK_W 10
#define CHUNK_GAP 2
#define CHUNKS 5
#define SWEEP_MS 1600U
#define COL_BG 0x000000U
#define COL_STATUS 0x8b98a5U

bool g_booting = true;

static uint64_t g_start;
static uint64_t g_now;
static uint64_t g_finish_at;
static uint64_t g_fade_out_at;
static uint64_t g_desktop_at;
static uint32_t g_fade;
static int32_t g_sweep;
static char g_status[WM_TITLE_MAX] = "Starting zuzuOS";

static Rect LogoRect(void)
{
    return (Rect){(g_screen_w - LOGO_W) / 2, (g_screen_h - LOGO_H) / 2 - LOGO_LIFT, LOGO_W, LOGO_H};
}

static Rect WordRect(void)
{
    Rect logo = LogoRect();
    int32_t w = 6 * FONT_GLYPH_W * WORD_SCALE;
    return (Rect){(g_screen_w - w) / 2, logo.y + logo.h + WORD_BELOW, w, FONT_GLYPH_H * WORD_SCALE};
}

static Rect StatusRect(void)
{
    Rect word = WordRect();
    return (Rect){0, word.y + word.h + STATUS_BELOW, g_screen_w, FONT_GLYPH_H};
}

static Rect BarRect(void)
{
    Rect status = StatusRect();
    return (Rect){(g_screen_w - BAR_W) / 2, status.y + status.h + BAR_BELOW, BAR_W, BAR_H};
}

static uint16_t Faded(uint32_t rgb) { return Lerp565(COL_BG, rgb, (int32_t)g_fade, 255); }

static void BigText(Rect clip, int32_t x, int32_t y, const char *s, uint32_t rgb)
{
    uint16_t c = Faded(rgb);
    for (; *s; s++, x += FONT_GLYPH_W * WORD_SCALE) {
        const uint16_t *glyph = FONT12X16[(uint8_t)*s - FONT_FIRST_CHAR];
        for (int32_t gy = 0; gy < FONT_GLYPH_H; gy++) {
            for (int32_t gx = 0; gx < FONT_GLYPH_W; gx++) {
                if ((glyph[gy] >> (FONT_GLYPH_W - 1 - gx)) & 1U)
                    Fill(clip,
                         (Rect){x + (gx * WORD_SCALE), y + (gy * WORD_SCALE), WORD_SCALE,
                                WORD_SCALE},
                         c);
            }
        }
    }
}

static void PaintBar(Rect clip)
{
    Rect bar = BarRect();
    uint16_t shadow = Faded(g_theme.shadow);
    uint16_t light = Faded(g_theme.light);
    Fill(clip, (Rect){bar.x, bar.y, bar.w - 1, 1}, shadow);
    Fill(clip, (Rect){bar.x, bar.y, 1, bar.h - 1}, shadow);
    Fill(clip, (Rect){bar.x, bar.y + bar.h - 1, bar.w, 1}, light);
    Fill(clip, (Rect){bar.x + bar.w - 1, bar.y, 1, bar.h}, light);

    Rect inner = {bar.x + 2, bar.y + 2, bar.w - 4, bar.h - 4};
    Rect lane = RectIntersect(clip, inner);
    uint16_t chunk = Faded(g_theme.accent);
    int32_t pitch = CHUNK_W + CHUNK_GAP;
    for (int i = 0; i < CHUNKS; i++) {
        Rect c = {inner.x + g_sweep + (i * pitch), inner.y, CHUNK_W, inner.h};
        Fill(lane, c, chunk);
    }
}

static bool PanelShown(void)
{
    for (int i = 0; i < (int)WM_MAX_WINDOWS; i++) {
        if (WinVisible(&g_win[i]) && g_win[i].layer == WM_LAYER_PANEL)
            return true;
    }
    return false;
}

static void DamageContent(void)
{
    Damage(LogoRect());
    Damage(WordRect());
    Damage(StatusRect());
    Damage(BarRect());
}

static void FadeOut(void)
{
    if (!g_fade_out_at)
        g_fade_out_at = g_now ? g_now : 1;
}

void SplashFinish(void)
{
    if (g_booting && !g_finish_at)
        g_finish_at = g_now ? g_now : 1;
}

void SplashStart(uint64_t now)
{
    g_start = now;
    g_now = now;
    DamageAll();
}

bool SplashTick(uint64_t now)
{
    if (!g_booting) {
        if (!g_desktop_at)
            return false;
        uint64_t in = now - g_desktop_at;
        if (in >= DESKTOP_FADE_MS) {
            g_desktop_at = 0;
            ComposeSetBrightness(255U);
            return false;
        }
        ComposeSetBrightness((uint32_t)(in * 255U / DESKTOP_FADE_MS));
        return true;
    }
    g_now = now;
    if (!g_fade_out_at) {
        if (g_finish_at && (PanelShown() || now - g_finish_at >= PANEL_WAIT_MS)) {
            FadeOut();
        } else if (now - g_start >= GIVE_UP_MS) {
            LOG_WARN(LOG_TAG, "boot never finished, showing the desktop");
            FadeOut();
        }
    }

    uint32_t fade = now - g_start >= FADE_IN_MS ? 255U
                                                : (uint32_t)((now - g_start) * 255U / FADE_IN_MS);
    if (g_fade_out_at) {
        uint64_t gone = now - g_fade_out_at;
        if (gone >= FADE_OUT_MS) {
            SplashEnd();
            return false;
        }
        uint32_t out = 255U - (uint32_t)(gone * 255U / FADE_OUT_MS);
        fade = out < fade ? out : fade;
    }
    if (fade != g_fade) {
        g_fade = fade;
        DamageContent();
    }

    int32_t pitch = CHUNK_W + CHUNK_GAP;
    int32_t travel = (BAR_W - 4) + (CHUNKS * pitch);
    g_sweep = (int32_t)(((now - g_start) % SWEEP_MS) * (uint64_t)travel / SWEEP_MS) -
              (CHUNKS * pitch);
    Damage(BarRect());
    return true;
}

void SplashPaint(Rect clip)
{
    Fill(clip, clip, Lerp565(COL_BG, COL_BG, 0, 1));
    Rect logo = LogoRect();
    Blend(clip, logo.x, logo.y, k_logo, LOGO_W, LOGO_H, 0xFFFFFFU, g_fade);

    Rect word = WordRect();
    BigText(clip, word.x, word.y, "zuzu", 0xFFFFFFU);
    BigText(clip, word.x + (4 * FONT_GLYPH_W * WORD_SCALE), word.y, "OS", g_theme.accent);

    Rect status = StatusRect();
    int32_t w = (int32_t)strlen(g_status) * FONT_GLYPH_W;
    Text(clip, (g_screen_w - w) / 2, status.y, g_status, w, Faded(COL_STATUS));

    PaintBar(clip);
}

void SplashStatus(const char *text)
{
    strncpy(g_status, text, sizeof(g_status) - 1);
    g_status[sizeof(g_status) - 1] = '\0';
    if (g_booting)
        Damage(StatusRect());
}

void SplashEnd(void)
{
    if (!g_booting)
        return;
    g_booting = false;
    g_desktop_at = g_now ? g_now : 1;
    ComposeSetBrightness(0);
    LOG_INFO(LOG_TAG, "boot done after %u ms", (unsigned)(g_now - g_start));
    DamageAll();
}
