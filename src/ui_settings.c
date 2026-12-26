/* Settings: interface language, font, sources, device Library, version, updates and the guide. */
#include "brand.h"
#include "fonts.h"
#include "icons.h"
#include "platform.h"
#include "prefs.h"
#include "stats.h"
#include "store.h"
#include "tags.h"
#include "ui_internal.h"
#include "update.h"
#include "util.h"
#include "version.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static settings_section_t section;

static const char *theme_name(void)
{
    static const str_id k[] = {S_THEME_DEVICE, S_THEME_LIGHT, S_THEME_DARK, S_THEME_CUSTOM};
    return tr(k[prefs_theme_mode()]);
}

const char *settings_mode_name(int m)
{
    static const str_id k[] = {S_RM_STANDARD, S_RM_CONTRAST, S_RM_EASY, S_RM_LARGE, S_RM_CUSTOM};
    return tr(k[m]);
}

const char *settings_font_name(void)
{
    static char autoname[160];
    snprintf(autoname, sizeof(autoname), tr(S_FONT_AUTO), fonts_auto_name());
    return store_font_regular() ? store_font_family() : autoname;
}

/* ---- the hub: one row per section */

static void draw_hub(void)
{
    draw_header(tr(S_SETTINGS), 1, NULL);
    int y = px(116) + px(10);
    const int rh = px(150);
    char sum[256];

    const char *ar_name = fonts_arabic_ok() ? tr(S_LANG_NAME_AR) : "Arabic";
    draw_nav_row(y, rh, ICON_GLOBE, tr(S_LANGUAGE), i18n_lang() == LANG_AR ? ar_name : tr(S_LANG_NAME_EN),
                 ACT_SECTION, SEC_LANGUAGE);
    y += rh;
    snprintf(sum, sizeof(sum), "%s \xC2\xB7 %s", theme_name(), settings_mode_name(prefs_reading_mode()));
    draw_nav_row(y, rh, ICON_CONTRAST, tr(S_APPEARANCE), sum, ACT_GOTO, SCR_DISPLAY);
    y += rh;
    snprintf(sum, sizeof(sum), tr(S_SUM_READING), settings_font_name(), prefs_reading()->body);
    draw_nav_row(y, rh, ICON_TEXT, tr(S_READING), sum, ACT_GOTO, SCR_READING);
    y += rh;
    {
        stats_summary_t st;
        char today[48];
        stats_compute(&st, time(NULL));
        int m = (int)((st.today_sec + 30) / 60);
        format_minutes(m, today, sizeof(today));
        snprintf(sum, sizeof(sum), tr(S_SUM_STATS), today, st.streak);
        draw_nav_row(y, rh, ICON_CHART, tr(S_STATISTICS), sum, ACT_STATS, 0);
        y += rh;
    }
    snprintf(sum, sizeof(sum), tr(S_SUM_SOURCES), store_source_count(), store_words_count(KW_SUGGEST),
             store_words_count(KW_EXCLUDE), tags_count());
    draw_nav_row(y, rh, ICON_RSS, tr(S_SOURCES_WORDS), sum, ACT_SECTION, SEC_SOURCES);
    y += rh;
    draw_nav_row(y, rh, ICON_BOOKS, tr(S_LIBRARY), tr(store_library_visible() ? S_LIB_SHOWN : S_LIB_HIDDEN),
                 ACT_SECTION, SEC_LIBRARY);
    y += rh;
    snprintf(sum, sizeof(sum), tr(S_SUM_ABOUT), APP_VERSION);
    draw_nav_row(y, rh, ICON_INFO, tr(S_UPDATES), sum, ACT_SECTION, SEC_ABOUT);
}

/* ---- the simple sections */

