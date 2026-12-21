/* Host tool: renders every screen in English and Arabic to PNG files.
 * Usage: ui_shots <fonts_dir> <data_dir> <out_dir>
 * The data dir is used read-write: pass a copy. */
#include "fonts.h"
#include "gfx.h"
#include "icons.h"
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

static const char *storage_root = ".";
const char *platform_storage_root(void) { return storage_root; }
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
    screen_article.action(ACT_SHARE, 0);
    shot("share_en");
    ui_go_back();
    ui_go_back();
    ui_open_article(ar);
    screen_article.action(ACT_SHARE, 0);
    shot("share_ar");
    ui_go_back();
    ui_go_back();

    ui_open_screen(SCR_SETTINGS);
    shot("settings");
    ui_go_back();

    /* Search: English (any case), Arabic without hamza (matches إيران),
     * nothing found; an article opened from the results. */
    ui_open_screen(SCR_LIST);
    input_queue[0] = "GIFT";
    input_queue[1] = "ايران";
    input_queue[2] = "xyzzy";
    input_n = 3;
    input_pos = 0;
    screen_list.action(ACT_SEARCH, 0);
    shot("search_en");
    screen_search.action(ACT_SEARCH, 0);
    shot("search_ar");
    ui_tap(536, 330); /* first result */
    shot("search_opened");
    ui_go_back();
    shot("search_back");
    screen_search.action(ACT_SEARCH, 0);
    shot("search_none");
    ui_go_back();
    input_n = input_pos = 0;

    /* Fonts: the list, an English-only font chosen (Arabic falls back), the
     * list and an article in it, the help page, then the default again. */
    ui_goto(SCR_FONTS);
    shot("fonts");
    int serif = -1;
    for (int i = 0; i < fonts_count(); i++)
        if (strcmp(fonts_get(i)->family, "DejaVu Serif") == 0)
            serif = i;
    if (serif >= 0) {
        screen_fonts.action(ACT_PICK_FONT, serif);
        shot("fonts_serif");
        ui_go_back();
        ui_open_article(ar);
        shot("article_ar_serif");
        ui_go_back();
        ui_open_article(en);
        shot("article_en_serif");
        ui_go_back();
        ui_open_screen(SCR_LIST);
        shot("list_serif");
        ui_goto(SCR_SETTINGS);
        shot("settings_serif");
        ui_goto(SCR_FONTS);
        screen_fonts.action(ACT_PICK_FONT, 0);
        ui_go_back();
        ui_go_back();
    }
    ui_goto(SCR_FONTS);
    screen_fonts.action(ACT_FONT_HELP, 0);
    shot("font_help");
    ui_go_back();
    ui_go_back();

    /* Manage sources: select two, ask to delete, cancel. */
    ui_goto(SCR_SOURCES);
    shot("sources");
    screen_sources.action(ACT_TOGGLE, 0);
    screen_sources.action(ACT_TOGGLE, 2);
    shot("sources_selected");
    screen_sources.action(ACT_DELETE_SELECTED, 0);
    shot("delete_confirm");
    ui_key(UIK_BACK);
    screen_sources.action(ACT_SELECT_ALL, 0); /* selects all */
    screen_sources.action(ACT_SELECT_ALL, 0); /* clears */

    /* Details of an imported source, then a new one. */
    source_edit_open(1);
    shot("source_details");
    ui_go_back();
    source_edit_open(-1);
    shot("add_empty");
    input_queue[0] = "مدونة التقنية";
    input_queue[1] = "https://example.com/blog/feeds/all-posts/rss.xml?category=technology&lang=ar";
    input_n = 2;
    input_pos = 0;
    screen_edit.action(ACT_EDIT_FIELD, 0);
    screen_edit.action(ACT_EDIT_FIELD, 1);
    shot("add_filled");
    ui_go_back();

    /* Import: link, then a local file. */
    ui_goto(SCR_IMPORT);
    shot("import");
    screen_import.action(ACT_CHOOSE_FILE, 0);
    shot("files");
    screen_files.action(ACT_PICK_FILE, 0);
    shot("file_imported");
    ui_key(UIK_BACK);

    ui_do_export();
    shot("exported");
    ui_key(UIK_BACK);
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

/* All icons at a few sizes, black on white and white on black. */
static void icon_sheet(void)
{
    gfx_clear(GFX_WHITE);
    static const int sizes[3] = {40, 64, 100};
    int y = 40;
    for (int k = 0; k < 3; k++) {
        int s = sizes[k];
        for (int i = 0; i <= ICON_SHARE; i++)
            icon_draw((icon_t)i, 30 + i * (s + 24), y, s, GFX_BLACK);
        y += s + 30;
        gfx_fill(0, y, 1072, s + 40, GFX_BLACK);
        for (int i = 0; i <= ICON_SHARE; i++)
            icon_draw((icon_t)i, 30 + i * (s + 24), y + 20, s, GFX_WHITE);
        y += s + 70;
    }
    char path[1024];
    snprintf(path, sizeof(path), "%s/icons.png", out_dir);
    gfx_save_png(path);
    printf("%s\n", path);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: %s <fonts_dir> <data_dir> <out_dir>\n", argv[0]);
        return 2;
    }
    out_dir = argv[3];
    storage_root = argv[2];
    if (gfx_init(1072, 1448) || text_init(argv[1]) || store_init(argv[2])) {
        fprintf(stderr, "init failed\n");
        return 1;
    }
    icon_sheet();
    /* The device's folders; the host's DejaVu fonts stand in for the
     * reader's own fonts. */
    fonts_add_dir(argv[1], FONT_BUNDLED);
    fonts_add_dir("/mnt/ext1/system/fonts", FONT_ADDED);
    fonts_add_dir("/usr/share/fonts/truetype/dejavu", FONT_DEVICE);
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
    fonts_shutdown();
    text_shutdown();
    gfx_shutdown();
    return 0;
}
