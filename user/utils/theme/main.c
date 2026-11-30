#include <stdio.h>
#include <string.h>
#include <zgfx/theme.h>
#include <zgfx/win.h>
#include <zuzu/zuzu.h>

#define CONNECT_WAIT_MS 2000

static int Usage(void)
{
    printf("usage: theme [<name> | load]\n");
    return 2;
}

static int List(WinConn *conn)
{
    Theme now;
    bool known = WinGetTheme(conn, &now) == ZUZU_OK;
    for (uint32_t i = 0; i < ThemeCount(); i++) {
        const char *name = ThemeAt(i)->name;
        printf("%c %s\n", known && strcmp(name, now.name) == 0 ? '*' : ' ', name);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 2)
        return Usage();
    WinConn conn;
    Err rc = WinConnect(&conn, CONNECT_WAIT_MS);
    if (rc != ZUZU_OK) {
        printf("theme: no window manager: %s\n", StrToError(rc));
        return 1;
    }
    if (argc == 1)
        return List(&conn);

    char name[THEME_NAME_MAX];
    bool load = strcmp(argv[1], "load") == 0;
    if (load) {
        if (ThemeLoadSaved(name, sizeof(name)) != ZUZU_OK || name[0] == '\0')
            return 0;
    } else {
        strncpy(name, argv[1], sizeof(name) - 1);
        name[sizeof(name) - 1] = '\0';
    }
    rc = WinSetTheme(&conn, name);
    if (rc == ERR_NOENT) {
        printf("theme: no theme called %s\n", name);
        return load ? 0 : 1;
    }
    if (rc != ZUZU_OK) {
        printf("theme: %s\n", StrToError(rc));
        return 1;
    }
    if (!load) {
        rc = ThemeSave(name);
        if (rc != ZUZU_OK)
            printf("theme: not saved to %s: %s\n", THEME_SETTING_PATH, StrToError(rc));
    }
    return 0;
}
