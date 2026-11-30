#include <zgfx/lv_win.h>
#include <zgfx/zz_theme.h>

#include <string.h>
#include <zuzu/zuzu.h>

#define MAX_THEMES 16

static lv_obj_t *g_buttons[MAX_THEMES];
static lv_obj_t *g_status;
static uint32_t g_count;

static void MarkCurrent(void)
{
    for (uint32_t i = 0; i < g_count; i++) {
        if (strcmp(ThemeAt(i)->name, ZzTheme()->name) == 0)
            lv_obj_add_state(g_buttons[i], LV_STATE_CHECKED);
        else
            lv_obj_remove_state(g_buttons[i], LV_STATE_CHECKED);
    }
}

static void Picked(lv_event_t *e)
{
    const Theme *theme = ThemeAt((uint32_t)(uintptr_t)lv_event_get_user_data(e));
    Err rc = WinSetTheme(LvWinConn(), theme->name);
    if (rc != ZUZU_OK) {
        lv_label_set_text_fmt(g_status, "Could not apply %s: %s", theme->name, StrToError(rc));
        return;
    }
    rc = ThemeSave(theme->name);
    if (rc == ZUZU_OK)
        lv_label_set_text_fmt(g_status, "Using %s.", theme->name);
    else
        lv_label_set_text_fmt(g_status, "Using %s, but could not save it: %s", theme->name,
                              StrToError(rc));
}

static void Swatch(lv_obj_t *parent, uint32_t rgb)
{
    lv_obj_t *s = lv_obj_create(parent);
    lv_obj_remove_style_all(s);
    lv_obj_set_size(s, 14, 14);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s, ZzColor(rgb), 0);
    lv_obj_set_style_border_width(s, 1, 0);
    lv_obj_set_style_border_color(s, lv_color_black(), 0);
    lv_obj_set_clickable(s, false);
}

static void Build(lv_obj_t *parent)
{
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, 10, 0);

    lv_obj_t *group = ZzGroup(parent, "Theme");
    lv_obj_set_width(group, LV_PCT(100));
    lv_obj_set_flex_grow(group, 1);
    g_count = ThemeCount() < MAX_THEMES ? ThemeCount() : MAX_THEMES;
    for (uint32_t i = 0; i < g_count; i++) {
        const Theme *t = ThemeAt(i);
        lv_obj_t *btn = lv_button_create(group);
        lv_obj_set_size(btn, LV_PCT(100), 36);
        lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(btn, 4, 0);
        Swatch(btn, t->desktop);
        Swatch(btn, t->face);
        Swatch(btn, t->title);
        Swatch(btn, t->title_end);
        Swatch(btn, t->accent);
        lv_obj_t *label = lv_label_create(btn);
        lv_label_set_text(label, t->name);
        lv_obj_set_style_pad_left(label, 10, 0);
        lv_obj_add_event_cb(btn, Picked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        g_buttons[i] = btn;
    }

    g_status = lv_label_create(parent);
    ZzAddStyle(g_status, ZZ_STYLE_DIM);
    lv_obj_set_width(g_status, LV_PCT(100));
    lv_label_set_long_mode(g_status, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(g_status, "Pick a theme. It is saved and used again at the next boot.");
    MarkCurrent();
}

int main(void)
{
    WinSpec spec = {.width = 420, .height = 320, .layer = WM_LAYER_NORMAL, .title = "Appearance"};
    if (LvWinOpen(&spec) != ZUZU_OK)
        return 1;
    Build(ZzRoot());
    LvWinOnTheme(MarkCurrent);
    LvWinRun();
    return 0;
}
