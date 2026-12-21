/* Device entry point: InkView event loop and the platform hooks.
 *
 * Layout next to the binary:
 *   applications/rssreader.app
 *   applications/rssreader/        data dir (fonts/, settings, articles, images) */
#include "gfx.h"
#include "i18n.h"
#include "net.h"
#include "platform.h"
#include "store.h"
#include "text.h"
#include "ui.h"

#include <inkview.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char data_dir[1024];
static int ready;

/* ---- pointer: one press becomes a tap or a horizontal swipe */
static int down_x, down_y, down_active;

static void pointer_up(int x, int y)
{
    if (!down_active)
        return;
    down_active = 0;
    int dx = x - down_x, dy = y - down_y;
    int threshold = ScreenWidth() / 8;
    if (abs(dx) > threshold && abs(dx) > 2 * abs(dy))
        ui_swipe(dx > 0 ? 1 : -1);
    else if (abs(dx) < threshold / 2 && abs(dy) < threshold / 2)
        ui_tap(down_x, down_y);
}

/* ---- keyboard */
static char kbd_buf[2048];
static platform_input_done kbd_done;
static void *kbd_ud;

static void kbd_handler(char *text)
{
    platform_input_done done = kbd_done;
    kbd_done = NULL;
    if (done)
        done(text, kbd_ud);
}

void platform_text_input(const char *title, const char *initial, int maxlen, int url_keyboard,
                         platform_input_done done, void *ud)
{
    if (maxlen <= 0 || maxlen >= (int)sizeof(kbd_buf))
        maxlen = (int)sizeof(kbd_buf) - 1;
    snprintf(kbd_buf, sizeof(kbd_buf), "%s", initial ? initial : "");
    kbd_done = done;
    kbd_ud = ud;
    OpenKeyboard(title, kbd_buf, maxlen, url_keyboard ? KBD_URL : KBD_NORMAL, kbd_handler);
}

int platform_connect(void) { return net_connect(); }

void platform_exit(void) { CloseApp(); }

/* ---- events */
static int init_app(void)
{
    char fonts[1100];
    snprintf(fonts, sizeof(fonts), "%s/fonts", data_dir);
    if (gfx_init(ScreenWidth(), ScreenHeight()))
        return -1;
    if (text_init(fonts)) {
        fprintf(stderr, "rssreader: cannot load fonts from %s\n", fonts);
        return -1;
    }
    if (store_init(data_dir)) {
        fprintf(stderr, "rssreader: cannot open %s\n", data_dir);
        return -1;
    }
    store_add_defaults_if_new();
    i18n_set_lang(store_lang());
    net_init(NULL);
    ui_init();
    return 0;
}

static int handler(int type, int par1, int par2)
{
    switch (type) {
    case EVT_INIT:
        SetPanelType(PANEL_DISABLED);
        ready = init_app() == 0;
        if (!ready) {
            Message(ICON_ERROR, "RSS Reader", "Missing files in applications/rssreader/fonts", 5000);
            CloseApp();
        }
        break;
    case EVT_SHOW:
        if (ready)
            ui_redraw_full();
        break;
    case EVT_POINTERDOWN:
        down_x = par1;
        down_y = par2;
        down_active = 1;
        break;
    case EVT_POINTERUP:
        if (ready)
            pointer_up(par1, par2);
        break;
    case EVT_KEYPRESS:
        if (!ready)
            break;
        switch (par1) {
        case IV_KEY_NEXT:
        case IV_KEY_NEXT2:
        case IV_KEY_RIGHT:
            ui_key(UIK_NEXT);
            return 1;
        case IV_KEY_PREV:
        case IV_KEY_PREV2:
        case IV_KEY_LEFT:
            ui_key(UIK_PREV);
            return 1;
        case IV_KEY_BACK:
            ui_key(UIK_BACK);
            return 1;
        case IV_KEY_MENU:
            ui_key(UIK_MENU);
            return 1;
        default:
            break;
        }
        break;
    case EVT_EXIT:
        if (ready) {
            store_shutdown();
            net_shutdown();
            text_shutdown();
            gfx_shutdown();
        }
        break;
    default:
        break;
    }
    return 0;
}

int main(int argc, char **argv)
{
    (void)argc;
    char exe[1024];
    snprintf(exe, sizeof(exe), "%s", argv[0]);
    snprintf(data_dir, sizeof(data_dir), "%s/rssreader", dirname(exe));
    InkViewMain(handler);
    return 0;
}