static void draw_language(int y)
{
    const int m = px(48), w = ui_W - 2 * m;
    int bh = px(104), half = w / 2;
    lang_t cur = i18n_lang();
    draw_button(m, y, half, bh, tr(S_LANG_NAME_EN), cur == LANG_EN ? BTN_FILLED : BTN_OUTLINE, ACT_LANG, LANG_EN);
    /* Without an Arabic font its own name would be empty boxes. */
    const char *ar_name = fonts_arabic_ok() ? tr(S_LANG_NAME_AR) : "Arabic";
    draw_button(m + half - px(3), y, w - half + px(3), bh, ar_name, cur == LANG_AR ? BTN_FILLED : BTN_OUTLINE,
                ACT_LANG, LANG_AR);
    y += bh + px(30);
    if (!fonts_arabic_ok()) /* always in English: Arabic letters can't be drawn */
        text_draw_simple(tr(S_NO_ARABIC_FONT), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 3, align_start(), GFX_DARK);
}

static void draw_sources(int y)
{
    const int rh = px(170);
    char d[256];
    snprintf(d, sizeof(d), tr(S_SOURCES_D), store_source_count());
    draw_nav_row(y, rh, ICON_RSS, tr(S_MANAGE_SOURCES), d, ACT_SOURCES, 0);
    y += rh;
    snprintf(d, sizeof(d), tr(S_SUGGEST_D), store_words_count(KW_SUGGEST));
    draw_nav_row(y, rh, ICON_STAR_OUTLINE, tr(S_SUGGESTED_WORDS), d, ACT_KEYWORDS, 0);
    y += rh;
    snprintf(d, sizeof(d), tr(S_EXCLUDE_D), store_words_count(KW_EXCLUDE));
    draw_nav_row(y, rh, ICON_CROSS, tr(S_EXCLUDED_WORDS), d, ACT_EXCLUDED, 0);
    y += rh;
    draw_nav_row(y, rh, ICON_TAG, tr(S_TAGS), tr(S_TAGS_D), ACT_TAGS, 0);
}

static void draw_library(int y)
{
    const int m = px(48), w = ui_W - 2 * m;
    y += draw_check_row(y, tr(S_LIBRARY_SHOW), store_library_visible(), ACT_LIBRARY_TOGGLE, 0);
    y += px(10);
    text_draw_simple(tr(S_LIBRARY_NOTE), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 3, align_start(), GFX_DARK);
}

/* About & help opens like a newspaper's masthead: the name in the
 * interface language, then in the other one, between rules, with a dateline
 * (version), then what the name means. */
static void draw_about(int y)
{
    const int m = px(48), w = ui_W - 2 * m;
    brand_name_t first = i18n_lang() == LANG_AR ? BRAND_NAME_AR : BRAND_NAME_EN;
    brand_name_t second = first == BRAND_NAME_AR ? BRAND_NAME_EN : BRAND_NAME_AR;
    gfx_hline(m, y, w, px(6), GFX_BLACK);
    y += px(6) + px(4);
    gfx_hline(m, y, w, px(2), GFX_BLACK);
    y += px(2) + px(20);
    y += brand_draw(first, px(104), m, y, w, TALIGN_CENTER, GFX_BLACK);
    y += brand_draw(second, px(54), m, y, w, TALIGN_CENTER, GFX_BLACK);
    y += px(18);
    gfx_hline(m, y, w, px(2), GFX_BLACK);
    y += px(2) + px(14);
    char ver[96], line[256];
    snprintf(ver, sizeof(ver), tr(S_VERSION_N), APP_VERSION);
    snprintf(line, sizeof(line), "%s \xC2\xB7 %s", ver, tr(S_ABOUT_DATELINE));
    text_draw_simple(line, FS.meta, TFONT_REGULAR, m, y, w, 1, TALIGN_CENTER, GFX_DARK);
    y += text_line_height(FS.meta) + px(14);
    gfx_hline(m, y, w, px(2), GFX_BLACK);
    y += px(2) + px(30);
    y += text_draw_simple(tr(S_BRAND_SAID), FS.summary, TFONT_REGULAR, m, y, w, 2, TALIGN_CENTER, GFX_BLACK);
    y += px(40);
    const int bh = px(100), gap = px(22);
    draw_button(m, y, w, bh, tr(S_STORY_TITLE), BTN_FILLED, ACT_STORY, 0);
    y += bh + gap;
    draw_button(m, y, w, bh, tr(S_CHECK_UPDATES), BTN_OUTLINE, ACT_CHECK_UPDATES, 0);
    y += bh + gap;
    draw_button(m, y, w, bh, tr(S_HOW_TO_USE), BTN_OUTLINE, ACT_HOW_TO_USE, 0);
    y += bh + gap;
    draw_button(m, y, w, bh, tr(S_LICENSES), BTN_OUTLINE, ACT_LICENSES, 0);
}

