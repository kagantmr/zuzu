/**
 * @file
 * @brief The zuzu look for LVGL: Windows 98 style bevels in the colours of a Theme.
 */

#include <string.h>
#include <zgfx/zz_theme.h>

static Theme g_theme;
static lv_display_t *g_disp;
static lv_theme_t *g_lv_theme;
static bool g_styles_ready;

static lv_style_t s_screen;
static lv_style_t s_button;
static lv_style_t s_button_down;
static lv_style_t s_group;
static lv_style_t s_field;
static lv_style_t s_indicator;
static lv_style_t s_selected;
static lv_style_t s_scrollbar;

#define BAR_W 16
static lv_style_t s_extra[ZZ_STYLE_COUNT];

static void Rect1(lv_layer_t *layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t rgb)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(rgb);
    d.bg_opa = LV_OPA_COVER;
    d.radius = 0;
    lv_area_t a = {x1, y1, x2, y2};
    lv_draw_rect(layer, &d, &a);
}

static void DrawBevel(lv_layer_t *layer, const lv_area_t *a, bool sunken)
{
    uint32_t lit = sunken ? g_theme.edge : g_theme.light;
    uint32_t lit2 = sunken ? g_theme.shadow : g_theme.face;
    uint32_t dim = sunken ? g_theme.face : g_theme.shadow;
    uint32_t dim2 = sunken ? g_theme.light : g_theme.edge;
    Rect1(layer, a->x1, a->y1, a->x2 - 1, a->y1, lit2);
    Rect1(layer, a->x1, a->y1, a->x1, a->y2 - 1, lit2);
    Rect1(layer, a->x1 + 1, a->y1 + 1, a->x2 - 2, a->y1 + 1, lit);
    Rect1(layer, a->x1 + 1, a->y1 + 1, a->x1 + 1, a->y2 - 2, lit);
    Rect1(layer, a->x1 + 1, a->y2 - 1, a->x2 - 1, a->y2 - 1, dim);
    Rect1(layer, a->x2 - 1, a->y1 + 1, a->x2 - 1, a->y2 - 1, dim);
    Rect1(layer, a->x1, a->y2, a->x2, a->y2, dim2);
    Rect1(layer, a->x2, a->y1, a->x2, a->y2, dim2);
}

static uint32_t MixRgb(uint32_t a, uint32_t b)
{
    return ((a >> 1) & 0x7f7f7fU) + ((b >> 1) & 0x7f7f7fU);
}

static void Arrow(lv_layer_t *layer, const lv_area_t *box, bool up)
{
    int32_t cx = (box->x1 + box->x2) / 2;
    int32_t top = ((box->y1 + box->y2) / 2) - 2;
    for (int32_t row = 0; row < 4; row++) {
        int32_t half = up ? row : 3 - row;
        Rect1(layer, cx - half, top + row, cx + half, top + row, g_theme.text);
    }
}

static void RaisedBox(lv_layer_t *layer, const lv_area_t *a)
{
    Rect1(layer, a->x1, a->y1, a->x2, a->y2, g_theme.face);
    DrawBevel(layer, a, false);
}

static void ScrollbarCb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    if (!lv_obj_is_scrollable(obj) || !(lv_obj_get_scroll_dir(obj) & LV_DIR_VER))
        return;
    int32_t st = lv_obj_get_scroll_top(obj);
    int32_t sb = lv_obj_get_scroll_bottom(obj);
    if (st < 0)
        st = 0;
    if (sb < 0)
        sb = 0;
    if (st == 0 && sb == 0)
        return;
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t c;
    lv_obj_get_coords(obj, &c);
    lv_area_t track = {c.x2 - 1 - BAR_W, c.y1 + 2, c.x2 - 2, c.y2 - 2};
    if (lv_area_get_height(&track) < (BAR_W * 3))
        return;
    Rect1(layer, track.x1, track.y1, track.x2, track.y2, MixRgb(g_theme.face, g_theme.light));
    lv_area_t up = {track.x1, track.y1, track.x2, track.y1 + BAR_W - 1};
    lv_area_t down = {track.x1, track.y2 - BAR_W + 1, track.x2, track.y2};
    RaisedBox(layer, &up);
    RaisedBox(layer, &down);
    Arrow(layer, &up, true);
    Arrow(layer, &down, false);
    int32_t inner = lv_area_get_height(&track) - (2 * BAR_W);
    int32_t view = lv_obj_get_height(obj);
    int32_t len = (int32_t)((int64_t)inner * view / (view + st + sb));
    if (len < 10)
        len = 10;
    int32_t pos = (int32_t)((int64_t)(inner - len) * st / (st + sb));
    lv_area_t thumb = {track.x1, up.y2 + 1 + pos, track.x2, up.y2 + pos + len};
    RaisedBox(layer, &thumb);
}

