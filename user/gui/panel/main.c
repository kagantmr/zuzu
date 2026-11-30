#include <zgfx/lv_win.h>
#include <zgfx/zz_theme.h>

#include <string.h>
#include <zuzu/syspage.h>
#include <zuzu/uptime.h>
#include <zuzu/zuzu.h>

#define LOG_TAG "panel"
#include <util/log.h>

#define PANEL_H 34
#define TASK_W 160
#define BUTTON_H 26

static lv_obj_t *g_tasks;
static lv_obj_t *g_tray;
static WmList g_list;

static void OnTask(lv_event_t *e)
{
    uint32_t id = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    for (uint32_t i = 0; i < g_list.count; i++) {
        const WmWindowInfo *w = &g_list.win[i];
        if (w->id != id)
            continue;
        if (w->focused && !w->minimized)
            WinMinimizeId(LvWinConn(), id);
        else
            WinFocusId(LvWinConn(), id);
        return;
    }
}

static void RefreshTasks(void)
{
    if (WinList(LvWinConn(), &g_list) != ZUZU_OK)
        return;
    lv_obj_clean(g_tasks);
    for (uint32_t i = 0; i < g_list.count; i++) {
        const WmWindowInfo *w = &g_list.win[i];
        if (w->layer != WM_LAYER_NORMAL)
            continue;
        lv_obj_t *btn = lv_button_create(g_tasks);
        lv_obj_set_size(btn, TASK_W, BUTTON_H);
        if (w->focused && !w->minimized)
            lv_obj_add_state(btn, LV_STATE_CHECKED);
        lv_obj_add_event_cb(btn, OnTask, LV_EVENT_CLICKED, (void *)(uintptr_t)w->id);
        lv_obj_t *label = lv_label_create(btn);
        lv_label_set_text(label, w->title);
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(label, TASK_W - 16);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
    }
}

static void UpdateTray(lv_timer_t *timer)
{
    (void)timer;
    const Syspage *sp = (const Syspage *)SYSPAGE;
    uint32_t secs = (uint32_t)(UptimeMs() / 1000U);
    uint32_t used_mb = (sp->mem_total_kb - sp->mem_free_kb) / 1024U;
    lv_label_set_text_fmt(g_tray, LV_SYMBOL_SD_CARD " %u MB     %02u:%02u:%02u", (unsigned)used_mb,
                          (unsigned)(secs / 3600U), (unsigned)(secs / 60U % 60U),
                          (unsigned)(secs % 60U));
}

static void Separator(lv_obj_t *bar)
{
    lv_obj_t *sep = lv_obj_create(bar);
    lv_obj_remove_style_all(sep);
    lv_obj_set_size(sep, 2, BUTTON_H);
    ZzSunken(sep);
}

static void Build(void)
{
    lv_obj_t *bar = lv_screen_active();
    ZzAddStyle(bar, ZZ_STYLE_TASKBAR);
    lv_obj_set_style_pad_hor(bar, 4, 0);
    lv_obj_set_style_pad_ver(bar, 0, 0);
    lv_obj_set_style_pad_column(bar, 4, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(bar, false);

    lv_obj_t *start = lv_button_create(bar);
    lv_obj_set_size(start, 64, BUTTON_H);
    lv_obj_t *word = lv_label_create(start);
    lv_label_set_text(word, "root");
    lv_obj_center(word);

    Separator(bar);

    g_tasks = lv_obj_create(bar);
    lv_obj_remove_style_all(g_tasks);
    lv_obj_set_height(g_tasks, LV_PCT(100));
    lv_obj_set_flex_grow(g_tasks, 1);
    lv_obj_set_flex_flow(g_tasks, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(g_tasks, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(g_tasks, 4, 0);
    lv_obj_set_scrollable(g_tasks, false);

    lv_obj_t *tray = lv_obj_create(bar);
    lv_obj_remove_style_all(tray);
    ZzSunken(tray);
    lv_obj_set_style_bg_opa(tray, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_hor(tray, 8, 0);
    lv_obj_set_size(tray, LV_SIZE_CONTENT, BUTTON_H - 2);
    g_tray = lv_label_create(tray);
    lv_obj_center(g_tray);
    lv_timer_create(UpdateTray, 1000, NULL);
    UpdateTray(NULL);
}

int main(void)
{
    WinSpec spec = {.width = 0, .height = PANEL_H, .layer = WM_LAYER_PANEL, .y = -PANEL_H,
                    .title = "panel"};
    Err rc = LvWinOpen(&spec);
    if (rc != ZUZU_OK) {
        LOG_ERROR(LOG_TAG, "cannot open the panel: %s", StrToError(rc));
        return 1;
    }
    LvWinOnWindows(RefreshTasks);
    Build();
    RefreshTasks();
    LvWinRun();
    return 0;
}