static void draw_section(void)
{
    static const str_id titles[] = {S_LANGUAGE, S_SOURCES_WORDS, S_LIBRARY, S_UPDATES};
    draw_header(tr(titles[section]), 1, NULL);
    int y = px(116) + px(40);
    switch (section) {
    case SEC_LANGUAGE: draw_language(y); break;
    case SEC_SOURCES: draw_sources(px(116) + px(10)); break;
    case SEC_LIBRARY: draw_library(y); break;
    case SEC_ABOUT: draw_about(y); break;
    }
}

void settings_open_section(settings_section_t s)
{
    section = s;
    ui_goto(SCR_SECTION);
}

/* ---- updates */

static update_info_t pending; /* the release offered in the dialog */

/* The folder holding rssreader.app: the parent of the data folder. */
static void apps_dir(char *buf, size_t n)
{
    snprintf(buf, n, "%s", store_dir());
    char *slash = strrchr(buf, '/');
    if (slash && slash != buf)
        *slash = 0;
}

static const char *failure_text(int r)
{
    switch (r) {
    case UPD_NO_SERVER: return tr(S_UPDATE_NO_SERVER);
    case UPD_WRITE_FAILED: return tr(S_UPDATE_WRITE);
    default: return tr(S_UPDATE_BAD);
    }
}

static void close_app(int yes, void *ud)
{
    (void)yes;
    (void)ud;
    platform_exit();
}

static void close_app_timer(void) { platform_exit(); }

void settings_update_installed(int result, const char *version)
{
    update_info_free(&pending);
    if (result == UPD_CANCELLED) {
        ui_message(tr(S_UPDATE_CANCELLED));
        return;
    }
    if (result != UPD_OK) {
        ui_message(failure_text(result));
        return;
    }
    char msg[512];
    snprintf(msg, sizeof(msg), tr(S_UPDATE_DONE), version);
    ui_message_then(msg, close_app, NULL); /* OK closes at once */
    platform_timer(8000, close_app_timer); /* otherwise it closes by itself */
}

/* The update runs in a worker thread; the UI thread polls its progress
 * (atomics, below) and draws the box with Cancel. */
#define UPD_TICK_MS 300
static int upd_active;    /* the box is shown (UI thread) */
static int upd_staged;    /* ui_shots: shown without a worker */
static int upd_cancel;    /* set by Cancel, read by update_install */
static int upd_finished;  /* set by the worker at the end */
static int upd_result;
static int upd_phase, upd_file, upd_files;
static long upd_done, upd_total;
static int shown_phase = -1, shown_pct = -1, shown_cancel, shown_button = -1;
static char upd_version[32];

int settings_update_active(void) { return upd_active; }

static void progress_cb(update_phase_t phase, long done, long total, int file, int files, void *ud)
{
    (void)ud;
    __atomic_store_n(&upd_done, done, __ATOMIC_RELAXED);
    __atomic_store_n(&upd_total, total, __ATOMIC_RELAXED);
    __atomic_store_n(&upd_file, file, __ATOMIC_RELAXED);
    __atomic_store_n(&upd_files, files, __ATOMIC_RELAXED);
    __atomic_store_n(&upd_phase, (int)phase, __ATOMIC_RELEASE);
}

static int pct_now(void)
{
    long done = __atomic_load_n(&upd_done, __ATOMIC_RELAXED), total = __atomic_load_n(&upd_total, __ATOMIC_RELAXED);
    int pct = total > 0 ? (int)(done * 100 / total) : 0;
    return pct > 100 ? 100 : pct < 0 ? 0 : pct;
}

