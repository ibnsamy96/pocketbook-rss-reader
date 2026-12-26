/* Device entry point: InkView event loop and the platform hooks.
 *
 * Layout next to the binary:
 *   applications/rssreader.app
 *   applications/rssreader/        data dir (fonts/, settings, articles, images) */
#include "applabel.h"
#include "brand.h"
#include "fonts.h"
#include "gfx.h"
#include "i18n.h"
#include "net.h"
#include "platform.h"
#include "prefs.h"
#include "store.h"
#include "text.h"
#include "ui.h"
#include "update.h"
#include "version.h"

#include <inkview.h>
#include <libgen.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char data_dir[1024];
static int ready;
static char init_error[1400];

/* ---- pointer: one press becomes a tap or a horizontal swipe */
static int down_x, down_y, down_active, holding;

/* A hold starts only if the finger stayed near where it went down. */
static void pointer_hold(int x, int y)
{
    if (!down_active || holding)
        return;
    int near = ScreenWidth() / 16;
    if (abs(x - down_x) > near || abs(y - down_y) > near)
        return;
    if (ui_hold(down_x, down_y))
        holding = 1;
}

static void pointer_up(int x, int y)
{
    if (holding) {
        holding = 0;
        down_active = 0;
        ui_release(x, y);
        return;
    }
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

/* ---- background work and timers */
typedef struct {
    void (*fn)(void *);
    void *ud;
} task_t;

static void *task_main(void *p)
{
    task_t t = *(task_t *)p;
    free(p);
    t.fn(t.ud);
    return NULL;
}

int platform_run_async(void (*fn)(void *ud), void *ud)
{
    task_t *t = malloc(sizeof(*t));
    if (!t)
        return -1;
    t->fn = fn;
    t->ud = ud;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_t th;
    int rc = pthread_create(&th, &attr, task_main, t);
    pthread_attr_destroy(&attr);
    if (rc) {
        free(t);
        return -1;
    }
    return 0;
}

static void (*timer_cb)(void);

static void timer_proc(void)
{
    void (*cb)(void) = timer_cb;
    timer_cb = NULL;
    if (cb)
        cb();
}

void platform_timer(int ms, void (*cb)(void))
{
    timer_cb = cb;
    SetHardTimer("rssreader_tick", timer_proc, ms);
}

int platform_open_file(const char *path) { return OpenBook(path, "", 0) >= 0 ? 0 : -1; }

int platform_library_scan(void)
{
    /* The reader's file scanner listens for this; the app itself doesn't get it. */
    int rc = SendEventTo(OTHERTASKS, EVT_STARTSCAN, 0, 0);
    fprintf(stderr, "rssreader: library scan requested, rc %d\n", rc);
    return rc < 0 ? -1 : 0;
}

void platform_exit(void) { CloseApp(); }

/* The firmware's dark (inverted) screen setting, where it has one. Keys seen
 * in global.cfg differ between firmware versions; the debug report lists
 * the candidates so this can be checked on a reader. */
static int panel_invert = -1; /* set by EVT_PANEL_SETREADINGMODE_INVERT */

int platform_device_dark(void)
{
    if (panel_invert >= 0)
        return panel_invert;
    iconfig *cfg = GetGlobalConfig();
    if (!cfg)
        return 0;
    static const char *keys[] = {"invert_screen", "inverted", "night_mode", "dark_mode", "invertmode"};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
        if (ReadInt(cfg, keys[i], 0) > 0)
            return 1;
    return 0;
}

const char *platform_storage_root(void) { return "/mnt/ext1"; }

/* ---- startup */

/* The data folder sits next to the binary. /proc/self/exe is used because the
 * firmware may start the app with a relative argv[0]. */
static void find_data_dir(const char *argv0)
{
    char exe[1024];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n > 0)
        exe[n] = 0;
    else
        snprintf(exe, sizeof(exe), "%s", argv0);
    if (strchr(exe, '/'))
        snprintf(data_dir, sizeof(data_dir), "%s/rssreader", dirname(exe));
    else
        snprintf(data_dir, sizeof(data_dir), "/mnt/ext1/applications/rssreader");
}