static void DropdownButtonCb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t c;
    lv_obj_get_coords(obj, &c);
    lv_area_t btn = {c.x2 - 1 - BAR_W, c.y1 + 2, c.x2 - 2, c.y2 - 2};
    Rect1(layer, btn.x1, btn.y1, btn.x2, btn.y2, g_theme.face);
    DrawBevel(layer, &btn, lv_obj_has_state(obj, LV_STATE_PRESSED));
    Arrow(layer, &btn, false);
}

static void ButtonBevelCb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    bool down = lv_obj_has_state(obj, LV_STATE_PRESSED) || lv_obj_has_state(obj, LV_STATE_CHECKED);
    DrawBevel(lv_event_get_layer(e), &a, down);
}

static void SunkenBevelCb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    DrawBevel(lv_event_get_layer(e), &a, true);
}

static void GroupEtchCb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    Rect1(layer, a.x1, a.y1, a.x2 - 1, a.y1, g_theme.shadow);
    Rect1(layer, a.x1, a.y1, a.x1, a.y2 - 1, g_theme.shadow);
    Rect1(layer, a.x1 + 1, a.y1 + 1, a.x2 - 1, a.y1 + 1, g_theme.light);
    Rect1(layer, a.x1 + 1, a.y1 + 1, a.x1 + 1, a.y2 - 1, g_theme.light);
    Rect1(layer, a.x1, a.y2 - 1, a.x2 - 1, a.y2 - 1, g_theme.shadow);
    Rect1(layer, a.x2 - 1, a.y1, a.x2 - 1, a.y2 - 1, g_theme.shadow);
    Rect1(layer, a.x1, a.y2, a.x2, a.y2, g_theme.light);
    Rect1(layer, a.x2, a.y1, a.x2, a.y2, g_theme.light);
}

