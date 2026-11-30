#include <zgfx/lv_win.h>
#include <zgfx/zz_theme.h>

#include <fs/fsd_client.h>
#include <stdio.h>
#include <string.h>
#include <zuzu/zuzu.h>

#define PATH_MAX_LEN 256
#define BATCH 32
#define MAX_ENTRIES 256
#define PREVIEW_MAX 4096

static FsdConn g_fsd;
static bool g_fsd_up;
static char g_path[PATH_MAX_LEN] = "/";
static FsdDirEntry g_entries[MAX_ENTRIES];
static uint32_t g_nentries;
static lv_obj_t *g_where;
static lv_obj_t *g_list;
static lv_obj_t *g_preview;
static lv_obj_t *g_info;
static char g_text[PREVIEW_MAX + 1];

static void Join(char *out, size_t size, const char *dir, const char *name)
{
    size_t n = strlen(dir);
    snprintf(out, size, "%s%s%s", dir, (n > 0 && dir[n - 1] == '/') ? "" : "/", name);
}

static void Show(void);

static lv_obj_t *AddRow(const char *symbol, uint32_t color, const char *text)
{
    lv_obj_t *row = lv_obj_create(g_list);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_ver(row, 4, 0);
    lv_obj_set_style_pad_hor(row, 6, 0);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_style_bg_color(row, ZzColor(ZzTheme()->accent), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_text_color(row, ZzColor(ZzTheme()->text_on_accent), LV_STATE_PRESSED);
    lv_obj_set_clickable(row, true);
    lv_obj_t *icon = lv_label_create(row);
    lv_label_set_text(icon, symbol);
    if (color)
        lv_obj_set_style_text_color(icon, ZzColor(color), 0);
    lv_obj_t *name = lv_label_create(row);
    lv_label_set_text(name, text);
    return row;
}

static void Up(lv_event_t *e)
{
    (void)e;
    char *slash = strrchr(g_path, '/');
    if (slash == NULL || strcmp(g_path, "/") == 0)
        return;
    if (slash == g_path)
        slash[1] = '\0';
    else
        *slash = '\0';
    Show();
}

static bool Printable(const char *s, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 && c != '\n' && c != '\r' && c != '\t')
            return false;
    }
    return true;
}

static void Preview(const FsdDirEntry *ent)
{
    char path[PATH_MAX_LEN];
    Join(path, sizeof(path), g_path, ent->name);
    lv_label_set_text_fmt(g_info, "%s, %u bytes", ent->name, (unsigned)ent->size);
    uint32_t fd;
    uint32_t got = 0;
    if (FsdOpen(&g_fsd, path, FSD_MODE_READ, &fd) != ZUZU_OK) {
        lv_label_set_text(g_preview, "Cannot open this file.");
        return;
    }
    while (got < PREVIEW_MAX) {
        uint32_t n = 0;
        if (FsdRead(&g_fsd, fd, g_text + got, PREVIEW_MAX - got, &n) != ZUZU_OK || n == 0)
            break;
        got += n;
    }
    FsdClose(&g_fsd, fd);
    g_text[got] = '\0';
    if (!Printable(g_text, got))
        lv_label_set_text(g_preview, "Binary file, no preview.");
    else if (got == 0)
        lv_label_set_text(g_preview, "Empty file.");
    else
        lv_label_set_text_static(g_preview, g_text);
}

static void Picked(lv_event_t *e)
{
    const FsdDirEntry *ent = &g_entries[(uint32_t)(uintptr_t)lv_event_get_user_data(e)];
    if (ent->type == FSD_TYPE_DIR) {
        char path[PATH_MAX_LEN];
        Join(path, sizeof(path), g_path, ent->name);
        strncpy(g_path, path, sizeof(g_path) - 1);
        Show();
    } else {
        Preview(ent);
    }
}

static void Show(void)
{
    lv_label_set_text(g_where, g_path);
    lv_obj_clean(g_list);
    lv_label_set_text(g_preview, "");
    lv_label_set_text(g_info, "Pick a file to preview it.");
    g_nentries = 0;
    if (!g_fsd_up) {
        lv_label_set_text(g_info, "The file system is not available.");
        return;
    }
    while (g_nentries < MAX_ENTRIES) {
        uint32_t got = 0;
        uint32_t want = MAX_ENTRIES - g_nentries < BATCH ? MAX_ENTRIES - g_nentries : BATCH;
        if (FsdReadDir(&g_fsd, g_path, g_nentries, &g_entries[g_nentries], want, &got) != ZUZU_OK ||
            got == 0)
            break;
        g_nentries += got;
    }
    for (int pass = 0; pass < 2; pass++) {
        for (uint32_t i = 0; i < g_nentries; i++) {
            FsdDirEntry *ent = &g_entries[i];
            bool dir = ent->type == FSD_TYPE_DIR;
            if (dir != (pass == 0) || strcmp(ent->name, ".") == 0 || strcmp(ent->name, "..") == 0)
                continue;
            lv_obj_t *btn = AddRow(dir ? LV_SYMBOL_DIRECTORY : LV_SYMBOL_FILE, dir ? 0xe0b030 : 0, ent->name);
            lv_obj_add_event_cb(btn, Picked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        }
    }
}

static void Build(lv_obj_t *parent)
{
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, 8, 0);

    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(bar, 8, 0);
    lv_obj_t *up = lv_button_create(bar);
    lv_obj_t *up_label = lv_label_create(up);
    lv_label_set_text(up_label, LV_SYMBOL_UP " Up");
    lv_obj_add_event_cb(up, Up, LV_EVENT_CLICKED, NULL);
    g_where = lv_label_create(bar);

    lv_obj_t *body = lv_obj_create(parent);
    lv_obj_remove_style_all(body);
    lv_obj_set_width(body, LV_PCT(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(body, 8, 0);

    g_list = lv_obj_create(body);
    lv_obj_set_size(g_list, 260, LV_PCT(100));
    lv_obj_set_flex_flow(g_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(g_list, 0, 0);
    ZzSunken(g_list);

    lv_obj_t *side = ZzGroup(body, "Preview");
    lv_obj_set_height(side, LV_PCT(100));
    lv_obj_set_flex_grow(side, 1);
    g_info = lv_label_create(side);
    ZzAddStyle(g_info, ZZ_STYLE_DIM);
    lv_obj_t *well = lv_obj_create(side);
    lv_obj_set_width(well, LV_PCT(100));
    lv_obj_set_flex_grow(well, 1);
    ZzSunken(well);
    g_preview = lv_label_create(well);
    lv_obj_set_width(g_preview, LV_PCT(100));
    lv_label_set_long_mode(g_preview, LV_LABEL_LONG_MODE_WRAP);

    g_fsd_up = FsdConnect(&g_fsd, FSD_SHM_DEFAULT) == ZUZU_OK;
    Show();
}

int main(void)
{
    WinSpec spec = {.width = 780, .height = 520, .layer = WM_LAYER_NORMAL, .title = "Files"};
    if (LvWinOpen(&spec) != ZUZU_OK)
        return 1;
    Build(ZzRoot());
    LvWinRun();
    return 0;
}
