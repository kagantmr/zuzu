#include <zgfx/lv_win.h>
#include <zgfx/zz_theme.h>

#include <fs/fsd_client.h>
#include <net/nettypes.h>
#include <net/protocols/netd.h>
#include <string.h>
#include <zuzu/msg.h>
#include <zuzu/service.h>
#include <zuzu/zuzu.h>

#define SETUP_DONE_PATH "/settings/setup"
#define BANNER_W 150
#define PAGES 4
#define MAX_THEMES 16

static lv_obj_t *g_banner;
static lv_obj_t *g_heading;
static lv_obj_t *g_body;
static lv_obj_t *g_back;
static lv_obj_t *g_next;
static lv_obj_t *g_next_label;
static lv_obj_t *g_theme_rows[MAX_THEMES];
static lv_obj_t *g_net_labels[3];
static lv_timer_t *g_net_timer;
static Handle g_netd = -1;
static int g_page;

static void ShowPage(int page);

static void MarkDone(void)
{
    FsdConn fsd = {0};
    if (FsdConnect(&fsd, FSD_SHM_DEFAULT) != ZUZU_OK)
        return;
    uint32_t fd;
    if (FsdOpen(&fsd, SETUP_DONE_PATH, FSD_MODE_WRITE | FSD_MODE_CREATE_ALWAYS, &fd) == ZUZU_OK) {
        uint32_t put = 0;
        FsdWrite(&fsd, fd, "done\n", 5, &put);
        FsdClose(&fsd, fd);
    }
    FsdDetach(&fsd);
}

static lv_obj_t *Paragraph(const char *text)
{
    lv_obj_t *label = lv_label_create(g_body);
    lv_obj_set_width(label, LV_PCT(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(label, text);
    return label;
}

static void MarkTheme(void)
{
    for (uint32_t i = 0; i < ThemeCount() && i < MAX_THEMES; i++) {
        if (g_theme_rows[i] == NULL)
            continue;
        if (strcmp(ThemeAt(i)->name, ZzTheme()->name) == 0)
            lv_obj_add_state(g_theme_rows[i], LV_STATE_CHECKED);
        else
            lv_obj_remove_state(g_theme_rows[i], LV_STATE_CHECKED);
    }
}

static void ThemePicked(lv_event_t *e)
{
    const Theme *t = ThemeAt((uint32_t)(uintptr_t)lv_event_get_user_data(e));
    if (WinSetTheme(LvWinConn(), t->name) == ZUZU_OK)
        ThemeSave(t->name);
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

static void ThemePage(void)
{
    Paragraph("Pick the colours you like. You can change them later with Appearance.");
    for (uint32_t i = 0; i < ThemeCount() && i < MAX_THEMES; i++) {
        const Theme *t = ThemeAt(i);
        lv_obj_t *row = lv_button_create(g_body);
        lv_obj_set_size(row, LV_PCT(100), 32);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 4, 0);
        Swatch(row, t->desktop);
        Swatch(row, t->face);
        Swatch(row, t->title);
        Swatch(row, t->accent);
        lv_obj_t *name = lv_label_create(row);
        lv_label_set_text(name, t->name);
        lv_obj_set_style_pad_left(name, 8, 0);
        lv_obj_add_event_cb(row, ThemePicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        g_theme_rows[i] = row;
    }
    MarkTheme();
}

static void NetRefresh(lv_timer_t *timer)
{
    (void)timer;
    if (g_net_labels[0] == NULL)
        return;
    if (g_netd < 0)
        g_netd = LookupService("/svc/netd");
    NetdNetif nif;
    uint8_t op = NETD_GET_NETIF;
    uint32_t got = 0;
    Err rc = ERR_NOENT;
    if (g_netd >= 0) {
        MsgWrite(&op, sizeof(op));
        rc = CallPort(g_netd, sizeof(op), -1, &got, NULL);
        if (rc == ZUZU_OK && got < sizeof(nif))
            rc = ERR_MALFORMED;
    }
    if (rc != ZUZU_OK) {
        lv_label_set_text(g_net_labels[0], "No network service is running.");
        lv_label_set_text(g_net_labels[1], "");
        lv_label_set_text(g_net_labels[2], "");
        return;
    }
    memcpy(&nif, GetMessageBox(), sizeof(nif));
    char ip[20];
    Ipv4ToStr(nif.ip, ip);
    lv_label_set_text_fmt(g_net_labels[0], "Adapter: %s", nif.name[0] ? nif.name : "none");
    lv_label_set_text_fmt(g_net_labels[1], "Cable: %s", nif.link_up ? "connected" : "unplugged");
    lv_label_set_text_fmt(g_net_labels[2], "Address: %s", ip);
}

static void NetPage(void)
{
    Paragraph("zuzuOS sets up the network by itself. This is what it found:");
    lv_obj_t *box = ZzGroup(g_body, NULL);
    lv_obj_set_width(box, LV_PCT(100));
    for (int i = 0; i < 3; i++)
        g_net_labels[i] = lv_label_create(box);
    NetRefresh(NULL);
    g_net_timer = lv_timer_create(NetRefresh, 1000, NULL);
}

static void ShowPage(int page)
{
    g_page = page;
    if (g_net_timer) {
        lv_timer_delete(g_net_timer);
        g_net_timer = NULL;
    }
    memset(g_theme_rows, 0, sizeof(g_theme_rows));
    memset(g_net_labels, 0, sizeof(g_net_labels));
    lv_obj_clean(g_body);
    switch (page) {
    case 0:
        lv_label_set_text(g_heading, "Welcome to zuzuOS");
        Paragraph("This wizard sets up a few things before you start.");
        Paragraph("To continue, click Next.");
        break;
    case 1:
        lv_label_set_text(g_heading, "Choose a look");
        ThemePage();
        break;
    case 2:
        lv_label_set_text(g_heading, "Network");
        NetPage();
        break;
    default:
        lv_label_set_text(g_heading, "You're all set");
        Paragraph("Double-click an icon on the desktop to open a program.");
        Paragraph("You can see this wizard again from the Welcome icon.");
        break;
    }
    lv_obj_set_state(g_back, LV_STATE_DISABLED, page == 0);
    lv_label_set_text(g_next_label, page == PAGES - 1 ? "Finish" : "Next >");
}

static void Back(lv_event_t *e)
{
    (void)e;
    if (g_page > 0)
        ShowPage(g_page - 1);
}

static void Next(lv_event_t *e)
{
    (void)e;
    if (g_page < PAGES - 1) {
        ShowPage(g_page + 1);
        return;
    }
    MarkDone();
    LvWinQuit();
}

static void Cancel(lv_event_t *e)
{
    (void)e;
    LvWinQuit();
}

static lv_obj_t *Button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, lv_obj_t **label)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, 88, 28);
    lv_obj_t *l = lv_label_create(btn);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);
    if (label)
        *label = l;
    return btn;
}