/* Once the last file is in place a cancel is too late: no button then. */
static int past_return(void)
{
    int phase = __atomic_load_n(&upd_phase, __ATOMIC_ACQUIRE);
    int file = __atomic_load_n(&upd_file, __ATOMIC_RELAXED), files = __atomic_load_n(&upd_files, __ATOMIC_RELAXED);
    return phase == UPD_PHASE_INSTALL && files > 0 && file >= files;
}

void settings_update_draw(int update)
{
    if (!upd_active)
        return;
    int phase = __atomic_load_n(&upd_phase, __ATOMIC_ACQUIRE), pct = pct_now();
    int cancelling = __atomic_load_n(&upd_cancel, __ATOMIC_RELAXED);
    char line[128];
    const char *note;
    if (phase == UPD_PHASE_DOWNLOAD) {
        char a[16], b[16];
        snprintf(a, sizeof(a), "%.1f", __atomic_load_n(&upd_done, __ATOMIC_RELAXED) / 1048576.0);
        snprintf(b, sizeof(b), "%.1f", __atomic_load_n(&upd_total, __ATOMIC_RELAXED) / 1048576.0);
        snprintf(line, sizeof(line), tr(S_UPDATE_DOWNLOADING), a, b, pct);
        note = tr(S_UPDATE_REOPEN);
    } else {
        snprintf(line, sizeof(line), tr(S_UPDATE_INSTALLING), pct);
        note = tr(past_return() ? S_UPDATE_ALMOST : S_UPDATE_DONT_CLOSE);
    }
    int button = past_return() ? 0 : cancelling ? 2 : 1;
    ui_progress_box(tr(S_UPDATING), line, note, pct, 100,
                    button == 0 ? NULL : button == 2 ? tr(S_UPDATE_CANCELLING) : tr(S_CANCEL),
                    button == 1 ? ACT_UPDATE_CANCEL : ACT_NONE, update);
    shown_phase = phase;
    shown_pct = pct;
    shown_cancel = cancelling;
    shown_button = button;
}

void settings_update_cancel(void)
{
    if (!upd_active || upd_staged || __atomic_load_n(&upd_cancel, __ATOMIC_RELAXED) || past_return())
        return;
    __atomic_store_n(&upd_cancel, 1, __ATOMIC_RELAXED);
    ui_refresh_screen(0); /* the box loses its hit area under the new button */
}

static void upd_tick(void)
{
    if (!upd_active || upd_staged)
        return;
    if (__atomic_load_n(&upd_finished, __ATOMIC_ACQUIRE)) {
        upd_active = 0;
        settings_update_installed(upd_result, upd_version);
        return;
    }
    /* e-ink redraws are slow: only when the bar moved 2% or the box changed. */
    int phase = __atomic_load_n(&upd_phase, __ATOMIC_ACQUIRE), pct = pct_now();
    int button = past_return() ? 0 : __atomic_load_n(&upd_cancel, __ATOMIC_RELAXED) ? 2 : 1;
    if (phase != shown_phase || button != shown_button || pct - shown_pct >= 2 || pct < shown_pct ||
        (pct == 100 && shown_pct != 100)) {
        if (button != shown_button)
            ui_refresh_screen(0); /* the button's hit area changes */
        else
            settings_update_draw(1);
    }
    platform_timer(UPD_TICK_MS, upd_tick);
}

static void upd_worker(void *ud)
{
    char *dir = ud;
    int r = update_install(&pending, dir, progress_cb, NULL, &upd_cancel);
    free(dir);
    upd_result = r;
    __atomic_store_n(&upd_finished, 1, __ATOMIC_RELEASE);
}

void settings_update_stage(int active, update_phase_t phase, long done, long total, int file, int files,
                           int cancelling)
{
    upd_active = upd_staged = active;
    progress_cb(phase, done, total, file, files, NULL);
    upd_cancel = cancelling;
    ui_refresh_screen(0);
}