static void FillStyles(void)
{
    if (!g_styles_ready) {
        lv_style_init(&s_screen);
        lv_style_init(&s_button);
        lv_style_init(&s_button_down);
        lv_style_init(&s_group);
        lv_style_init(&s_field);
        lv_style_init(&s_indicator);
        lv_style_init(&s_selected);
        lv_style_init(&s_scrollbar);
        for (int i = 0; i < ZZ_STYLE_COUNT; i++)
            lv_style_init(&s_extra[i]);
        g_styles_ready = true;
    }
    lv_style_set_bg_color(&s_screen, lv_color_hex(g_theme.face));
    lv_style_set_bg_opa(&s_screen, LV_OPA_COVER);
    lv_style_set_text_color(&s_screen, lv_color_hex(g_theme.text));

    lv_style_set_bg_color(&s_button, lv_color_hex(g_theme.face));
    lv_style_set_bg_opa(&s_button, LV_OPA_COVER);
    lv_style_set_bg_grad_dir(&s_button, LV_GRAD_DIR_NONE);
    lv_style_set_text_color(&s_button, lv_color_hex(g_theme.text));
    lv_style_set_radius(&s_button, 0);
    lv_style_set_border_width(&s_button, 0);
    lv_style_set_shadow_width(&s_button, 0);
    lv_style_set_outline_width(&s_button, 0);
    lv_style_set_pad_hor(&s_button, 8);
    lv_style_set_pad_ver(&s_button, 4);

    uint32_t down = (((g_theme.face >> 1) & 0x7f7f7fU) + ((g_theme.light >> 1) & 0x7f7f7fU));
    lv_style_set_bg_color(&s_button_down, lv_color_hex(down));
    lv_style_set_bg_opa(&s_button_down, LV_OPA_COVER);
    lv_style_set_text_color(&s_button_down, lv_color_hex(g_theme.text));
    lv_style_set_translate_x(&s_button_down, 1);
    lv_style_set_translate_y(&s_button_down, 1);

    lv_style_set_bg_opa(&s_group, LV_OPA_TRANSP);
    lv_style_set_radius(&s_group, 0);
    lv_style_set_border_width(&s_group, 0);
    lv_style_set_shadow_width(&s_group, 0);
    lv_style_set_pad_all(&s_group, 12);
    lv_style_set_pad_row(&s_group, 6);

    lv_style_set_bg_color(&s_field, lv_color_hex(g_theme.field));
    lv_style_set_text_color(&s_field, lv_color_hex(g_theme.text));
    lv_style_set_bg_opa(&s_field, LV_OPA_COVER);
    lv_style_set_radius(&s_field, 0);
    lv_style_set_border_width(&s_field, 0);
    lv_style_set_shadow_width(&s_field, 0);
    lv_style_set_pad_all(&s_field, 4);

    lv_style_set_bg_color(&s_indicator, lv_color_hex(g_theme.accent));
    lv_style_set_arc_color(&s_indicator, lv_color_hex(g_theme.accent));
    lv_style_set_radius(&s_indicator, 0);

    lv_style_set_bg_color(&s_selected, lv_color_hex(g_theme.title));
    lv_style_set_bg_opa(&s_selected, LV_OPA_COVER);
    lv_style_set_text_color(&s_selected, lv_color_hex(g_theme.title_text));
    lv_style_set_radius(&s_selected, 0);

    lv_style_set_bg_opa(&s_scrollbar, LV_OPA_TRANSP);
    lv_style_set_border_opa(&s_scrollbar, LV_OPA_TRANSP);
    lv_style_set_shadow_opa(&s_scrollbar, LV_OPA_TRANSP);

    lv_style_set_text_color(&s_extra[ZZ_STYLE_DIM], lv_color_hex(g_theme.text_dim));
    lv_style_set_text_color(&s_extra[ZZ_STYLE_GOOD], lv_color_hex(g_theme.good));
    lv_style_set_text_color(&s_extra[ZZ_STYLE_BAD], lv_color_hex(g_theme.bad));
    lv_style_set_bg_color(&s_extra[ZZ_STYLE_TASKBAR], lv_color_hex(g_theme.taskbar));
    lv_style_set_bg_opa(&s_extra[ZZ_STYLE_TASKBAR], LV_OPA_COVER);
    lv_style_set_text_color(&s_extra[ZZ_STYLE_TASKBAR], lv_color_hex(g_theme.taskbar_text));
    lv_style_set_border_side(&s_extra[ZZ_STYLE_TASKBAR], LV_BORDER_SIDE_TOP);
    lv_style_set_border_width(&s_extra[ZZ_STYLE_TASKBAR], 1);
    lv_style_set_border_color(&s_extra[ZZ_STYLE_TASKBAR], lv_color_hex(g_theme.light));
    lv_style_set_radius(&s_extra[ZZ_STYLE_TASKBAR], 0);
}

