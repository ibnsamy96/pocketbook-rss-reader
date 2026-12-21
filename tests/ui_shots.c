/* Host tool: renders every screen in English and Arabic to PNG files.
 * Usage: ui_shots <fonts_dir> <data_dir> <out_dir>
 * The data dir is used read-write: pass a copy. */
#include "gfx.h"
#include "platform.h"
#include "store.h"
#include "text.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- platform hooks */
static const char *input_queue[8];
static int input_n, input_pos;
static int exit_requested;

void platform_text_input(const char *title, const char *initial, int maxlen, int url_keyboard,
                         platform_input_done done, void *ud)
{
    (void)title;
    (void)initial;
    (void)maxlen;
    (void)url_keyboard;
    done(input_pos < input_n ? input_queue[input_pos++] : NULL, ud);
}

int platform_connect(void) { return 0; }
void platform_exit(void) { exit_requested = 1; }

static const char *out_dir;
static int shot_no;

static void shot(const char *name)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s_%02d_%s.png", out_dir, i18n_code(i18n_lang()), ++shot_no, name);
    if (gfx_save_png(path))
        fprintf(stderr, "cannot write %s\n", path);
    else
        printf("%s\n", path);
}

static int find_article(int want_rtl)
{
    for (int i = 0; i < store_article_count(); i++) {
        const article_t *a = store_article(i);
        if (text_is_rtl(a->title) == want_rtl && a->has_image)
            return i;
    }
    return 0;
}

static void run(lang_t lang)
{
    shot_no = 0;
    i18n_set_lang(lang);
    store_set_lang(lang);
    ui_init();
    ui_open_screen(SCR_LIST);
    shot("list");
    ui_key(UIK_NEXT);
    ui_key(UIK_PREV);
    ui_swipe(lang == LANG_AR ? 1 : -1); /* next page */
    shot("list_page2");

    int ar = find_article(1), en = find_article(0);
    ui_open_article(ar);
    shot("article_ar_p1");
    ui_swipe(lang == LANG_AR ? 1 : -1);
    shot("article_ar_p2");
    ui_go_back();
    ui_open_article(en);
    shot("article_en_p1");
    ui_go_back();

    ui_open_screen(SCR_SETTINGS);
    shot("settings");
    ui_goto(SCR_SOURCES);
    shot("sources");
    ui_confirm("Delete this source and its articles?\nبي بي سي عربي", tr(S_DELETE), NULL, NULL);
    if (lang == LANG_AR) {
        ui_tap(0, 0); /* outside: ignored */
    }
    ui_key(UIK_BACK); /* closes the dialog */
    ui_open_screen(SCR_LIST);

    ui_goto(SCR_ADD);
    shot("add_empty");
    input_queue[0] = "مدونة التقنية";
    input_queue[1] = "https://example.com/feed.xml";
    input_n = 2;
    input_pos = 0;
    ui_tap(ui_W / 2, px(116) + px(56) + text_line_height(FS.label) + px(14) + px(40));
    ui_tap(ui_W / 2, px(116) + px(56) + text_line_height(FS.label) + px(14) + px(110) + px(50) +
                         text_line_height(FS.label) + px(14) + px(40));
    shot("add_filled");
    ui_go_back();

    ui_goto(SCR_IMPORT);
    shot("import");
    ui_go_back();

    ui_open_screen(SCR_LIST);
    ui_progress(tr(S_REFRESHING), "الجزيرة نت", 3, 7);
    shot("progress");
    char msg[256];
    int k = snprintf(msg, sizeof(msg), tr(S_NEW_ARTICLES), 42);
    k += snprintf(msg + k, sizeof(msg) - k, "\n");
    snprintf(msg + k, sizeof(msg) - k, tr(S_FAILED_SOURCES), 1);
    ui_message(msg);
    shot("message");
    ui_key(UIK_BACK);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: %s <fonts_dir> <data_dir> <out_dir>\n", argv[0]);
        return 2;
    }
    out_dir = argv[3];
    if (gfx_init(1072, 1448) || text_init(argv[1]) || store_init(argv[2])) {
        fprintf(stderr, "init failed\n");
        return 1;
    }
    run(LANG_EN);
    run(LANG_AR);

    /* Empty state with no data. */
    store_shutdown();
    char empty[1100];
    snprintf(empty, sizeof(empty), "%s/empty", argv[2]);
    store_init(empty);
    for (int l = 0; l < 2; l++) {
        i18n_set_lang((lang_t)l);
        ui_init();
        ui_open_screen(SCR_LIST);
        shot_no = 90;
        shot("empty");
    }
    store_shutdown();
    text_shutdown();
    gfx_shutdown();
    return 0;
}