static void Rethemed(void)
{
    const Theme *t = ZzTheme();
    lv_obj_set_style_bg_color(g_banner, ZzColor(t->title), 0);
    MarkTheme();
}

static void Build(lv_obj_t *root)
{
    lv_obj_set_style_pad_all(root, 0, 0);
    lv_obj_set_flex_flow(root, LV_FLEX_FLOW_COLUMN);

    lv_obj_t *top = lv_obj_create(root);
    lv_obj_remove_style_all(top);
    lv_obj_set_width(top, LV_PCT(100));
    lv_obj_set_flex_grow(top, 1);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);

    g_banner = lv_obj_create(top);
    lv_obj_remove_style_all(g_banner);
    lv_obj_set_size(g_banner, BANNER_W, LV_PCT(100));
    lv_obj_set_style_bg_opa(g_banner, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(g_banner, 14, 0);
    lv_obj_t *word = lv_label_create(g_banner);
    lv_obj_set_style_text_font(word, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(word, lv_color_white(), 0);
    lv_label_set_text(word, "zuzuOS");
    lv_obj_t *sub = lv_label_create(g_banner);
    lv_obj_set_style_text_color(sub, lv_color_white(), 0);
    lv_label_set_text(sub, "Setup");
    lv_obj_align(sub, LV_ALIGN_TOP_LEFT, 2, 36);

    lv_obj_t *page = lv_obj_create(top);
    lv_obj_remove_style_all(page);
    lv_obj_set_height(page, LV_PCT(100));
    lv_obj_set_flex_grow(page, 1);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(page, 18, 0);
    lv_obj_set_style_pad_row(page, 14, 0);
    g_heading = lv_label_create(page);
    lv_obj_set_style_text_font(g_heading, &lv_font_montserrat_20, 0);
    g_body = lv_obj_create(page);
    lv_obj_remove_style_all(g_body);
    lv_obj_set_width(g_body, LV_PCT(100));
    lv_obj_set_flex_grow(g_body, 1);
    lv_obj_set_flex_flow(g_body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(g_body, 8, 0);

    lv_obj_t *rule = lv_obj_create(root);
    lv_obj_remove_style_all(rule);
    lv_obj_set_size(rule, LV_PCT(100), 2);
    ZzSunken(rule);

    lv_obj_t *buttons = lv_obj_create(root);
    lv_obj_remove_style_all(buttons);
    lv_obj_set_size(buttons, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(buttons, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(buttons, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(buttons, 10, 0);
    lv_obj_set_style_pad_column(buttons, 6, 0);
    g_back = Button(buttons, "< Back", Back, NULL);
    g_next = Button(buttons, "Next >", Next, &g_next_label);
    lv_obj_t *cancel = Button(buttons, "Cancel", Cancel, NULL);
    lv_obj_set_style_margin_left(cancel, 8, 0);

    Rethemed();
    ShowPage(0);
}

int main(void)
{
    WinSpec spec = {.width = 560, .height = 380, .layer = WM_LAYER_NORMAL, .title = "Welcome"};
    if (LvWinOpen(&spec) != ZUZU_OK)
        return 1;
    Build(ZzRoot());
    LvWinOnTheme(Rethemed);
    LvWinRun();
    return 0;
}
