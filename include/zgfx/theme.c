/**
 * @file
 * @brief The built-in GUI themes.
 */

#include <fs/fsd_client.h>
#include <string.h>
#include <zgfx/theme.h>

/** @brief Built-in themes; the first is the default. */
static const Theme k_themes[] = {
    {
        .name = "night",
        .dark = 1,
        .border = 4,
        .title_h = 24,
        .desktop = 0x26251f,
        .desktop_text = 0xffffff,
        .face = 0x3c3c3c,
        .surface = 0x3c3c3c,
        .field = 0x1e1e1e,
        .text = 0xe8e6e0,
        .text_dim = 0xa8a49a,
        .text_on_accent = 0x000000,
        .accent = 0xf2b324,
        .good = 0x66bb6a,
        .bad = 0xef5350,
        .title = 0x6b3a00,
        .title_end = 0xc98a10,
        .title_off = 0x2a2a2a,
        .title_off_end = 0x505050,
        .title_text = 0xffffff,
        .title_text_off = 0x9a9a9a,
        .light = 0x6e6e6e,
        .shadow = 0x252525,
        .edge = 0x000000,
        .taskbar = 0x3c3c3c,
        .taskbar_text = 0xe8e6e0,
    },
    {
        .name = "classic",
        .dark = 0,
        .border = 4,
        .title_h = 24,
        .desktop = 0x5a5447,
        .desktop_text = 0xffffff,
        .face = 0xc0c0c0,
        .surface = 0xc0c0c0,
        .field = 0xffffff,
        .text = 0x000000,
        .text_dim = 0x404040,
        .text_on_accent = 0x000000,
        .accent = 0xf2b324,
        .good = 0x2e7d32,
        .bad = 0xb00000,
        .title = 0x8a4b00,
        .title_end = 0xe8a317,
        .title_off = 0x808080,
        .title_off_end = 0xb5b5b5,
        .title_text = 0xffffff,
        .title_text_off = 0xd4d0c8,
        .light = 0xffffff,
        .shadow = 0x808080,
        .edge = 0x000000,
        .taskbar = 0xc0c0c0,
        .taskbar_text = 0x000000,
    },
    {
        .name = "win98",
        .dark = 0,
        .border = 4,
        .title_h = 24,
        .desktop = 0x008080,
        .desktop_text = 0xffffff,
        .face = 0xc0c0c0,
        .surface = 0xc0c0c0,
        .field = 0xffffff,
        .text = 0x000000,
        .text_dim = 0x404040,
        .text_on_accent = 0xffffff,
        .accent = 0x000080,
        .good = 0x007f00,
        .bad = 0xb00000,
        .title = 0x000080,
        .title_end = 0x1084d0,
        .title_off = 0x808080,
        .title_off_end = 0xb5b5b5,
        .title_text = 0xffffff,
        .title_text_off = 0xd4d0c8,
        .light = 0xffffff,
        .shadow = 0x808080,
        .edge = 0x000000,
        .taskbar = 0xc0c0c0,
        .taskbar_text = 0x000000,
    },
};

uint32_t ThemeCount(void) { return (uint32_t)(sizeof(k_themes) / sizeof(k_themes[0])); }

const Theme *ThemeAt(uint32_t index) { return index < ThemeCount() ? &k_themes[index] : NULL; }

const Theme *ThemeFind(const char *name)
{
    for (uint32_t i = 0; i < ThemeCount(); i++) {
        if (strcmp(k_themes[i].name, name) == 0)
            return &k_themes[i];
    }
    return NULL;
}

Err ThemeSave(const char *name)
{
    FsdConn fsd = {0};
    Err rc = FsdConnect(&fsd, FSD_SHM_DEFAULT);
    if (rc != ZUZU_OK)
        return rc;
    uint32_t fd;
    rc = FsdOpen(&fsd, THEME_SETTING_PATH, FSD_MODE_WRITE | FSD_MODE_CREATE_ALWAYS, &fd);
    if (rc == ZUZU_OK) {
        uint32_t put = 0;
        rc = FsdWrite(&fsd, fd, name, (uint32_t)strlen(name), &put);
        FsdClose(&fsd, fd);
    }
    FsdDetach(&fsd);
    return rc;
}

Err ThemeLoadSaved(char *name, uint32_t size)
{
    name[0] = '\0';
    if (size < 2)
        return ERR_BADARG;
    FsdConn fsd = {0};
    Err rc = FsdConnect(&fsd, FSD_SHM_DEFAULT);
    if (rc != ZUZU_OK)
        return rc;
    uint32_t fd;
    uint32_t got = 0;
    rc = FsdOpen(&fsd, THEME_SETTING_PATH, FSD_MODE_READ, &fd);
    if (rc == ZUZU_OK) {
        rc = FsdRead(&fsd, fd, name, size - 1U, &got);
        FsdClose(&fsd, fd);
    }
    FsdDetach(&fsd);
    name[rc == ZUZU_OK ? got : 0] = '\0';
    for (char *p = name; *p; p++) {
        if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            *p = '\0';
            break;
        }
    }
    return rc;
}