/* Startup problems are shown with the firmware's own font (ours may be the
 * thing that is missing) and stay on screen until a key or tap. */
static void show_init_error(void)
{
    ClearScreen();
    ifont *f = OpenFont("LiberationSans", 32, 1);
    if (f)
        SetFont(f, BLACK);
    DrawTextRect(60, 120, ScreenWidth() - 120, ScreenHeight() - 240, init_error, ALIGN_LEFT | VALIGN_TOP);
    FullUpdate();
    if (f)
        CloseFont(f);
}

static const char *report_path; /* --report-saved <file> */
#define REPORT_SHOWN_MARK "/tmp/rssreader-report-shown" /* checked by rssreader-debug.app */

static int init_app(void)
{
    if (gfx_init(ScreenWidth(), ScreenHeight()) || text_init()) {
        snprintf(init_error, sizeof(init_error), "Al-Saheefa: not enough memory.");
        return -1;
    }
    if (store_init(data_dir)) {
        snprintf(init_error, sizeof(init_error), "Al-Saheefa cannot write to:\n%s\n\nPress any key to close.",
                 data_dir);
        return -1;
    }
    store_add_defaults_if_new();
    /* The app's own font first: Automatic uses it, and it draws any letter
     * the chosen font lacks. Then the reader's fonts, to choose from: the
     * folder users copy fonts into (also used by the reader's book app), the
     * SD card, then the firmware's. */
    {
        char own[1100];
        snprintf(own, sizeof(own), "%s/fonts", data_dir);
        fonts_add_dir(own, FONT_BUNDLED);
    }
    fonts_add_dir(USERFONTDIR, FONT_ADDED);
    fonts_add_dir(USERDATA2 "/fonts", FONT_ADDED);
    fonts_add_dir(SYSTEMFONTDIR, FONT_DEVICE);
    fonts_scan();
    if (fonts_apply()) {
        snprintf(init_error, sizeof(init_error),
                 "Al-Saheefa found no font it can use in:\n%s\n%s\n\nCopy a .ttf font into %s and open the app "
                 "again.\n\nPress any key to close.",
                 SYSTEMFONTDIR, USERFONTDIR, USERFONTDIR);
        return -1;
    }
    if (store_font_regular() && text_set_font(store_font_regular(), store_font_bold()))
        fprintf(stderr, "rssreader: saved font not found, using Automatic\n");
    else if (!store_font_regular())
        text_set_font(NULL, NULL);
    {
        /* The name on the Applications screen, in the reader's language
         * (src/applabel.h). It shows after the reader restarts. */
        const char *lang = currentLang();
        static const char *const stock[] = {SYSTEMLANGPATH, "/ebrmain/cramfs/language"};
        applabel_result_t r = applabel_update(lang, USERLANGPATH, stock, 2);
        const char *now = GetLangText("@Rssreader");
        fprintf(stderr, "rssreader: app label for language %s: %s; the reader shows \"%s\"\n", lang ? lang : "-",
                applabel_result_name(r), now ? now : "-");
    }
    {
        /* The app's name has its own two fonts (not reading fonts). */
        char bdir[1100];
        snprintf(bdir, sizeof(bdir), "%s/fonts/brand", data_dir);
        if (brand_load(bdir))
            fprintf(stderr, "rssreader: the name's fonts are missing in %s, using the bold font\n", bdir);
    }
    {
        const font_family_t *fb = fonts_fallback(), *am = fonts_auto_main();
        fprintf(stderr, "rssreader: fonts: %d found, fallback %s, automatic main %s, Arabic %s\n",
                fonts_count() - 1, fb ? fb->regular : "-", am ? am->regular : "(fallback)",
                fonts_arabic_ok() ? "yes" : "NO");
    }
    /* Arabic needs a font with Arabic letters: show English until one is found. */
    i18n_set_lang(store_lang() == LANG_AR && !fonts_arabic_ok() ? LANG_EN : store_lang());
    /* Newer firmware builds curl with OpenSSL, which needs a CA bundle when
     * the system one is missing; NSS builds ignore it. */
    char ca[1100];
    snprintf(ca, sizeof(ca), "%s/cacert.pem", data_dir);
    net_init(ca);
    ui_init();
    if (report_path) {
        ui_show_report(report_path); /* only this screen (rssreader-debug.app) */
        /* Tells the debug launcher the screen came up (no fallback message needed). */
        FILE *f = fopen(REPORT_SHOWN_MARK, "w");
        if (f)
            fclose(f);
    }
    else
        guide_on_start(); /* the tour on first start, What's new after an update */
    return 0;
}