static void install(int yes, void *ud)
{
    (void)ud;
    if (!yes) {
        update_info_free(&pending);
        return;
    }
    snprintf(upd_version, sizeof(upd_version), "%s", pending.version);
    ui_progress(tr(S_UPDATING), tr(S_CONNECTING), 0, 0);
    if (platform_connect() != 0) {
        update_info_free(&pending);
        settings_update_installed(UPD_NO_SERVER, upd_version);
        return;
    }
    char dir[1024];
    apps_dir(dir, sizeof(dir));
    upd_cancel = upd_finished = 0;
    upd_staged = 0;
    upd_result = UPD_NO_SERVER;
    progress_cb(UPD_PHASE_DOWNLOAD, 0, 0, 0, 0, NULL);
    shown_phase = shown_pct = shown_button = -1;
    upd_active = 1;
    ui_refresh_screen(0);
    char *d = xstrdup(dir);
    if (d && platform_run_async(upd_worker, d))
        upd_worker(d); /* no thread: run here; the box shows the end */
    upd_tick();
}

void settings_update_checked(int result, const char *version, const char *notes)
{
    char msg[2048];
    switch (result) {
    case UPD_OK:
        snprintf(msg, sizeof(msg), tr(S_UPDATE_AVAILABLE), version, APP_VERSION);
        if (notes && *notes) {
            size_t k = strlen(msg);
            snprintf(msg + k, sizeof(msg) - k, "\n\n%s\n%s", tr(S_UPDATE_NOTES), notes);
        }
        ui_choice(msg, tr(S_LATER), tr(S_UPDATE_BTN), install, NULL);
        break;
    case UPD_LATEST:
        snprintf(msg, sizeof(msg), tr(S_UP_TO_DATE), APP_VERSION);
        ui_message(msg);
        break;
    default:
        ui_message(failure_text(result));
        break;
    }
}

static void check_updates(void)
{
    update_info_free(&pending);
    ui_progress(tr(S_CHECK_UPDATES), tr(S_CONNECTING), 0, 0);
    if (platform_connect()) {
        ui_message(tr(S_NO_CONNECTION));
        return;
    }
    ui_progress(tr(S_CHECK_UPDATES), tr(S_CHECKING_UPDATES), 0, 0);
    int r = update_check(NULL, &pending);
    settings_update_checked(r, pending.version, pending.notes);
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_SECTION:
        settings_open_section((settings_section_t)param);
        break;
    case ACT_GOTO:
        ui_goto((screen_id)param);
        break;
    case ACT_STATS:
        stats_open();
        break;
    case ACT_TAGS:
        tags_open();
        break;
    case ACT_EXCLUDED:
        keywords_open(KW_EXCLUDE);
        break;
    case ACT_LANG:
        if ((lang_t)param == LANG_AR && !fonts_arabic_ok()) {
            ui_message(tr(S_NO_ARABIC_FONT));
            break;
        }
        if ((lang_t)param != i18n_lang()) {
            store_set_lang((lang_t)param);
            i18n_set_lang((lang_t)param);
            store_save_settings();
            ui_refresh_screen(1); /* the whole layout mirrors at once */
        }
        break;
    case ACT_SOURCES:
        ui_goto(SCR_SOURCES);
        break;
    case ACT_FONTS:
        fonts_open(0);
        break;
    case ACT_KEYWORDS:
        keywords_open(KW_SUGGEST);
        break;
    case ACT_CHECK_UPDATES:
        check_updates();
        break;
    case ACT_HOW_TO_USE:
        guide_start_tour();
        ui_refresh_screen(1);
        break;
    case ACT_LICENSES:
        ui_goto(SCR_LICENSES);
        break;
    case ACT_STORY:
        ui_goto(SCR_STORY);
        break;
    case ACT_LIBRARY_TOGGLE:
        store_set_library_visible(!store_library_visible());
        store_save_settings();
        platform_library_scan();
        ui_refresh_screen(0);
        break;
    default:
        break;
    }
}

const screen_t screen_settings = {NULL, draw_hub, action, NULL};
const screen_t screen_section = {NULL, draw_section, action, NULL};
