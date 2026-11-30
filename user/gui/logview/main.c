#include <zgfx/lv_win.h>
#include <zgfx/zz_theme.h>

#include <dev/log.h>
#include <stdio.h>
#include <string.h>
#include <zuzu/service.h>
#include <zuzu/zuzu.h>

#define MAX_ROWS 300
#define PER_POLL 64
#define POLL_MS 250
#define TEXT_MAX (LOG_MSG_MAX + 1)

typedef struct {
    char time[16];
    uint8_t level;
    char source[LOG_SOURCE_MAX + 1];
    char msg[TEXT_MAX];
} Row;

static const char *const k_levels[] = {"TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL"};

static Row g_rows[MAX_ROWS];
static uint32_t g_head;
static uint32_t g_count;
static uint32_t g_shown;
static bool g_wrapped;
static LogReader g_reader;
static bool g_open;
static Handle g_port = -1;
static lv_obj_t *g_table;
static lv_obj_t *g_status;
static uint8_t g_min_level = LOG_LEVEL_INFO;

static Row *RowAt(uint32_t i) { return &g_rows[(g_head + i) % MAX_ROWS]; }

static void Reopen(void)
{
    if (g_open)
        LogReaderClose(&g_reader);
    g_open = false;
    g_head = 0;
    g_count = 0;
    g_shown = 0;
    lv_table_set_row_count(g_table, 0);
    if (g_port < 0)
        g_port = LookupService("/svc/log");
    if (g_port < 0) {
        lv_label_set_text(g_status, "logsvc is not running");
        return;
    }
    Err rc = LogReaderOpen(g_port, 0, g_min_level, NULL, LOG_READ_FOLLOW, &g_reader);
    g_open = rc == ZUZU_OK;
    if (!g_open)
        lv_label_set_text_fmt(g_status, "cannot read the log: %s", StrToError(rc));
}

static void Append(const LogEntryHdr *h, const char *msg)
{
    Row *r;
    if (g_count < MAX_ROWS) {
        r = RowAt(g_count++);
    } else {
        r = RowAt(0);
        g_head = (g_head + 1) % MAX_ROWS;
        g_wrapped = true;
    }
    snprintf(r->time, sizeof(r->time), "%u.%03u", (unsigned)(h->timestamp_us / 1000000U),
             (unsigned)((h->timestamp_us / 1000U) % 1000U));
    r->level = h->level <= LOG_LEVEL_FATAL ? h->level : LOG_LEVEL_FATAL;
    memcpy(r->source, h->source, LOG_SOURCE_MAX);
    r->source[LOG_SOURCE_MAX] = '\0';
    memcpy(r->msg, msg, h->length);
    r->msg[h->length] = '\0';
}

static void FillRow(uint32_t i)
{
    Row *r = RowAt(i);
    lv_table_set_cell_value(g_table, i, 0, r->time);
    lv_table_set_cell_value(g_table, i, 1, k_levels[r->level]);
    lv_table_set_cell_value(g_table, i, 2, r->source);
    lv_table_set_cell_value(g_table, i, 3, r->msg);
}

static void Poll(lv_timer_t *timer)
{
    (void)timer;
    bool added = false;
    for (int i = 0; g_open && i < PER_POLL; i++) {
        LogEntryHdr h;
        char msg[TEXT_MAX];
        int n = LogReaderNext(&g_reader, &h, msg, TIMEOUT_POLL);
        if (n == ERR_TIMEOUT || n == ERR_INTR)
            break;
        if (n <= 0) {
            LogReaderClose(&g_reader);
            g_open = false;
            break;
        }
        Append(&h, msg);
        added = true;
    }
    if (!added)
        return;

    int32_t below = lv_obj_get_scroll_bottom(g_table);
    lv_table_set_row_count(g_table, g_count);
    uint32_t from = g_wrapped ? 0 : g_shown;
    for (uint32_t i = from; i < g_count; i++)
        FillRow(i);
    g_shown = g_count;
    g_wrapped = false;
    if (below <= 8)
        lv_obj_scroll_to_y(g_table, LV_COORD_MAX, LV_ANIM_OFF);
    lv_label_set_text_fmt(g_status, "%u records shown, newest last", (unsigned)g_count);
}

static void LevelChanged(lv_event_t *e)
{
    g_min_level = (uint8_t)lv_dropdown_get_selected(lv_event_get_target_obj(e));
    Reopen();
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
    lv_obj_t *caption = lv_label_create(bar);
    lv_label_set_text(caption, "Show from level");
    lv_obj_t *level = lv_dropdown_create(bar);
    lv_dropdown_set_options(level, "TRACE\nDEBUG\nINFO\nWARN\nERROR\nFATAL");
    lv_dropdown_set_selected(level, g_min_level);
    lv_obj_set_width(level, 110);
    lv_obj_add_event_cb(level, LevelChanged, LV_EVENT_VALUE_CHANGED, NULL);
    g_status = lv_label_create(bar);
    ZzAddStyle(g_status, ZZ_STYLE_DIM);
    lv_label_set_text(g_status, "");

    g_table = lv_table_create(parent);
    lv_obj_set_width(g_table, LV_PCT(100));
    lv_obj_set_flex_grow(g_table, 1);
    lv_table_set_column_count(g_table, 4);
    lv_table_set_column_width(g_table, 0, 90);
    lv_table_set_column_width(g_table, 1, 70);
    lv_table_set_column_width(g_table, 2, 100);
    lv_table_set_column_width(g_table, 3, 560);
    lv_obj_set_style_pad_ver(g_table, 2, LV_PART_ITEMS);
    lv_obj_set_style_pad_hor(g_table, 6, LV_PART_ITEMS);
    lv_obj_set_style_border_width(g_table, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(g_table, LV_OPA_TRANSP, LV_PART_ITEMS);

    Reopen();
    Poll(NULL);
    lv_timer_create(Poll, POLL_MS, NULL);
}

int main(void)
{
    WinSpec spec = {.width = 880, .height = 560, .layer = WM_LAYER_NORMAL, .title = "Logs"};
    if (LvWinOpen(&spec) != ZUZU_OK)
        return 1;
    Build(ZzRoot());
    LvWinRun();
    return 0;
}
