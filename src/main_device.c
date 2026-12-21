/* Device entry point (temporary: renders the Arabic text test on the device). */
#include "gfx.h"
#include "text.h"

#include <inkview.h>
#include <libgen.h>
#include <stdio.h>
#include <string.h>

static char font_dir[1024];

static int handler(int type, int par1, int par2)
{
    (void)par1;
    (void)par2;
    if (type == EVT_INIT) {
        gfx_init(ScreenWidth(), ScreenHeight());
        if (text_init(font_dir))
            fprintf(stderr, "font load failed: %s\n", font_dir);
    } else if (type == EVT_SHOW) {
        gfx_clear(GFX_WHITE);
        int m = 60, w = gfx_width() - 2 * m, y = 80;
        y += text_draw_simple("مرحبا بالعالم — RSS Reader", 40, TFONT_BOLD, m, y, w, 0, TALIGN_START, GFX_BLACK);
        y += 30;
        text_draw_simple("قال الرئيس في مؤتمر صحفي يوم 15 مارس 2024 إن شركة Apple ستفتتح فرعاً جديداً في القاهرة.",
                         32, TFONT_REGULAR, m, y, w, 0, TALIGN_START, GFX_BLACK);
        gfx_update_all(1);
    } else if (type == EVT_KEYPRESS || type == EVT_POINTERUP) {
        CloseApp();
    } else if (type == EVT_EXIT) {
        text_shutdown();
        gfx_shutdown();
    }
    return 0;
}

int main(int argc, char **argv)
{
    (void)argc;
    char exe[1024];
    snprintf(exe, sizeof(exe), "%s", argv[0]);
    snprintf(font_dir, sizeof(font_dir), "%s/rssreader/fonts", dirname(exe));
    InkViewMain(handler);
    return 0;
}