static void ApplyCb(lv_theme_t *th, lv_obj_t *obj)
{
    (void)th;
    if (lv_obj_get_parent(obj) == NULL) {
        lv_obj_add_style(obj, &s_screen, 0);
        return;
    }
    lv_obj_add_style(obj, &s_scrollbar, LV_PART_SCROLLBAR);
    if (!lv_obj_check_type(obj, &lv_label_class) && !lv_obj_check_type(obj, &lv_button_class))
        lv_obj_add_event_cb(obj, ScrollbarCb, LV_EVENT_DRAW_POST_END, NULL);
    if (lv_obj_check_type(obj, &lv_button_class)) {
        lv_obj_add_style(obj, &s_button, 0);
        lv_obj_add_style(obj, &s_button_down, LV_STATE_PRESSED);
        lv_obj_add_style(obj, &s_button_down, LV_STATE_CHECKED);
        lv_obj_add_event_cb(obj, ButtonBevelCb, LV_EVENT_DRAW_MAIN_END, NULL);
    } else if (lv_obj_check_type(obj, &lv_chart_class) || lv_obj_check_type(obj, &lv_table_class)) {
        ZzSunken(obj);
        lv_obj_add_style(obj, &s_indicator, LV_PART_INDICATOR);
    } else if (lv_obj_check_type(obj, &lv_dropdown_class)) {
        ZzSunken(obj);
        lv_dropdown_set_symbol(obj, NULL);
        lv_obj_add_event_cb(obj, DropdownButtonCb, LV_EVENT_DRAW_MAIN_END, NULL);
    } else if (lv_obj_check_type(obj, &lv_dropdownlist_class)) {
        lv_obj_add_style(obj, &s_field, 0);
        lv_obj_add_style(obj, &s_selected, LV_PART_SELECTED | LV_STATE_CHECKED);
        lv_obj_add_style(obj, &s_selected, LV_PART_SELECTED | LV_STATE_PRESSED);
    } else if (lv_obj_check_type(obj, &lv_arc_class) || lv_obj_check_type(obj, &lv_bar_class)) {
        lv_obj_add_style(obj, &s_indicator, LV_PART_INDICATOR);
    }
}

void ZzThemeInit(lv_display_t *disp, const Theme *theme)
{
    g_disp = disp;
    g_theme = *theme;
    FillStyles();
    lv_theme_t *base = lv_theme_default_init(disp, lv_color_hex(g_theme.accent),
                                             lv_color_hex(g_theme.bad), g_theme.dark != 0,
                                             LV_FONT_DEFAULT);
    g_lv_theme = lv_theme_create();
    lv_theme_copy(g_lv_theme, base);
    lv_theme_set_parent(g_lv_theme, base);
    lv_theme_set_apply_cb(g_lv_theme, ApplyCb);
    lv_display_set_theme(disp, g_lv_theme);
    lv_obj_add_style(lv_display_get_screen_active(disp), &s_screen, 0);
}

void ZzThemeSet(const Theme *theme)
{
    g_theme = *theme;
    FillStyles();
    lv_theme_default_init(g_disp, lv_color_hex(g_theme.accent), lv_color_hex(g_theme.bad),
                          g_theme.dark != 0, LV_FONT_DEFAULT);
    lv_obj_report_style_change(NULL);
}

const Theme *ZzTheme(void) { return &g_theme; }

void ZzAddStyle(lv_obj_t *obj, ZzStyle style)
{
    if (style < ZZ_STYLE_COUNT)
        lv_obj_add_style(obj, &s_extra[style], 0);
}

void ZzSunken(lv_obj_t *obj)
{
    lv_obj_add_style(obj, &s_field, 0);
    lv_obj_add_event_cb(obj, SunkenBevelCb, LV_EVENT_DRAW_MAIN_END, NULL);
}

lv_obj_t *ZzRoot(void)
{
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_pad_all(scr, 10, 0);
    lv_obj_set_scrollable(scr, false);
    return scr;
}

lv_obj_t *ZzGroup(lv_obj_t *parent, const char *title)
{
    lv_obj_t *group = lv_obj_create(parent);
    lv_obj_add_style(group, &s_group, 0);
    lv_obj_add_event_cb(group, GroupEtchCb, LV_EVENT_DRAW_MAIN_END, NULL);
    lv_obj_set_height(group, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(group, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollable(group, false);
    if (title) {
        lv_obj_t *label = lv_label_create(group);
        lv_label_set_text(label, title);
    }
    return group;
}

lv_obj_t *ZzKeyValue(lv_obj_t *parent, const char *key)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);

    lv_obj_t *k = lv_label_create(row);
    lv_label_set_text(k, key);
    ZzAddStyle(k, ZZ_STYLE_DIM);
    lv_obj_align(k, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *v = lv_label_create(row);
    lv_label_set_text(v, "-");
    lv_obj_align(v, LV_ALIGN_RIGHT_MID, 0, 0);
    return v;
}