static int handler(int type, int par1, int par2)
{
    switch (type) {
    case EVT_INIT:
        SetPanelType(PANEL_DISABLED);
        fprintf(stderr, "rssreader %s: start, data dir %s, screen %dx%d depth %d\n", APP_VERSION, data_dir,
                ScreenWidth(), ScreenHeight(), GetHardwareDepth());
        ready = init_app() == 0;
        if (!ready)
            fprintf(stderr, "rssreader: %s\n", init_error);
        break;
    case EVT_SHOW:
        if (ready)
            ui_redraw_full();
        else
            show_init_error();
        break;
    case EVT_BACKGROUND:
        if (ready)
            ui_app_background();
        break;
    case EVT_FOREGROUND:
        if (ready)
            ui_app_foreground();
        break;
    case EVT_PANEL_SETREADINGMODE_INVERT:
        panel_invert = !(panel_invert > 0);
        if (ready && prefs_theme_mode() == THEME_DEVICE) {
            ui_apply_theme();
            ui_redraw_full();
        }
        return 1;
    case EVT_POINTERDOWN:
        down_x = par1;
        down_y = par2;
        down_active = 1;
        holding = 0;
        break;
    case EVT_POINTERLONG:
    case EVT_POINTERHOLD:
        if (ready)
            pointer_hold(par1, par2);
        break;
    case EVT_POINTERMOVE:
    case EVT_POINTERDRAG:
        if (ready && holding)
            ui_drag(par1, par2);
        break;
    case EVT_POINTERUP:
        if (ready)
            pointer_up(par1, par2);
        else
            CloseApp();
        break;
    case EVT_KEYPRESS:
        if (!ready) {
            CloseApp();
            return 1;
        }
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
            if (!ui_shutdown()) {
                /* A download is still saving: freeing its data could crash
                 * it mid-save. The process ends anyway. */
                fprintf(stderr, "rssreader: exit while a download was still running\n");
                break;
            }
            store_shutdown();
            net_shutdown();
            fonts_shutdown();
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
    if (argc > 1 && !strcmp(argv[1], "--version")) {
        printf("%s\n", APP_VERSION);
        return 0;
    }
    find_data_dir(argv[0]);
    if (argc > 2 && !strcmp(argv[1], "--report-saved")) {
        /* Run by rssreader-debug.app after it wrote its report: show where
         * it is. The log of the real run is left as it was. */
        report_path = argv[2];
        InkViewMain(handler);
        return 0;
    }
    /* Keep a log of the last run next to the data (helps debugging on the device).
     * It is run.log, not .txt, so the reader's library doesn't list it as a book;
     * rssreader-debug.app copies it into its .txt report. */
    char log_path[1100];
    /* Delete what older versions installed and this one no longer ships
     * (packaging/removed-files.txt): an update done by an older updater, or
     * a zip copied over an old install, leaves those files behind. */
    char apps_dir[1100];
    snprintf(apps_dir, sizeof(apps_dir), "%s", data_dir);
    char *slash = strrchr(apps_dir, '/');
    if (slash && slash != apps_dir) {
        *slash = 0;
        update_remove_obsolete(apps_dir);
    }
    snprintf(log_path, sizeof(log_path), "%s/run.log", data_dir);
    if (freopen(log_path, "w", stderr))
        setvbuf(stderr, NULL, _IOLBF, 0);
    InkViewMain(handler);
    return 0;
}
