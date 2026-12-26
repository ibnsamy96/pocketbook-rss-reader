/* Host tool: renders every screen in English and Arabic to PNG files.
 * Usage: ui_shots <fonts_dir> <data_dir> <out_dir> [live_refresh_data_dir]
 * The data dir is used read-write: pass a copy. */
#include "export.h"
#include "update.h"
#include "brand.h"
#include "fonts.h"
#include "gfx.h"
#include "icons.h"
#include "img.h"
#include "util.h"
#include "version.h"
#include "net.h"
#include "platform.h"
#include "prefs.h"
#include "stats.h"
#include "notes.h"
#include "cJSON.h"
#include "srcfile.h"
#include "store.h"
#include "tags.h"
#include "whatsnew.h"
#include "sync.h"
#include "text.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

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

/* The refresh runs to the end before returning; no timers are needed. */
int platform_run_async(void (*fn)(void *ud), void *ud)
{
    fn(ud);
    return 0;
}

void platform_timer(int ms, void (*cb)(void))
{
    (void)ms;
    (void)cb;
}

static const char *storage_root = ".";
/* With <data_dir>/en and <data_dir>/ar (scripts/make-demo-data.sh), each
 * language's screens use their own folder, so they show only articles in
 * that language. */
static char lang_dir[2][1100];
static int per_lang;
const char *platform_storage_root(void) { return storage_root; }
int platform_open_file(const char *path) { (void)path; return 0; }
static int library_scans;
int platform_library_scan(void) { library_scans++; return 0; }
void platform_exit(void) { exit_requested = 1; }
static int device_dark;
int platform_device_dark(void) { return device_dark; }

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

/* Highlights the first sentence of the k-th paragraph (from 0, pictures not
 * counted) of an article's text, with a note or none. Returns the note's
 * index, or -1. */
static int highlight_paragraph(const char *id, int k, const char *note)
{
    char *body = store_load_body(id);
    if (!body)
        return -1;
    int rc = -1, cp = 0;
    for (const char *p = body; *p;) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len > 20 && *p != '\x1E' && k-- == 0) {
            /* to the first sentence's end, or a space near 110 bytes */
            size_t end = len;
            for (size_t i = 30; i + 1 < len; i++)
                if (strchr(".!?", p[i]) || !strncmp(p + i, "\xD8\x9F", 2)) { /* ؟ */
                    end = i + (p[i] == '\xD8' ? 2 : 1);
                    break;
                }
            if (end > 110) {
                end = 110;
                while (end > 40 && p[end] != ' ')
                    end--;
            }
            while (end < len && (p[end] & 0xC0) == 0x80)
                end++;
            char q[400];
            snprintf(q, sizeof(q), "%.*s", (int)end, p);
            int s = cp, n = 0;
            for (size_t i = 0; i < end; i++)
                n += (p[i] & 0xC0) != 0x80;
            rc = notes_add(id, s, s + n, q, note);
            break;
        }
        for (size_t i = 0; i < len + (e != NULL); i++)
            cp += (p[i] & 0xC0) != 0x80;
        p += len + (e != NULL);
    }
    free(body);
    return rc;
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

/* An Arabic article with pictures inside its text (made from the pictures
 * of two downloaded articles). Returns its index, or -1. */
static int make_picture_article(void)
{
    for (int i = 0; i < store_article_count(); i++) {
        char *b = store_load_body(store_article(i)->id);
        int has = b && strchr(b, '\x1E');
        free(b);
        if (has)
            return i;
    }
    int src[2] = {find_article(1), find_article(0)};
    char path[1024];
    article_t a;
    memset(&a, 0, sizeof(a));
    hash_hex("ui_shots pictures", a.id);
    if (store_find_article(a.id) >= 0)
        return store_find_article(a.id);
    for (int k = 0; k < 2; k++) {
        const article_t *s = store_article(src[k]);
        if (!s || !s->has_image)
            return -1;
        store_picture_path(path, sizeof(path), s->id, -1);
        size_t len;
        char *d = file_read(path, &len);
        if (!d || img_process_inline(a.id, k, (const unsigned char *)d, len) != 0) {
            free(d);
            return -1;
        }
        free(d);
    }
    a.source_url = store_article(src[0])->source_url;
    a.source_name = store_article(src[0])->source_name;
    a.title = "صور داخل نص المقال";
    a.link = "https://example.com/pictures";
    a.summary = "مقال تجريبي يحتوي على صور بين فقراته.";
    a.date = store_article(src[0])->date;
    const char *body = "تظهر الصور في أماكنها بين فقرات المقال، كما في الصفحة الأصلية. "
                       "هذه فقرة أولى قصيرة قبل الصورة الأولى.\n"
                       "\x1E" "0\n"
                       "وهذه فقرة ثانية بعد الصورة الأولى. إذا لم تتسع الصورة في بقية الصفحة، "
                       "تنتقل إلى الصفحة التالية كاملة، ولا تُقطع أبداً. "
                       "يمكن قراءة المقال كله دون اتصال، لأن الصور تُحفظ على الجهاز مع النص.\n"
                       "\x1E" "1\n"
                       "والفقرة الأخيرة بعد الصورة الثانية.";
    if (store_add_article(&a, body) != 0)
        return -1;
    store_save_index();
    return store_find_article(a.id);
}

/* The refresh overlay in every state, from a staged status table. */
/* Staged headlines (no network): three sources, new and seen ones, two
 * suggested by the words added earlier (battery / comet, البطاريات / المذنب). */
static void stage_headlines(lang_t lang)
{
    headlines_t *h = refresh_headlines();
    headlines_free(h);
    /* Row: source, new, title. Two match the suggested words (battery,
     * comet), one the excluded word (rumour), one the search (cup). */
    static const char *en[][3] = {
        {"0", "1", "Phone makers agree on one battery size for repairs"},
        {"0", "1", "Rumour: a folding e-reader is coming next spring"},
        {"0", "0", "How a town library lends laptops like books"},
        {"0", "0", "Small satellites learn to share their radio time"},
        {"1", "1", "Harbour City win the cup after extra time"},
        {"1", "0", "Why more runners are training at night"},
        {"1", "0", "A swimming pool heated by a data centre"},
        {"2", "1", "Amateurs track a bright comet over the desert"},
        {"2", "0", "Moss walls cool a school playground by four degrees"},
    };
    static const char *ar[][3] = {
        {"0", "1", "عودة البطاريات القابلة للاستبدال إلى الهواتف"},
        {"0", "1", "شائعة: قارئ إلكتروني قابل للطي في الربيع المقبل"},
        {"0", "0", "مكتبة البلدة تعير الحواسيب كما تعير الكتب"},
        {"0", "0", "أقمار صناعية صغيرة تتقاسم وقت البث"},
        {"1", "1", "فريق الميناء يفوز بالكأس بعد الوقت الإضافي"},
        {"1", "0", "لماذا يتدرب العداؤون ليلاً أكثر من قبل؟"},
        {"1", "0", "مسبح يُدفأ بحرارة مركز بيانات"},
        {"2", "1", "هواة يرصدون المذنب اللامع فوق الصحراء"},
        {"2", "0", "جدران من الطحالب تبرد ساحة مدرسة أربع درجات"},
    };
    const char *(*rows)[3] = lang == LANG_AR ? ar : en;
    int n = 9;
    h->items = calloc((size_t)n, sizeof(headline_t));
    for (int i = 0; i < n && h->items; i++) {
        headline_t *x = &h->items[h->n++];
        const source_t *src = store_source(atoi(rows[i][0]) % store_source_count());
        x->source_url = xstrdup(src->url);
        x->source_name = xstrdup(src->name);
        snprintf(x->id, sizeof(x->id), "%016x", 0xabc0 + i);
        x->title = xstrdup(rows[i][2]);
        x->link = xstrdup("https://example.invalid/a");
        x->date = 1798020000 - i * 2400; /* 22 Dec 2026 */
        x->feed_pos = i;
        x->is_new = rows[i][1][0] == '1';
        x->excluded = store_title_excluded(x->title);
        x->suggested = !x->excluded && store_title_suggested(x->title);
        x->picked = x->suggested && store_suggest_mode() == SUGGEST_TICK;
    }
}

/* A month of reading, made up from the saved articles: most days, at a few
 * hours, some articles finished, a few downloads a week. */
static void stage_stats(void)
{
    time_t now = time(NULL);
    int n = store_article_count();
    if (!n)
        return;
    for (int d = 40; d >= 0; d--) {
        if (d % 5 == 4 || (d > 20 && d % 3 == 0))
            continue; /* days without reading */
        time_t day = now - (time_t)d * 86400;
        struct tm tm;
        localtime_r(&day, &tm);
        static const int hours[] = {7, 13, 21, 22};
        int sessions = 1 + (d * 7 + 3) % 3;
        for (int k = 0; k < sessions; k++) {
            tm.tm_hour = hours[(d + k) % 4];
            tm.tm_min = 10;
            time_t t = mktime(&tm);
            if (t > now)
                t = now - 60;
            const article_t *a = store_article((d * 3 + k) % n);
            stats_opened(a->id, a->source_url, t);
            int views = 2 + (d + k) % 6;
            for (int v = 0; v < views; v++)
                stats_page_view(a->id, a->source_url, (90 + (d * 37 + v * 53) % 200) * (n < 60 ? n : 60) / 60 + 10,
                                t + v * 120);
            if ((d + k) % 3 != 1)
                stats_finished(a->id, a->source_url, 300 + (d * 97 + k * 41) % 1400, t + views * 120);
        }
        if (d % 3 == 0)
            stats_downloaded(4 + d % 7, d % 2 + 1, day);
    }
    stats_deleted(23);
    stats_save();
}

static void notes_shots(lang_t lang);
static void tag_shots(lang_t lang);

/* Check feeds, step 1 as staged lines; then the headlines page. */
static void headlines_shots(lang_t lang)
{
    sync_status_t *st = sync_status_new();
    sync_status_set(st, 0, SS_HEADLINES, 2, 0, 4, SE_NONE);
    sync_status_set(st, 1, SS_FEED, 0, 0, 0, SE_NONE);
    refresh_overlay_show(st, 0);
    shot("check_running");
    for (int i = 1; i < store_enabled_source_count(); i++)
        sync_status_set(st, i, i == 3 ? SS_FAILED : i % 2 ? SS_HEADLINES : SS_NO_NEW, 1, 0, 3, SE_TIMEOUT);
    stage_headlines(lang);
    sync_result_t res;
    memset(&res, 0, sizeof(res));
    res.headlines = 9;
    res.new_headlines = 4;
    res.ok_sources = store_enabled_source_count() - 1;
    res.failed_sources = 1;
    sync_status_finish(st, &res);
    refresh_overlay_show(st, 0);
    shot("check_finished");
    int bx, by, bw, bh;
    if (hit_rect(ACT_SHOW_HEADLINES, &bx, &by, &bw, &bh) != 0)
        fprintf(stderr, "headlines-check: FAIL no Show headlines button\n");
    refresh_overlay_hide();
    sync_status_free(st);

    ui_open_screen(SCR_LIST);
    ui_goto(SCR_HEADLINES);
    shot("headlines");
    int picked = 0;
    for (int i = 0; i < refresh_headlines()->n; i++)
        picked += refresh_headlines()->items[i].picked;
    if (picked != 2)
        fprintf(stderr, "headlines-check: FAIL %d suggested ticked, expected 2\n", picked);
    if (!store_seen(refresh_headlines()->items[0].id))
        fprintf(stderr, "headlines-check: FAIL shown headlines not marked seen\n");
    /* Tick all of the first source with its header, then untick one. */
    /* The excluded one (rumour / شائعة): hidden, then shown grayed. */
    screen_headlines.action(ACT_HL_EXCLUDED, 0);
    shot("headlines_excluded_shown");
    screen_headlines.action(ACT_HL_ALL, 0);
    if (refresh_headlines()->items[1].picked)
        fprintf(stderr, "headlines-check: FAIL Select all ticked an excluded headline\n");
    screen_headlines.action(ACT_HL_ALL, 0);
    screen_headlines.action(ACT_HL_EXCLUDED, 0);
    screen_headlines.action(ACT_HL_SOURCE, 0);
    screen_headlines.action(ACT_HL_TOGGLE, 2);
    shot("headlines_source_ticked");
    headlines_search(lang == LANG_AR ? "\xD8\xA7\xD9\x84\xD9\x83\xD8\xA3\xD8\xB3" /* الكأس */ : "cup");
    shot("headlines_search");
    screen_headlines.action(ACT_HL_ALL, 0);
    headlines_search("zzzz");
    shot("headlines_search_none");
    screen_headlines.action(ACT_HL_SEARCH_CLEAR, 0);
    ui_key(UIK_BACK);
    shot("headlines_leave_q");
    ui_key(UIK_BACK); /* cancel: stays */
    if (ui_current() != SCR_HEADLINES)
        fprintf(stderr, "headlines-check: FAIL cancel left the page\n");
    for (int i = 0; i < refresh_headlines()->n; i++)
        refresh_headlines()->items[i].picked = 0;
    screen_headlines.action(ACT_HL_DOWNLOAD, 0);
    shot("headlines_none_ticked");
    ui_key(UIK_BACK);
    ui_key(UIK_BACK); /* nothing ticked: leaves at once */
    if (ui_current() != SCR_LIST || refresh_headlines()->n != 0)
        fprintf(stderr, "headlines-check: FAIL Back did not drop the headlines\n");
}

static void overlay_shots(void)
{
    /* Made-up sources, in the language of the screens. */
    static const char *extra_en[][2] = {
        {"Orbit Weekly", "https://orbit-weekly.example/rss.xml"},
        {"Trail & Track", "https://trail-and-track.example/rss.xml"},
        {"Byte Garden", "https://byte-garden.example/rss.xml"},
        {"Tide Tables", "https://tide-tables.example/rss.xml"},
        {"The Quiet Lab", "https://quiet-lab.example/rss.xml"},
        {"Pitchside", "https://pitchside.example/rss.xml"},
        {"Morning Circuit", "https://morning-circuit.example/rss.xml"},
    };
    static const char *extra_ar[][2] = {
        {"أخبار المدار", "https://madar.example/rss.xml"},
        {"المضمار", "https://midmar.example/rss.xml"},
        {"حديقة البيانات", "https://bayanat.example/rss.xml"},
        {"المد والجزر", "https://madd.example/rss.xml"},
        {"المختبر الهادئ", "https://hadi.example/rss.xml"},
        {"على خط التماس", "https://tamas.example/rss.xml"},
        {"دوائر الصباح", "https://sabah.example/rss.xml"},
    };
    const char *(*extra)[2] = i18n_lang() == LANG_AR ? extra_ar : extra_en;
    const int nextra = (int)(sizeof(extra_en) / sizeof(extra_en[0]));
    int before = store_source_count();
    for (int i = 0; i < nextra; i++)
        store_add_source(extra[i][0], extra[i][1]);
    sync_status_t *st = sync_status_new();
    const int r = 0;
    sync_status_set(st, r + 0, SS_DONE, 10, 10, 10, SE_NONE);
    sync_status_set(st, r + 1, SS_NO_NEW, 0, 0, 0, SE_NONE);
    sync_status_set(st, r + 2, SS_PARTIAL, 10, 8, 10, SE_NONE);
    sync_status_set(st, r + 3, SS_FAILED, 0, 0, 0, SE_TIMEOUT);
    sync_status_set(st, r + 4, SS_ARTICLES, 3, 3, 10, SE_NONE);
    sync_status_set(st, r + 5, SS_FEED, 0, 0, 0, SE_NONE);
    refresh_overlay_show(st, 1);
    shot("refresh_running");

    /* The line being loaded is on page 2: the overlay follows it. */
    sync_status_set(st, r + 4, SS_DONE, 10, 10, 10, SE_NONE);
    sync_status_set(st, r + 5, SS_FAILED, 0, 0, 0, SE_NOT_FOUND);
    sync_status_set(st, r + 6, SS_FAILED, 0, 0, 0, SE_INVALID_FEED);
    sync_status_set(st, r + 7, SS_FAILED, 0, 0, 0, SE_SERVER);
    sync_status_set(st, r + 8, SS_ARTICLES, 0, 0, 7, SE_NONE);
    refresh_overlay_show(st, 1);
    shot("refresh_follow");

    /* Cancelled: the rest skipped; then the summary. */
    sync_status_set(st, r + 8, SS_FAILED, 0, 0, 0, SE_NO_INTERNET);
    sync_status_set(st, r + 9, SS_FAILED, 0, 0, 0, SE_UNKNOWN);
    sync_status_set(st, r + 10, SS_SKIPPED, 4, 4, 9, SE_NONE);
    for (int i = r + 11; i < r + before + nextra; i++)
        sync_status_set(st, i, SS_SKIPPED, 0, 0, 0, SE_NONE);
    sync_result_t res;
    memset(&res, 0, sizeof(res));
    res.new_articles = 37;
    res.ok_sources = 3;
    res.partial_sources = 1;
    res.failed_sources = 7;
    res.skipped_sources = before + nextra - 11;
    res.cancelled = 1;
    sync_status_finish(st, &res);
    refresh_overlay_show(st, 1);
    shot("refresh_finished");
    refresh_overlay_action(ACT_PAGE_NEXT);
    shot("refresh_finished_p2");
    refresh_overlay_hide();
    sync_status_free(st);
    for (int i = store_source_count() - 1; i >= before; i--)
        store_remove_source(i, 0);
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
    int pic = make_picture_article();
    if (pic >= 0) {
        ui_go_back();
        ui_open_article(pic);
        shot("article_pictures_p1");
        screen_article.page(1);
        shot("article_pictures_p2");
        ui_go_back();
        ui_open_article(find_article(0));
    }
    /* Last page: the "Finished reading?" box, then marked as read. */
    for (int i = 0; i < 40; i++)
        screen_article.page(1);
    shot("article_end");
    screen_article.action(ACT_FINISH_READ, 0);
    shot("article_end_read");
    for (int i = 0; i < 40; i++)
        screen_article.page(-1);
    screen_article.action(ACT_SHARE, 0);
    shot("share_en");
    ui_go_back();
    ui_go_back();
    ui_open_article(find_article(1)); /* the picture article moved the indexes */
    screen_article.action(ACT_SHARE, 0);
    shot("share_ar");
    /* PDF export: the screen for each template, then one PDF per template
     * and colour theme pair, for the Arabic and the picture article. */
    screen_share.action(ACT_OPEN_EXPORT, 0);
    for (int t = 0; t < EXP_TEMPLATE_COUNT; t++) {
        char name[32];
        screen_export.action(ACT_PDF_TEMPLATE, t);
        screen_export.action(ACT_PDF_THEME, t);
        snprintf(name, sizeof(name), "export_t%d", t);
        shot(name);
        int scans = library_scans;
        screen_export.action(ACT_PDF_EXPORT, 0);
        if (library_scans != scans + 1)
            fprintf(stderr, "library-scan-check: FAIL export did not ask for a library scan\n");
        if (t == 0)
            shot("export_saved");
        ui_key(UIK_BACK); /* closes the message */
    }
    screen_export.action(ACT_PDF_TEMPLATE, 0);
    screen_export.action(ACT_PDF_THEME, 0);
    /* Header, footer and highlights: the page, every row tapped, then the
     * preview with two highlights (one with a note) and its second page. */
    {
        const article_t *ea = store_article(find_article(1));
        char eid[17];
        snprintf(eid, sizeof(eid), "%s", ea ? ea->id : "");
        int ar = lang == LANG_AR;
        int h1 = highlight_paragraph(eid, 0, ar ? "\xD8\xA3\xD9\x88\xD9\x84 \xD9\x85\xD8\xA7 \xD8\xA3\xD9\x82\xD8\xB1\xD8\xA3" /* أول ما أقرأ */ : "Read this first");
        int h2 = highlight_paragraph(eid, 2, NULL);
        int h3 = highlight_paragraph(eid, 3, ar ? "\xD9\x84\xD9\x84\xD9\x85\xD8\xB1\xD8\xA7\xD8\xAC\xD8\xB9\xD8\xA9" /* للمراجعة */ : "Check this later");
        if (h1 < 0 || h2 < 0 || h3 < 0)
            fprintf(stderr, "pdf-page-check: FAIL could not highlight the article (%d %d %d)\n", h1, h2, h3);
        screen_export.action(ACT_PDF_PAGE, 0);
        if (ui_current() != SCR_PDF_PAGE)
            fprintf(stderr, "pdf-page-check: FAIL the tile did not open the page\n");
        shot("pdf_page");
        screen_pdf_page.action(ACT_PDF_HEAD, PDF_HEAD_DATE);
        screen_pdf_page.action(ACT_PDF_FOOT, PDF_FOOT_SITE);
        screen_pdf_page.action(ACT_PDF_FOOT, PDF_FOOT_APP);
        screen_pdf_page.action(ACT_PDF_HL, PDF_HL_NOTES);
        shot("pdf_page_notes");
        if (store_pdf_header() != PDF_HEAD_ALL || store_pdf_footer() != (PDF_FOOT_PAGE | PDF_FOOT_SITE) ||
            store_pdf_highlights() != PDF_HL_NOTES)
            fprintf(stderr, "pdf-page-check: FAIL header %d footer %d highlights %d\n", store_pdf_header(),
                    store_pdf_footer(), store_pdf_highlights());
        ui_go_back();
        shot("export_highlights");
        screen_export.page(1);
        shot("export_page2");
        screen_export.page(1);
        screen_export.page(-1);
        int scans = library_scans;
        screen_export.action(ACT_PDF_EXPORT, 0);
        if (library_scans != scans + 1)
            fprintf(stderr, "pdf-page-check: FAIL the export with highlights did not finish\n");
        ui_key(UIK_BACK); /* closes the message */
        screen_export.action(ACT_PDF_PAGE, 0);
        screen_pdf_page.action(ACT_PDF_HL, PDF_HL_SHOW);
        shot("pdf_page_show");
        store_set_pdf_page(PDF_HEAD_TITLE | PDF_HEAD_SOURCE, PDF_FOOT_PAGE | PDF_FOOT_APP, PDF_HL_OFF);
        store_save_settings();
        ui_go_back();
        for (int i = notes_count() - 1; i >= 0; i--)
            if (!strcmp(notes_get(i)->article_id, eid))
                notes_remove(i);
        notes_save();
    }
    screen_export.action(ACT_PDF_FONT, 0);
    shot("export_fonts");
    ui_go_back();
    ui_go_back();
    ui_go_back();
    ui_go_back();
    if (pic >= 0) {
        export_open(pic);
        for (int t = 0; t < EXP_TEMPLATE_COUNT; t++) {
            screen_export.action(ACT_PDF_TEMPLATE, t);
            screen_export.action(ACT_PDF_THEME, (t + 1) % THEME_COUNT);
            screen_export.action(ACT_PDF_EXPORT, 0);
            ui_key(UIK_BACK); /* closes the message */
        }
        screen_export.action(ACT_PDF_TEMPLATE, EXP_A4);
        screen_export.action(ACT_PDF_THEME, THEME_NIGHT);
        shot("export_pictures");
        screen_export.action(ACT_PDF_TEMPLATE, 0);
        screen_export.action(ACT_PDF_THEME, 0);
        ui_go_back();
    }

    /* Entering and leaving select mode keeps the same articles in view,
     * though a page holds fewer rows while selecting. */
    ui_open_screen(SCR_LIST);
    list_reset();
    for (int i = 0; i < 4; i++)
        ui_key(UIK_NEXT);
    {
        int first = list_first_visible();
        screen_list.action(ACT_SELECT_MODE, 0);
        if (first < 0 || list_page_of(first) != list_page_of(list_first_visible()))
            fprintf(stderr, "select-check: FAIL first article not in view after entering select mode\n");
        first = list_first_visible();
        screen_list.action(ACT_SELECT_DONE, 0);
        if (list_page_of(first) != list_page_of(list_first_visible()))
            fprintf(stderr, "select-check: FAIL first article not in view after leaving select mode\n");
    }

    /* Select mode: tick two, mark one read, ask to delete. */
    ui_open_screen(SCR_LIST);
    list_reset();
    screen_list.action(ACT_SELECT_MODE, 0);
    screen_list.action(ACT_TOGGLE, 1);
    screen_list.action(ACT_TOGGLE, 2);
    shot("select");
    screen_list.action(ACT_MARK_READ, 0);
    screen_list.action(ACT_DELETE_SELECTED, 0);
    shot("select_none");
    ui_key(UIK_BACK);
    screen_list.action(ACT_TOGGLE, 3);
    screen_list.action(ACT_DELETE_SELECTED, 0);
    shot("select_delete");
    ui_key(UIK_BACK);
    ui_key(UIK_BACK); /* leaves select mode */
    list_reset();
    ui_refresh_screen(1);
    shot("list_read");
    store_set_read(1, 0);
    store_set_read(2, 0);
    store_set_read(find_article(0), 0);
    store_save_index();

    /* A book: Book with nothing ticked, then three articles; Make a book with
     * its covers, a typed name and the article pages; then the book. */
    {
        ui_open_screen(SCR_LIST);
        list_reset();
        screen_list.action(ACT_SELECT_MODE, 0);
        screen_list.action(ACT_MAKE_BOOK, 0);
        if (ui_current() == SCR_BOOK)
            fprintf(stderr, "book-check: FAIL Book opened with nothing ticked\n");
        ui_key(UIK_BACK); /* closes "Select articles first" */
        screen_list.action(ACT_TOGGLE, 0);
        screen_list.action(ACT_TOGGLE, 1);
        screen_list.action(ACT_TOGGLE, 2);
        shot("select_book");
        screen_list.action(ACT_MAKE_BOOK, 0);
        if (ui_current() != SCR_BOOK)
            fprintf(stderr, "book-check: FAIL Book did not open Make a book\n");
        shot("book");
        screen_book.action(ACT_BOOK_COVER, COVER_PATTERN);
        shot("book_pattern");
        if (store_book_cover() != COVER_PATTERN)
            fprintf(stderr, "book-check: FAIL the cover was not kept\n");
        const char *bname = lang == LANG_AR ? "\xD9\x82\xD8\xB1\xD8\xA7\xD8\xA1\xD8\xA7\xD8\xAA \xD8\xA7\xD9\x84\xD8\xB9\xD8\xB7\xD9\x84\xD8\xA9" /* قراءات العطلة */
                                            : "Weekend reading";
        input_queue[0] = bname;
        input_n = 1;
        input_pos = 0;
        screen_book.action(ACT_BOOK_NAME, 0);
        screen_book.action(ACT_BOOK_COVER, COVER_FRONT);
        shot("book_named");
        screen_book.action(ACT_BOOK_PAGES, 0);
        if (ui_current() != SCR_EXPORT)
            fprintf(stderr, "book-check: FAIL Article pages did not open the export screen\n");
        shot("book_pages");
        ui_go_back();
        int scans = library_scans;
        screen_book.action(ACT_BOOK_MAKE, 0);
        if (library_scans != scans + 1)
            fprintf(stderr, "book-check: FAIL the book was not made\n");
        shot("book_saved");
        ui_key(UIK_BACK); /* closes the message */
        char bpath[1400];
        snprintf(bpath, sizeof(bpath), "%s/Articles/%s.pdf", platform_storage_root(), bname);
        if (!file_exists(bpath))
            fprintf(stderr, "book-check: FAIL no %s\n", bpath);
        ui_go_back();
        ui_key(UIK_BACK); /* leaves select mode */
    }

    /* Display: stars and reading progress on the list, zen, the themes and
     * the reading modes. */
    {
        int a0 = find_article(0);
        store_set_starred(a0, 1);
        store_set_starred(1, 1);
        store_set_position(3, 40, 45);
        ui_open_screen(SCR_LIST);
        list_reset();
        ui_refresh_screen(1);
        shot("list_marks");
        /* Stars: the filter panel, then Select mode's Star / Unstar. */
        screen_list.action(ACT_FILTERS, 0);
        filters_action(ACT_FILTER_STAR, FILTER_STAR_ONLY);
        shot("filters_star");
        filters_action(ACT_FILTER_APPLY, 0);
        shot("list_starred");
        if (store_filter_star() != FILTER_STAR_ONLY)
            fprintf(stderr, "star-check: FAIL filter not applied\n");
        filters_clear();
        list_reset();
        screen_list.action(ACT_SELECT_MODE, 0);
        screen_list.action(ACT_TOGGLE, 1); /* starred: the button says Unstar */
        shot("select_unstar");
        screen_list.action(ACT_TOGGLE, 2);
        screen_list.action(ACT_STAR, 0);
        if (!store_article(2)->starred || !store_article(1)->starred)
            fprintf(stderr, "star-check: FAIL Star in select mode\n");
        store_set_starred(2, 0);
        ui_key(UIK_BACK); /* leaves select mode */
        ui_open_article(a0);
        shot("article_header");
        screen_article.action(ACT_ZEN, 0);
        shot("article_zen");
        screen_article.page(1);
        shot("article_zen_p2");
        screen_article.action(ACT_ZEN, 0);
        ui_go_back(); /* leaves on page 2: reopening continues there */
        ui_open_article(a0);
        shot("article_resumed");
        screen_article.page(-1);
        ui_go_back();
        const struct {
            const char *name;
            int theme, bg, fg, mode, dev;
        } looks[] = {
            {"dark", THEME_DARK, 255, 0, RM_STANDARD, 0},
            {"paper", THEME_CUSTOM, 0xDD, 0x00, RM_STANDARD, 0},
            {"graybg", THEME_CUSTOM, 0x55, 0xFF, RM_STANDARD, 0},
            {"contrast", THEME_LIGHT, 255, 0, RM_CONTRAST, 0},
            {"easy", THEME_LIGHT, 255, 0, RM_EASY, 0},
            {"large", THEME_LIGHT, 255, 0, RM_LARGE, 0},
            {"device_dark", THEME_DEVICE, 255, 0, RM_STANDARD, 1},
        };
        for (size_t k = 0; k < sizeof(looks) / sizeof(looks[0]); k++) {
            char name[48];
            prefs_set_theme_mode((theme_mode_t)looks[k].theme);
            prefs_set_custom_colors(looks[k].bg, looks[k].fg);
            prefs_set_reading_mode((reading_mode_t)looks[k].mode);
            device_dark = looks[k].dev;
            ui_apply_reading();
            ui_apply_theme();
            ui_open_screen(SCR_LIST);
            list_reset();
            ui_refresh_screen(1);
            snprintf(name, sizeof(name), "%s_list", looks[k].name);
            shot(name);
            ui_open_article(a0);
            snprintf(name, sizeof(name), "%s_article", looks[k].name);
            shot(name);
            ui_go_back();
        }
        device_dark = 0;
        prefs_defaults();
        ui_apply_reading();
        ui_apply_theme();
        store_set_starred(a0, 0);
        store_set_starred(1, 0);
        ((article_t *)store_article(3))->progress = 0;
        store_set_position(3, 0, 0);
        store_save_index();
    }

    /* Filters: open from the header, choose Unread + one source, apply. */
    {
        int fx, fy, fw, fh;
        ui_open_screen(SCR_LIST);
        if (hit_rect(ACT_FILTERS, &fx, &fy, &fw, &fh) == 0)
            ui_tap(fx + fw / 2, fy + fh / 2);
        if (!filters_active())
            fprintf(stderr, "filter-check: FAIL panel did not open\n");
        shot("filters_panel");
        const char *src0 = store_source(0)->url;
        int expect = 0;
        for (int i = 0; i < store_article_count(); i++)
            expect += !store_article(i)->read && strcmp(store_article(i)->source_url, src0) == 0;
        filters_action(ACT_FILTER_READ, FILTER_READ_UNREAD);
        filters_action(ACT_FILTER_SRC, 0);
        shot("filters_choosing");
        ui_key(UIK_BACK); /* closes without applying */
        if (filters_active() || store_filter_active())
            fprintf(stderr, "filter-check: FAIL Back applied the filters\n");
        screen_list.action(ACT_FILTERS, 0);
        filters_action(ACT_FILTER_READ, FILTER_READ_UNREAD);
        filters_action(ACT_FILTER_SRC, 0);
        filters_action(ACT_FILTER_APPLY, 0);
        if (filters_active() || store_filter_read() != FILTER_READ_UNREAD || store_filter_source_count() != 1)
            fprintf(stderr, "filter-check: FAIL apply\n");
        shot("list_filtered");
        int shown = 0;
        for (int i = 0; i < store_article_count(); i++)
            shown += store_article_matches(i);
        if (shown != expect)
            fprintf(stderr, "filter-check: FAIL %d shown, %d expected\n", shown, expect);
        /* Read only + that source: nothing read there yet. */
        screen_list.action(ACT_FILTERS, 0);
        filters_action(ACT_FILTER_READ, FILTER_READ_READ);
        filters_action(ACT_FILTER_APPLY, 0);
        shot("list_filtered_empty");
        if (hit_rect(ACT_FILTER_CLEAR, &fx, &fy, &fw, &fh) == 0)
            ui_tap(fx + fw / 2, fy + fh / 2);
        if (store_filter_active())
            fprintf(stderr, "filter-check: FAIL reset\n");
    }

    /* Suggested articles: empty, two words added, both modes; a repeated
     * word is refused. Words stay for the headlines scenes. */
    while (store_keyword_count())
        store_remove_keyword(0);
    store_set_suggest_mode(SUGGEST_HIGHLIGHT);
    ui_open_screen(SCR_SETTINGS);
    screen_settings.action(ACT_KEYWORDS, 0);
    if (ui_current() != SCR_KEYWORDS)
        fprintf(stderr, "keywords-check: FAIL Settings did not open the page\n");
    shot("keywords_empty");
    keywords_add_word(lang == LANG_AR ? "البطاريات" : "battery");
    keywords_add_word(lang == LANG_AR ? "المذنب" : "Comet");
    keywords_add_word(lang == LANG_AR ? "المذنب" : "comet");
    if (store_keyword_count() != 2)
        fprintf(stderr, "keywords-check: FAIL %d words\n", store_keyword_count());
    shot("keywords_repeated");
    ui_key(UIK_BACK); /* closes the message */
    shot("keywords");
    screen_keywords.action(ACT_SUGGEST_MODE, SUGGEST_TICK);
    if (store_suggest_mode() != SUGGEST_TICK)
        fprintf(stderr, "keywords-check: FAIL mode\n");
    shot("keywords_tick");
    ui_go_back();

    /* Excluded words: empty, then one word. */
    while (store_words_count(KW_EXCLUDE))
        store_remove_word(KW_EXCLUDE, 0);
    ui_open_screen(SCR_SETTINGS);
    screen_settings.action(ACT_SECTION, SEC_SOURCES);
    shot("settings_sources");
    screen_section.action(ACT_EXCLUDED, 0);
    shot("excluded_empty");
    keywords_add_word(lang == LANG_AR ? "شائعة" : "rumour");
    if (store_words_count(KW_EXCLUDE) != 1 || store_words_count(KW_SUGGEST) != 2)
        fprintf(stderr, "keywords-check: FAIL excluded list\n");
    shot("excluded");
    ui_go_back();
    ui_go_back();

    /* Statistics: from Settings, every tab; from the home header. */
    stage_stats();
    ui_open_screen(SCR_SETTINGS);
    shot("settings_hub");
    screen_settings.action(ACT_STATS, 0);
    if (ui_current() != SCR_STATS)
        fprintf(stderr, "stats-check: FAIL Settings did not open the statistics\n");
    shot("stats_overview");
    screen_stats.action(ACT_STATS_TAB, 1);
    shot("stats_time");
    screen_stats.action(ACT_STATS_TAB, 2);
    shot("stats_sources");
    screen_stats.action(ACT_STATS_TAB, 3);
    shot("stats_habits");
    ui_go_back();
    ui_go_back();
    ui_open_screen(SCR_LIST);
    screen_list.action(ACT_STATS, 0);
    if (ui_current() != SCR_STATS)
        fprintf(stderr, "stats-check: FAIL the home header did not open the statistics\n");
    ui_go_back();

    /* The other sections, Appearance and Reading. */
    ui_open_screen(SCR_SETTINGS);
    screen_settings.action(ACT_SECTION, SEC_LANGUAGE);
    shot("settings_language");
    ui_go_back();
    screen_settings.action(ACT_SECTION, SEC_LIBRARY);
    shot("settings_library");
    {
        /* Turning the Library option on and back off asks for a scan each time. */
        int scans = library_scans, was = store_library_visible();
        screen_section.action(ACT_LIBRARY_TOGGLE, 0);
        screen_section.action(ACT_LIBRARY_TOGGLE, 0);
        if (library_scans != scans + 2 || store_library_visible() != was)
            fprintf(stderr, "library-scan-check: FAIL toggle asked for %d scans\n", library_scans - scans);
    }
    ui_go_back();
    screen_settings.action(ACT_SECTION, SEC_ABOUT);
    shot("settings_about");
    {
        /* What is Al-Saheefa?: the first page, the next, the last. */
        int sx, sy, sw, sh;
        if (hit_rect(ACT_STORY, &sx, &sy, &sw, &sh) == 0)
            ui_tap(sx + sw / 2, sy + sh / 2);
        if (ui_current() != SCR_STORY || story_pages() < 3)
            fprintf(stderr, "story-check: FAIL the story has %d pages\n", story_pages());
        shot("story");
        ui_key(lang == LANG_AR ? UIK_PREV : UIK_NEXT);
        shot("story_p2");
        for (int k = 0; k < 50; k++)
            ui_key(lang == LANG_AR ? UIK_PREV : UIK_NEXT);
        shot("story_last");
        ui_go_back();
        if (ui_current() != SCR_SECTION)
            fprintf(stderr, "story-check: FAIL Back did not return to About\n");
    }
    {
        /* Licenses: the list, then each text in pages. The files are the
         * repo's, copied as package.sh installs them. */
        static const char *const src[][2] = {{SOURCE_DIR "/LICENSE", "LICENSE"},
                                             {SOURCE_DIR "/packaging/NOTICES", "NOTICES"},
                                             {SOURCE_DIR "/fonts/OFL.txt", "OFL-IBM-Plex-Sans-Arabic"},
                                             {SOURCE_DIR "/fonts/brand/OFL-Literata.txt", "OFL-Literata"},
                                             {SOURCE_DIR "/fonts/brand/OFL-Rakkas.txt", "OFL-Rakkas"}};
        char dir[1200], dst[1300];
        snprintf(dir, sizeof(dir), "%s/licenses", store_dir());
        mkdir_p(dir);
        for (size_t i = 0; i < sizeof(src) / sizeof(src[0]); i++) {
            size_t len = 0;
            char *data = file_read(src[i][0], &len);
            snprintf(dst, sizeof(dst), "%s/%s", dir, src[i][1]);
            if (!data || file_write(dst, data, len))
                fprintf(stderr, "license-check: FAIL cannot copy %s\n", src[i][0]);
            free(data);
        }
        int lx, ly, lw, lh;
        if (hit_rect(ACT_LICENSES, &lx, &ly, &lw, &lh) == 0)
            ui_tap(lx + lw / 2, ly + lh / 2);
        if (ui_current() != SCR_LICENSES)
            fprintf(stderr, "license-check: FAIL About did not open the licenses\n");
        shot("licenses");
        static const char *const names[] = {"license_app", "license_notices", "license_font", "license_literata",
                                            "license_rakkas"};
        if (licenses_count() != 5)
            fprintf(stderr, "license-check: FAIL %d licenses listed, expected 5\n", licenses_count());
        for (int i = 0; i < licenses_count() && i < 5; i++) {
            screen_licenses.action(ACT_LICENSE_OPEN, i);
            if (ui_current() != SCR_LICENSE || license_pages() < 1)
                fprintf(stderr, "license-check: FAIL license %d has no pages\n", i);
            shot(names[i]);
            if (i == 1) { /* NOTICES is long: a later page, then the last one */
                if (license_pages() < 5)
                    fprintf(stderr, "license-check: FAIL NOTICES has only %d pages\n", license_pages());
                ui_key(lang == LANG_AR ? UIK_PREV : UIK_NEXT);
                shot("license_notices_p2");
                for (int k = 0; k < 200; k++)
                    ui_key(lang == LANG_AR ? UIK_PREV : UIK_NEXT);
                shot("license_notices_last");
            }
            ui_go_back();
        }
        /* A missing file says so. */
        snprintf(dst, sizeof(dst), "%s/LICENSE", dir);
        unlink(dst);
        screen_licenses.action(ACT_LICENSE_OPEN, 0);
        if (license_pages() != 0)
            fprintf(stderr, "license-check: FAIL a missing file has pages\n");
        shot("license_missing");
        ui_go_back();
        ui_go_back();
    }
    ui_go_back();
    screen_settings.action(ACT_GOTO, SCR_DISPLAY);
    shot("appearance");
    screen_display.action(ACT_THEME, THEME_CUSTOM);
    screen_display.action(ACT_CUSTOM_BG, 1);
    shot("appearance_custom");
    screen_display.action(ACT_CUSTOM_FG, 1); /* light gray on light gray: refused */
    shot("appearance_too_close");
    ui_key(UIK_BACK);
    if (prefs_custom_fg() != 0)
        fprintf(stderr, "display-check: FAIL unreadable colors accepted\n");
    screen_display.action(ACT_THEME, THEME_DARK);
    screen_display.action(ACT_READING_MODE, RM_EASY);
    shot("appearance_dark_easy");
    screen_display.action(ACT_THEME, THEME_DEVICE);
    screen_display.action(ACT_READING_MODE, RM_STANDARD);
    ui_go_back();
    screen_settings.action(ACT_GOTO, SCR_READING);
    shot("reading");
    screen_reading.action(ACT_READ_INC, 1); /* article text 105% */
    screen_reading.action(ACT_READ_TAB, 1);
    screen_reading.action(ACT_READ_INC, 6); /* line spacing */
    screen_reading.action(ACT_READ_ALIGN, ALIGN_JUSTIFY);
    shot("reading_spacing");
    if (prefs_reading_mode() != RM_CUSTOM)
        fprintf(stderr, "reading-check: FAIL mode not Custom after a change\n");
    ui_go_back();
    shot("settings_custom");
    screen_settings.action(ACT_GOTO, SCR_READING);
    screen_reading.action(ACT_READ_RESET, 0);
    shot("reading_reset_ask");
    ui_key(UIK_BACK);
    prefs_set_reading(prefs_reading_defaults());
    ui_apply_reading();
    ui_apply_theme();
    screen_reading.action(ACT_READ_TAB, 0);
    ui_go_back();
    store_save_settings();

    ui_open_screen(SCR_SETTINGS);
    shot("settings");
    /* Guide from Settings → How to use: four steps, then back to Settings. */
    screen_settings.action(ACT_HOW_TO_USE, 0);
    for (int k = 1; guide_active() && k <= 6; k++) {
        char nm[32];
        snprintf(nm, sizeof(nm), "guide_%d", k);
        shot(nm);
        ui_tap(10, ui_H / 2); /* anywhere: next */
    }
    if (guide_active() || ui_current() != SCR_SETTINGS)
        fprintf(stderr, "guide-check: FAIL tour did not end in Settings\n");
    ui_refresh_screen(1);
    /* The newest entry, as the first start after updating to it shows it. */
    if (guide_start_whatsnew(whatsnew_table[1].version, whatsnew_table[0].version)) {
        ui_refresh_screen(1);
        shot("whatsnew");
        ui_key(UIK_BACK);
    } else {
        fprintf(stderr, "guide-check: FAIL no What's new for %s\n", whatsnew_table[0].version);
    }
    if (guide_active())
        fprintf(stderr, "guide-check: FAIL Back did not close What's new\n");
    /* Debug report screen (rssreader-debug.app); Back closes the app. */
    ui_show_report("/mnt/ext1/Al-Saheefa-debug-report_2026-12-22_15-04.txt");
    shot("debug_report");
    ui_key(UIK_BACK);
    if (!exit_requested)
        fprintf(stderr, "report-check: FAIL Back did not close the app\n");
    exit_requested = 0;
    ui_go_back();
    /* Update dialogs, from staged results (no network here). */
    /* A version just above this one, so the dialog reads like a real offer. */
    char next[32];
    {
        int ma = 0, mi = 0;
        sscanf(APP_VERSION, "%d.%d", &ma, &mi);
        snprintf(next, sizeof(next), "%d.%d.0", ma, mi + 1);
    }
    settings_update_checked(UPD_OK, next,
                            lang == LANG_AR ? "• قوائم أسرع\n• إصلاحات وتحسينات صغيرة"
                                            : "• Faster lists\n• Fixes and small improvements");
    shot("update_available");
    ui_key(UIK_BACK);
    settings_update_checked(UPD_LATEST, NULL, NULL);
    shot("update_latest");
    ui_key(UIK_BACK);
    settings_update_checked(UPD_NO_SERVER, NULL, NULL);
    shot("update_no_server");
    ui_key(UIK_BACK);
    /* The progress box with Cancel: downloading, installing, cancelling,
     * the last step (too late: no button), then cancelled. */
    {
        int bx, by, bw, bh;
        settings_update_stage(1, UPD_PHASE_DOWNLOAD, 1300000, 3145728, 1, 3, 0);
        shot("update_downloading");
        if (hit_rect(ACT_UPDATE_CANCEL, &bx, &by, &bw, &bh) != 0)
            fprintf(stderr, "update-check: FAIL no Cancel while downloading\n");
        settings_update_stage(1, UPD_PHASE_INSTALL, 2, 4, 2, 3, 0);
        shot("update_installing");
        if (hit_rect(ACT_UPDATE_CANCEL, &bx, &by, &bw, &bh) != 0)
            fprintf(stderr, "update-check: FAIL no Cancel while installing\n");
        settings_update_stage(1, UPD_PHASE_DOWNLOAD, 2200000, 3145728, 2, 3, 1);
        shot("update_cancelling");
        if (hit_rect(ACT_UPDATE_CANCEL, &bx, &by, &bw, &bh) == 0)
            fprintf(stderr, "update-check: FAIL Cancel still tappable while cancelling\n");
        settings_update_stage(1, UPD_PHASE_INSTALL, 3, 4, 3, 3, 0);
        shot("update_last_step");
        if (hit_rect(ACT_UPDATE_CANCEL, &bx, &by, &bw, &bh) == 0)
            fprintf(stderr, "update-check: FAIL Cancel shown after the last file\n");
        settings_update_stage(0, UPD_PHASE_DOWNLOAD, 0, 0, 0, 0, 0);
        settings_update_installed(UPD_CANCELLED, next);
        shot("update_cancelled");
        ui_key(UIK_BACK);
    }
    settings_update_installed(UPD_OK, next);
    shot("update_done");
    ui_key(UIK_BACK); /* closes the app in the real one */
    exit_requested = 0;
    ui_go_back();

    /* Search: English (any case), Arabic without hamza (matches الأمطار),
     * nothing found; an article opened from the results. */
    ui_open_screen(SCR_LIST);
    input_queue[0] = "COMET";
    input_queue[1] = "الامطار";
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
    fonts_open(0);
    shot("fonts");
    int serif = -1;
    for (int i = 0; i < fonts_count(); i++)
        if (strcmp(fonts_get(i)->family, "DejaVu Serif") == 0)
            serif = i;
    if (serif >= 0) {
        screen_fonts.action(ACT_PICK_FONT, serif);
        if (!store_font_regular() || !strstr(store_font_regular(), "Serif"))
            fprintf(stderr, "fonts-check: FAIL the reading font is not DejaVu Serif\n");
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
        fonts_open(0);
        screen_fonts.action(ACT_PICK_FONT, 0);
        ui_go_back();
        ui_go_back();
    }
    fonts_open(0);
    screen_fonts.action(ACT_FONT_HELP, 0);
    shot("font_help");
    ui_go_back();
    ui_go_back();

    /* Manage sources: Delete shows the checkboxes; select two, ask both
     * ways, cancel; Back leaves delete mode but not the page. */
    ui_goto(SCR_SOURCES);
    shot("sources");
    screen_sources.action(ACT_DELETE_MODE, 0);
    shot("sources_delete_mode");
    screen_sources.action(ACT_TOGGLE, 0);
    screen_sources.action(ACT_TOGGLE, 2);
    shot("sources_selected");
    screen_sources.action(ACT_DELETE_SELECTED, 0);
    shot("delete_confirm");
    ui_key(UIK_BACK);
    screen_sources.action(ACT_DELETE_KEEP, 0);
    shot("delete_keep_confirm");
    ui_key(UIK_BACK);
    screen_sources.action(ACT_SELECT_ALL, 0); /* selects all */
    screen_sources.action(ACT_SELECT_ALL, 0); /* clears */
    ui_key(UIK_BACK);
    if (sources_deleting() || ui_current() != SCR_SOURCES)
        fprintf(stderr, "sources-check: FAIL Back did not just leave delete mode\n");

    /* Turn a source off with its switch (its tap area, as a finger would),
     * see it in the filter panel, then on again. */
    {
        int sx, sy, sw, sh;
        if (hit_rect(ACT_SOURCE_SWITCH, &sx, &sy, &sw, &sh) == 0)
            ui_tap(sx + sw / 2, sy + sh / 2);
        int off = -1;
        for (int i = 0; i < store_source_count(); i++)
            if (store_source(i)->disabled)
                off = i;
        if (off < 0 || ui_current() != SCR_SOURCES)
            fprintf(stderr, "sources-check: FAIL switch did not turn a source off\n");
        shot("sources_one_off");
        ui_go_back();
        ui_go_back();
        ui_open_screen(SCR_LIST);
        screen_list.action(ACT_FILTERS, 0);
        shot("filters_source_off");
        ui_key(UIK_BACK);
        if (off >= 0)
            store_set_source_disabled(off, 0);
        store_save_sources();
        ui_goto(SCR_SETTINGS);
        ui_goto(SCR_SOURCES);
    }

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

    /* A maximum for a source with more articles: asked about the extra ones
     * (Later keeps them until the next download), then no limit again. */
    {
        int si = -1, most = 0;
        for (int i = 0; i < store_source_count(); i++) {
            int n = store_source_articles(store_source(i)->url, NULL);
            if (n > most) {
                most = n;
                si = i;
            }
        }
        if (si >= 0 && most > 2) {
            int before = store_article_count();
            source_edit_open(si);
            input_queue[0] = "2";
            input_queue[1] = "12x";
            input_queue[2] = "";
            input_n = 3;
            input_pos = 0;
            screen_edit.action(ACT_EDIT_FIELD, 2);
            shot("source_max_question");
            if (!ui_dialog_active() || store_source_max(si) != 2)
                fprintf(stderr, "max-check: FAIL no question, or the maximum was not set\n");
            ui_key(UIK_BACK); /* Later */
            if (store_article_count() != before)
                fprintf(stderr, "max-check: FAIL Later deleted articles\n");
            shot("source_max_details");
            screen_edit.action(ACT_EDIT_FIELD, 2); /* "12x": refused */
            shot("source_max_invalid");
            if (store_source_max(si) != 2)
                fprintf(stderr, "max-check: FAIL an invalid number changed the maximum\n");
            ui_key(UIK_BACK);
            screen_edit.action(ACT_EDIT_FIELD, 2); /* empty: no limit */
            if (store_source_max(si) != 0)
                fprintf(stderr, "max-check: FAIL empty did not mean no limit\n");
            ui_go_back();
        } else {
            fprintf(stderr, "max-check: FAIL no source with more than 2 articles\n");
        }
    }

    /* Add sources: type one, or add once from a file on the reader. Two
     * sources came earlier from a file (the sources list and Check feeds show them). */
    {
        const char *j = lang == LANG_AR
                            ? "{\"sources\":[{\"name\":\"المد والجزر\",\"url\":\"https://madd.example/rss.xml\"},"
                              "{\"name\":\"على خط التماس\",\"url\":\"https://tamas.example/rss.xml\"}]}"
                            : "{\"sources\":[{\"name\":\"Tide Tables\",\"url\":\"https://tide-tables.example/rss.xml\"},"
                              "{\"name\":\"Pitchside\",\"url\":\"https://pitchside.example/rss.xml\"}]}";
        srcfile_t f;
        if (srcfile_read_json(j, strlen(j), &f) >= 0) {
            store_import_sources(&f, 1, NULL, NULL);
            srcfile_free(&f);
        }
        store_save_sources();
    }
    ui_goto(SCR_ADD_SOURCES);
    shot("add_sources");
    {
        /* A sources file in the reader's main folder: the newest file, so first. */
        char sp[1100];
        snprintf(sp, sizeof(sp), "%s/my-sources.json", storage_root);
        char j[600]; /* each language run adds its own */
        const char *lc = lang == LANG_AR ? "ar" : "en";
        if (lang == LANG_AR)
            snprintf(j, sizeof(j),
                     "{\"sources\":[{\"name\":\"أخبار المدار\",\"url\":\"https://madar.example/%s/rss.xml\"},"
                     "{\"name\":\"المضمار\",\"url\":\"https://midmar.example/%s/rss.xml\"},"
                     "{\"name\":\"حديقة البيانات\",\"url\":\"https://bayanat.example/rss.xml\"}]}",
                     lc, lc);
        else
            snprintf(j, sizeof(j),
                     "{\"sources\":[{\"name\":\"Orbit Weekly\",\"url\":\"https://orbit-weekly.example/%s/rss.xml\"},"
                     "{\"name\":\"Trail & Track\",\"url\":\"https://trail-and-track.example/%s/rss.xml\"},"
                     "{\"name\":\"Byte Garden\",\"url\":\"https://byte-garden.example/rss.xml\"}]}",
                     lc, lc);
        file_write(sp, j, strlen(j));
    }
    screen_add_sources.action(ACT_CHOOSE_FILE, 0);
    shot("files");
    {
        int before = store_source_count();
        screen_files.action(ACT_PICK_FILE, 0);
        if (store_source_count() <= before)
            fprintf(stderr, "files-check: FAIL picking the sources file added nothing\n");
    }
    shot("file_imported");
    ui_key(UIK_BACK);

    /* An OPML file from another feed reader: two folders, and one feed that is
     * here already. */
    {
        char op[1100];
        snprintf(op, sizeof(op), "%s/my-feeds.opml", storage_root);
        const char *x =
            lang == LANG_AR
                ? "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<opml version=\"2.0\"><head><title>خلاصاتي</title></head>"
                  "<body><outline text=\"طبخ\">"
                  "<outline type=\"rss\" text=\"نار هادئة\" xmlUrl=\"https://nar-hadia.example/feed.xml\"/>"
                  "<outline type=\"rss\" text=\"طريق التوابل\" xmlUrl=\"https://tariq-tawabil.example/rss\"/></outline>"
                  "<outline text=\"سفر\">"
                  "<outline type=\"rss\" text=\"شواطئ بعيدة\" xmlUrl=\"https://shawatie.example/atom.xml\"/>"
                  "<outline type=\"rss\" text=\"قطارات الليل\" xmlUrl=\"https://qitarat.example/feed\"/></outline>"
                  "<outline type=\"rss\" text=\"نشرة الدوائر\" xmlUrl=\"https://dawaer.example/ar/rss.xml\"/>"
                  "</body></opml>\n"
                : "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<opml version=\"2.0\"><head><title>My feeds</title></head>"
                  "<body><outline text=\"Food\">"
                  "<outline type=\"rss\" text=\"Slow Simmer\" xmlUrl=\"https://slow-simmer.example/feed.xml\"/>"
                  "<outline type=\"rss\" text=\"Spice Route\" xmlUrl=\"https://spice-route.example/rss\"/></outline>"
                  "<outline text=\"Travel\">"
                  "<outline type=\"rss\" text=\"Far Shores\" xmlUrl=\"https://far-shores.example/atom.xml\"/>"
                  "<outline type=\"rss\" text=\"Night Trains\" xmlUrl=\"https://night-trains.example/feed\"/></outline>"
                  "<outline type=\"rss\" text=\"Circuit Notes\" xmlUrl=\"https://circuit-notes.example/en/rss.xml\"/>"
                  "</body></opml>\n";
        file_write(op, x, strlen(x));
        const char *f1 = lang == LANG_AR ? "طبخ" : "Food", *f2 = lang == LANG_AR ? "سفر" : "Travel";
        int before = store_source_count(), tags_before = tags_count(), ox, oy, ow, oh;

        ui_goto(SCR_ADD_SOURCES);
        screen_add_sources.action(ACT_CHOOSE_OPML, 0);
        shot("files_opml");
        screen_files.action(ACT_PICK_FILE, 0);
        shot("opml_folders");
        if (!ui_dialog_active())
            fprintf(stderr, "opml-check: FAIL no folders question\n");
        ui_key(UIK_BACK); /* Cancel */
        if (ui_dialog_active() || ui_current() != SCR_FILES || store_source_count() != before)
            fprintf(stderr, "opml-check: FAIL Cancel added sources or left the list\n");

        /* No: the feeds come without tags. */
        screen_files.action(ACT_PICK_FILE, 0);
        if (hit_rect(ACT_DIALOG_ALT, &ox, &oy, &ow, &oh) == 0)
            ui_tap(ox + ow / 2, oy + oh / 2);
        if (store_source_count() != before + 4 || tags_count() != tags_before || ui_current() != SCR_SOURCES)
            fprintf(stderr, "opml-check: FAIL No (sources %d, tags %d)\n", store_source_count() - before,
                    tags_count() - tags_before);
        ui_key(UIK_BACK); /* the message */
        while (store_source_count() > before)
            store_remove_source(store_source_count() - 1, 0);

        /* Yes: each folder becomes a tag. */
        ui_goto(SCR_ADD_SOURCES);
        screen_add_sources.action(ACT_CHOOSE_OPML, 0);
        screen_files.action(ACT_PICK_FILE, 0);
        if (hit_rect(ACT_DIALOG_OK, &ox, &oy, &ow, &oh) == 0)
            ui_tap(ox + ow / 2, oy + oh / 2);
        shot("opml_imported");
        int t1 = tags_find(f1), t2 = tags_find(f2), tagged = 0;
        for (int i = 0; i < store_source_count(); i++)
            tagged += t1 && t2 && (store_source(i)->tag == t1 || store_source(i)->tag == t2);
        if (store_source_count() != before + 4 || tags_count() != tags_before + 2 || tagged != 4)
            fprintf(stderr, "opml-check: FAIL Yes (sources %d, tags %d, tagged %d)\n", store_source_count() - before,
                    tags_count() - tags_before, tagged);
        ui_key(UIK_BACK);
        /* The later scenes show the demo's sources and tags only. */
        while (store_source_count() > before)
            store_remove_source(store_source_count() - 1, 0);
        tags_delete(t1);
        tags_delete(t2);
        tags_save();
        store_save_sources();
    }

    /* Export: OPML or JSON. */
    {
        char date[16], jp[1100], op[1100];
        time_t now = time(NULL);
        struct tm tmv;
        localtime_r(&now, &tmv);
        strftime(date, sizeof(date), "%Y-%m-%d", &tmv);
        snprintf(jp, sizeof(jp), "%s/Al-Saheefa-sources-%s.json", storage_root, date);
        snprintf(op, sizeof(op), "%s/Al-Saheefa-sources-%s.opml", storage_root, date);
        int ox, oy, ow, oh;
        ui_do_export();
        shot("export_format");
        ui_key(UIK_BACK); /* Cancel */
        if (ui_dialog_active() || file_exists(jp) || file_exists(op))
            fprintf(stderr, "export-check: FAIL Cancel saved a file\n");
        ui_do_export();
        if (hit_rect(ACT_DIALOG_ALT, &ox, &oy, &ow, &oh) == 0)
            ui_tap(ox + ow / 2, oy + oh / 2); /* OPML */
        shot("exported_opml");
        ui_key(UIK_BACK);
        ui_do_export();
        if (hit_rect(ACT_DIALOG_OK, &ox, &oy, &ow, &oh) == 0)
            ui_tap(ox + ow / 2, oy + oh / 2); /* JSON */
        shot("exported");
        ui_key(UIK_BACK);
        for (int k = 0; k < 2; k++) {
            size_t len;
            char *txt = file_read(k ? op : jp, &len);
            srcfile_t f;
            int n = !txt ? -1 : k ? srcfile_read_opml(txt, len, &f) : srcfile_read_json(txt, len, &f);
            if (n != store_source_count())
                fprintf(stderr, "export-check: FAIL %s has %d of %d sources\n", k ? "OPML" : "JSON", n,
                        store_source_count());
            if (n >= 0)
                srcfile_free(&f);
            free(txt);
        }
    }
    ui_go_back();

    ui_open_screen(SCR_LIST);
    overlay_shots();
    headlines_shots(lang);
    notes_shots(lang);
    {
        int keep = shot_no;
        shot_no = 200;
        tag_shots(lang);
        shot_no = keep;
    }
    ui_open_screen(SCR_LIST);
    ui_progress(tr(S_REFRESHING), lang == LANG_AR ? "مختبر وحقل" : "Field & Lab", 3, 7);
    shot("progress");
    char msg[256];
    int k = snprintf(msg, sizeof(msg), tr(S_NEW_ARTICLES), 42);
    snprintf(msg + k, sizeof(msg) - k, "\n%s", tr(S_TAP_REFRESH));
    ui_message(msg);
    shot("message");
    ui_key(UIK_BACK);
}

/* Hold on line k of the article at its start side, drag to line k2's end. */
static int select_lines(int k, int k2)
{
    int x0, x1, y, h, rtl;
    if (article_test_line(k, &x0, &x1, &y, &h, &rtl))
        return -1;
    int sx = rtl ? x1 - px(20) : x0 + px(20);
    if (!ui_hold(sx, y + h / 2))
        return -1;
    if (article_test_line(k2, &x0, &x1, &y, &h, &rtl))
        return -1;
    ui_drag(rtl ? x0 + px(20) : x1 - px(20), y + h / 2);
    return 0;
}

/* Highlights and notes: the first-hold tip, selecting, the bar, a highlight,
 * a note, the card, the QR code, the notes view in both ways, a deleted
 * article's note, search, filters, select, and the export screen and files. */
static void notes_shots(lang_t lang)
{
    while (notes_count())
        notes_remove(0);
    int art = find_article(lang == LANG_AR);
    prefs_set_tips(0);
    ui_open_screen(SCR_LIST);
    ui_open_article(art);
    shot("hold_tip");
    ui_key(UIK_BACK);
    if (!prefs_tip_seen(TIP_HOLD))
        fprintf(stderr, "notes-check: FAIL the tip is not remembered\n");
    screen_article.page(1); /* page 2: text from the top */
    screen_article.page(-1);
    int k0 = 0;
    {
        /* The first lines of the body on page 1 (after the title). */
        int x0, x1, y, h, rtl;
        while (article_test_line(k0, &x0, &x1, &y, &h, &rtl) == 0 && y < px(400))
            k0++;
    }
    if (select_lines(k0, k0) != 0)
        fprintf(stderr, "notes-check: FAIL hold did not select\n");
    shot("select_word");
    select_lines(k0, k0 + 2);
    shot("select_drag");
    ui_release(0, 0);
    shot("select_bar");
    screen_article.action(ACT_SEL_HIGHLIGHT, 0);
    if (notes_count() != 1)
        fprintf(stderr, "notes-check: FAIL highlight not saved (%d)\n", notes_count());
    select_lines(k0 + 4, k0 + 5);
    ui_release(0, 0);
    input_queue[0] = lang == LANG_AR ? "\xD9\x81\xD9\x83\xD8\xB1\xD8\xA9 \xD9\x85\xD9\x87\xD9\x85\xD8\xA9 \xD9\x84\xD9\x84\xD9\x85\xD9\x82\xD8\xA7\xD9\x84" /* فكرة مهمة للمقال */
                                     : "Good point for the newsletter";
    input_n = 1;
    input_pos = 0;
    screen_article.action(ACT_SEL_NOTE, 0);
    shot("highlights");
    if (notes_count() != 2 || !notes_get(1)->note)
        fprintf(stderr, "notes-check: FAIL note not saved\n");
    /* Tap the second highlight: its card. */
    {
        int hx, hy, hw, hh;
        int found = -1;
        for (int i = 0; i < 2 && found < 0; i++)
            if (hit_rect(ACT_NOTE_OPEN, &hx, &hy, &hw, &hh) == 0)
                found = i;
        if (found < 0)
            fprintf(stderr, "notes-check: FAIL no highlight to tap\n");
        else
            ui_tap(hx + hw / 2, hy + hh / 2);
    }
    if (ui_current() != SCR_NOTE)
        fprintf(stderr, "notes-check: FAIL tapping a highlight did not open it\n");
    shot("note_card");
    screen_note.action(ACT_NOTE_QR, 0);
    shot("note_qr");
    ui_go_back();
    ui_go_back();
    /* A long selection as a QR code: cut, and said so. */
    {
        int last = k0, x0, x1, y, h, rtl;
        while (article_test_line(last + 1, &x0, &x1, &y, &h, &rtl) == 0)
            last++;
        select_lines(k0, last);
    }
    ui_release(0, 0);
    screen_article.action(ACT_SEL_QR, 0);
    shot("select_qr");
    ui_go_back();
    screen_article.action(ACT_NOTES_ARTICLE, 0);
    shot("notes_of_article");
    ui_go_back();
    ui_go_back();

    /* Notes of other articles, one of them deleted. */
    for (int i = 0, ai = 0; i < 4 && ai < store_article_count(); ai++) {
        const article_t *a = store_article(ai);
        if (ai == art || !a->title || text_is_rtl(a->title) != (lang == LANG_AR))
            continue;
        i++;
        char *body = store_load_body(a->id);
        if (!body)
            continue;
        char q[200];
        snprintf(q, sizeof(q), "%.*s", 120, body);
        utf8_truncate(q, 90);
        char *sp = strrchr(q, ' ');
        if (sp && sp > q + 40)
            *sp = 0;
        notes_add(a->id, 0, 90, q, i == 2 ? (lang == LANG_AR ? "\xD9\x84\xD9\x84\xD9\x85\xD8\xB1\xD8\xA7\xD8\xAC\xD8\xB9\xD8\xA9" /* للمراجعة */ : "Check this later") : NULL);
        free(body);
    }
    notes_save();
    {
        cJSON *root = store_json_load("notes.json");
        cJSON *list = root ? cJSON_GetObjectItem(root, "notes") : NULL;
        if (list && cJSON_GetArraySize(list) > 0) {
            cJSON *gone = cJSON_Duplicate(cJSON_GetArrayItem(list, cJSON_GetArraySize(list) - 1), 1);
            cJSON_ReplaceItemInObject(gone, "id", cJSON_CreateString("00000000000000aa"));
            cJSON_ReplaceItemInObject(gone, "article_id", cJSON_CreateString("ffffffffffffffff"));
            cJSON_ReplaceItemInObject(gone, "article_title",
                                      cJSON_CreateString(lang == LANG_AR ? "\xD9\x85\xD9\x82\xD8\xA7\xD9\x84 \xD9\x82\xD8\xAF\xD9\x8A\xD9\x85" /* مقال قديم */ : "An older article"));
            cJSON_AddItemToArray(list, gone);
            store_json_save("notes.json", root);
        }
        cJSON_Delete(root);
        notes_load();
    }
    /* The card of a deleted article's note: download it again, its link. */
    note_open("00000000000000aa", 0);
    shot("note_deleted");
    int hx, hy, hw, hh;
    if (ui_current() != SCR_NOTE || hit_rect(ACT_NOTE_DOWNLOAD, &hx, &hy, &hw, &hh) != 0 ||
        hit_rect(ACT_NOTE_GO, &hx, &hy, &hw, &hh) == 0)
        fprintf(stderr, "notes-check: FAIL the deleted article's card has no Download again\n");
    screen_note.action(ACT_NOTE_LINK_QR, 0);
    shot("note_link_qr");
    if (ui_current() != SCR_QR)
        fprintf(stderr, "notes-check: FAIL Link as QR did not show the QR code\n");
    ui_go_back();
    ui_go_back();
    ui_open_screen(SCR_LIST);
    shot("home_notes_button");
    screen_list.action(ACT_NOTES, 0);
    if (ui_current() != SCR_NOTES)
        fprintf(stderr, "notes-check: FAIL the Notes button did not open the notes\n");
    screen_notes.action(ACT_NOTES_VIEW, NOTES_BY_ARTICLE);
    shot("notes_by_article");
    screen_notes.action(ACT_NOTES_VIEW, NOTES_ALL);
    shot("notes_all");
    notes_search(lang == LANG_AR ? "\xD9\x81\xD9\x83\xD8\xB1\xD8\xA9" /* فكرة */ : "newsletter");
    shot("notes_search");
    screen_notes.action(ACT_NOTES_CLEAR, 0);
    screen_notes.action(ACT_NOTES_FILTER, 0);
    screen_notes.action(ACT_NF_TYPE, 1);
    screen_notes.action(ACT_NF_ART, 0);
    shot("notes_filters");
    screen_notes.action(ACT_NF_APPLY, 0);
    shot("notes_filtered");
    screen_notes.action(ACT_NOTES_FILTER, 0);
    screen_notes.action(ACT_NF_RESET, 0);
    screen_notes.action(ACT_NF_APPLY, 0);
    screen_notes.action(ACT_SELECT_MODE, 0);
    screen_notes.action(ACT_SELECT_ALL, 0);
    shot("notes_select");
    screen_notes.action(ACT_NOTES_EXPORT, 0);
    if (ui_current() != SCR_NOTES_EXPORT)
        fprintf(stderr, "notes-check: FAIL Export did not open\n");
    screen_notes_export.action(ACT_NX_FORMAT, NEXP_PDF);
    shot("notes_export_pdf");
    {
        int scans = library_scans;
        screen_notes_export.action(ACT_NX_SAVE, 0);
        if (library_scans != scans + 1)
            fprintf(stderr, "library-scan-check: FAIL notes export did not ask for a library scan\n");
    }
    shot("notes_export_saved");
    ui_key(UIK_BACK);
    screen_notes_export.action(ACT_NX_FORMAT, NEXP_MD);
    screen_notes_export.action(ACT_NX_GROUP, NGROUP_DATE);
    shot("notes_export_md");
    screen_notes_export.action(ACT_NX_SAVE, 0);
    ui_key(UIK_BACK);
    screen_notes_export.action(ACT_NX_FORMAT, NEXP_TXT);
    screen_notes_export.action(ACT_NX_GROUP, NGROUP_ARTICLE);
    screen_notes_export.action(ACT_NX_SAVE, 0);
    ui_key(UIK_BACK);
    screen_notes_export.action(ACT_NX_FORMAT, NEXP_PDF);
    ui_go_back();
    /* Delete two from select mode. */
    screen_notes.action(ACT_SELECT_ALL, 0);
    screen_notes.action(ACT_TOGGLE, 0);
    screen_notes.action(ACT_TOGGLE, 1);
    int before = notes_count();
    screen_notes.action(ACT_NOTES_DELETE, 0);
    shot("notes_delete_ask");
    ui_tap(0, 0); /* misses the dialog's buttons: nothing */
    screen_notes.action(ACT_SELECT_DONE, 0);
    (void)before;
    ui_go_back();
    while (notes_count())
        notes_remove(0);
    notes_save();
}

/* Tags: the Tags page, the editor, a tag's articles and the picker. Tags
 * are made in the scene's language and removed at the end. */
static void tag_shots(lang_t lang)
{
    int ar = lang == LANG_AR;
    for (int i = 0; i < 4 && ui_dialog_active(); i++)
        ui_key(UIK_BACK);
    while (tags_count())
        tags_delete(tags_get(0)->id);
    ui_open_screen(SCR_LIST);
    screen_list.action(ACT_TAGS, 0);
    shot("tags_empty");

    /* A new tag in the editor: name typed, a color chosen. */
    screen_tags.action(ACT_TAG_NEW, 0);
    shot("tag_new");
    input_queue[0] = ar ? "\xD8\xB1\xD9\x8A\xD8\xA7\xD8\xB6\xD8\xA9" : "Sport"; /* رياضة */
    input_n = 1;
    input_pos = 0;
    screen_tag_edit.action(ACT_TAG_NAME, 0);
    screen_tag_edit.action(ACT_TAG_COLOR, TAG_GREEN);
    shot("tag_new_filled");
    screen_tag_edit.action(ACT_TAG_SAVE, 0);
    if (ui_current() != SCR_TAGS || tags_count() != 1)
        fprintf(stderr, "tags-check: FAIL save did not make the tag\n");
    /* The same name again (another case): refused. */
    input_queue[0] = ar ? "\xD8\xB1\xD9\x8A\xD8\xA7\xD8\xB6\xD8\xA9" : "SPORT";
    input_n = 1;
    input_pos = 0;
    screen_tags.action(ACT_TAG_NEW, 0);
    screen_tag_edit.action(ACT_TAG_NAME, 0);
    screen_tag_edit.action(ACT_TAG_SAVE, 0);
    shot("tag_duplicate");
    if (tags_count() != 1)
        fprintf(stderr, "tags-check: FAIL duplicate name accepted\n");
    ui_key(UIK_BACK); /* the message */
    ui_key(UIK_BACK); /* the editor */
    input_n = input_pos = 0;

    /* More tags, and some articles of the scene's language tagged. */
    static const char *en_names[] = {"Technology", "Space", "Read later", "Football", "Science"};
    static const char *ar_names[] = {"تقنية", "الفضاء", "اقرأ لاحقاً", "كرة القدم", "علوم"};
    static const tag_color_t colors[] = {TAG_BLUE, TAG_ORANGE, TAG_PURPLE, TAG_YELLOW, TAG_TEAL};
    int ids[6];
    ids[0] = tags_get(0)->id;
    for (int i = 0; i < 5; i++)
        tags_add(ar ? ar_names[i] : en_names[i], colors[i], &ids[i + 1]);
    int k = 0;
    /* By topic: the demo's sources are tech, sports and science, in order. */
    int per_topic[3] = {0, 0, 0};
    for (int i = 0; i < store_article_count(); i++) {
        int topic = store_source_index(store_article(i)->source_url) % 3;
        if (topic < 0)
            topic = k % 3;
        if (++per_topic[topic] != 2) /* not all: the source's tag question below needs untagged ones */
            store_article_set_tag(i, topic == 0 ? ids[1] : topic == 1 ? ids[0] : ids[5], 1);
        if (topic == 2 && k % 2 == 0)
            store_article_set_tag(i, ids[2], 1); /* Space */
        if (topic == 1 && k % 2 == 1)
            store_article_set_tag(i, ids[4], 1); /* Football */
        if (k % 3 == 0)
            store_article_set_tag(i, ids[3], 1); /* Read later */
        k++;
    }
    tags_save();
    store_save_index();
    ui_refresh_screen(1);
    shot("tags");

    /* A tag's articles. */
    screen_tags.action(ACT_TAG_OPEN, ids[0]);
    shot("tag_articles");
    ui_key(UIK_BACK);

    /* Editing a tag, and the question before deleting one. */
    screen_tags.action(ACT_TAG_EDIT, ids[2]);
    shot("tag_edit");
    screen_tag_edit.action(ACT_TAG_DELETE, 0);
    shot("tag_delete_q");
    ui_key(UIK_BACK);
    ui_key(UIK_BACK);

    /* The picker, for one article and for several. */
    int one = -1, sel[3], ns = 0;
    for (int i = 0; i < store_article_count() && ns < 3; i++)
        if (text_is_rtl(store_article(i)->title) == ar) {
            if (one < 0)
                one = i;
            sel[ns++] = i;
        }
    tag_pick_articles(&one, 1);
    shot("tag_pick_one");
    screen_tag_pick.action(ACT_TAG_PICK, ids[5]);
    if (!store_article_has_tag(one, ids[5]))
        fprintf(stderr, "tags-check: FAIL picking did not tag the article\n");
    ui_key(UIK_BACK);
    tag_pick_articles(sel, ns);
    shot("tag_pick_many");
    ui_key(UIK_BACK);

    /* An article's tags on its first page; the list rows. */
    ui_open_screen(SCR_LIST);
    store_set_position(one, 0, 0);
    ui_open_article(one);
    shot("article_tags");
    screen_article.action(ACT_TAG_ARTICLE, 0);
    if (ui_current() != SCR_TAG_PICK)
        fprintf(stderr, "tags-check: FAIL the chips did not open the picker\n");
    ui_go_home();
    ui_open_screen(SCR_LIST);
    shot("list_tags");
    /* Select mode with the Tag button. */
    screen_list.action(ACT_SELECT_MODE, 0);
    screen_list.action(ACT_TOGGLE, sel[0]);
    screen_list.action(ACT_TOGGLE, sel[1]);
    shot("select_tag");
    screen_list.action(ACT_TAG_SELECTED, 0);
    if (ui_current() != SCR_TAG_PICK)
        fprintf(stderr, "tags-check: FAIL select mode did not open the picker\n");
    ui_key(UIK_BACK);
    screen_list.action(ACT_SELECT_DONE, 0);

    /* A source's tag: the details row, the picker, the question. */
    int si = -1;
    for (int i = 0; i < store_source_count() && si < 0; i++)
        if (text_is_rtl(store_source(i)->name) == ar && store_source_articles(store_source(i)->url, NULL) > 0)
            si = i;
    if (si < 0)
        si = 0;
    const char *surl = store_source(si)->url;
    ui_goto(SCR_SOURCES);
    screen_sources.action(ACT_OPEN_SOURCE, si);
    screen_edit.action(ACT_TAG_PICK, 0);
    shot("source_tag_pick");
    screen_tag_pick.action(ACT_TAG_PICK, ids[1]);
    shot("source_tag_question");
    if (store_source(si)->tag != ids[1])
        fprintf(stderr, "tags-check: FAIL the source did not get the tag\n");
    ui_key(UIK_BACK); /* Only new ones */
    int n_src = store_source_articles(surl, NULL), n_tagged = 0;
    for (int i = 0; i < store_article_count(); i++)
        n_tagged += !strcmp(store_article(i)->source_url, surl) && store_article_has_tag(i, ids[1]);
    if (n_tagged == n_src && n_src > 1)
        fprintf(stderr, "tags-check: FAIL 'only new ones' tagged the old articles\n");
    shot("source_details_tag");
    ui_key(UIK_BACK);
    shot("sources_tags");
    ui_go_home();

    /* The filter panel's Tags group; a tag filter on the list. */
    ui_open_screen(SCR_LIST);
    screen_list.action(ACT_FILTERS, 0);
    filters_action(ACT_FILTER_TAG, ids[3]);
    shot("filters_tags");
    filters_action(ACT_FILTER_APPLY, 0);
    shot("list_filtered_tag");
    for (int i = 0; i < store_article_count(); i++)
        if (store_article_matches(i) && !store_article_has_tag(i, ids[3]))
            fprintf(stderr, "tags-check: FAIL the tag filter let an untagged article through\n");
    screen_list.action(ACT_FILTER_CLEAR, 0);
    store_set_source_tag(si, 0);
    store_save_sources();

    /* Deleting a tag takes it off the articles. */
    int del = ids[4], had = store_tag_article_count(ids[4]);
    tags_delete(del);
    if (had && store_tag_article_count(del))
        fprintf(stderr, "tags-check: FAIL deleted tag left on articles\n");
    /* Leave no tags for the scenes after these. */
    while (tags_count())
        tags_delete(tags_get(0)->id);
    tags_save();
    store_save_index();
    store_save_sources();
    store_save_settings();
    ui_go_home();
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

/* The ten tag colors in gray (as the 632 shows them) and as a color
 * reader would, with chips in a few sizes. */
static void tag_sheet(void)
{
    ui_init(); /* the sizes chips use */
    gfx_clear(GFX_WHITE);
    static const char *names[TAG_COLORS] = {"Red", "Orange", "Yellow", "Green", "Teal",
                                            "Blue", "Purple", "Pink", "Brown", "Gray"};
    for (int i = 0; i < TAG_COLORS; i++) {
        int x = 40 + (i % 5) * 200, y = 40 + (i / 5) * 230;
        tag_swatch(x, y, 160, 160, i);
        text_draw_simple(names[i], 30, TFONT_REGULAR, x, y + 170, 160, 1, TALIGN_CENTER, GFX_BLACK);
    }
    int y = 520;
    for (int k = 0; k < 3; k++) {
        int h = 44 + 16 * k, x = 40;
        for (int i = 0; i < TAG_COLORS; i++) {
            tag_t t = {i + 1, (char *)names[i], (tag_color_t)i};
            int w = tag_chip_width(h, &t, NULL, 22 + 4 * k, 1000);
            if (x + w > 1040) {
                x = 40;
                y += h + 16;
            }
            tag_chip(x, y, h, &t, NULL, 22 + 4 * k, 1000);
            x += w + 14;
        }
        y += h + 40;
    }
    for (int k = 0; k < 3; k++) /* the tag icon */
        icon_draw(ICON_TAG, 40 + k * 160, y, 40 + 30 * k, GFX_BLACK);
    char path[1024];
    snprintf(path, sizeof(path), "%s/tags.png", out_dir);
    gfx_save_png(path);
    snprintf(path, sizeof(path), "%s/tags_color.png", out_dir);
    gfx_save_png_color(path);
    printf("%s\n", path);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: %s <fonts_dir> <data_dir> <out_dir> [live_refresh_data_dir]\n", argv[0]);
        return 2;
    }
    out_dir = argv[3];
    storage_root = argv[2];
    {
        struct stat stv;
        snprintf(lang_dir[LANG_EN], sizeof(lang_dir[0]), "%s/en", argv[2]);
        snprintf(lang_dir[LANG_AR], sizeof(lang_dir[1]), "%s/ar", argv[2]);
        per_lang = stat(lang_dir[LANG_EN], &stv) == 0 && stat(lang_dir[LANG_AR], &stv) == 0;
        if (per_lang)
            storage_root = lang_dir[LANG_EN];
    }
    /* The device's folders; fonts_dir (the host's DejaVu fonts) stands in
     * for the reader's own fonts. */
    fonts_add_dir(SOURCE_DIR "/fonts", FONT_BUNDLED);
    fonts_add_dir("/mnt/ext1/system/fonts", FONT_ADDED);
    fonts_add_dir(argv[1], FONT_DEVICE);
    fonts_scan();
    if (gfx_init(1072, 1448) || text_init() || fonts_apply() || store_init(storage_root)) {
        fprintf(stderr, "init failed\n");
        return 1;
    }
    text_set_font(NULL, NULL);
    if (brand_load(SOURCE_DIR "/fonts/brand"))
        fprintf(stderr, "brand-check: FAIL the name's fonts are missing\n");
    prefs_set_tip_seen(TIP_HOLD); /* the tip has its own scene */
    if (!fonts_arabic_ok())
        fprintf(stderr, "font-check: FAIL no Arabic font in %s\n", argv[1]);
    icon_sheet();
    tag_sheet();
    run(LANG_EN);
    if (per_lang) {
        store_shutdown();
        storage_root = lang_dir[LANG_AR];
        store_init(storage_root);
        prefs_set_tip_seen(TIP_HOLD);
    }
    run(LANG_AR);

    /* A reader with no font that has Arabic letters (DejaVu Serif only):
     * the notice in Settings, and the message when Arabic is tapped. */
    {
        char fdir[1100], fpath[1200];
        snprintf(fdir, sizeof(fdir), "%s/no-arabic-fonts", out_dir);
        mkdir_p(fdir);
        snprintf(fpath, sizeof(fpath), "%s/DejaVuSerif.ttf", fdir);
        unlink(fpath);
        char src[1200];
        snprintf(src, sizeof(src), "%s/DejaVuSerif.ttf", argv[1]);
        if (symlink(src, fpath) != 0)
            fprintf(stderr, "font-check: FAIL cannot link %s\n", src);
        fonts_shutdown();
        fonts_add_dir(fdir, FONT_DEVICE);
        fonts_scan();
        if (fonts_apply() || fonts_arabic_ok())
            fprintf(stderr, "font-check: FAIL no-Arabic folder\n");
        text_set_font(NULL, NULL);
        i18n_set_lang(LANG_EN);
        ui_init();
        shot_no = 300;
        ui_goto(SCR_SETTINGS);
        shot("settings_no_arabic");
        screen_settings.action(ACT_LANG, LANG_AR);
        shot("settings_no_arabic_tap");
        if (i18n_lang() != LANG_EN)
            fprintf(stderr, "font-check: FAIL switched to Arabic without a font\n");
        ui_key(UIK_BACK);
        fonts_shutdown();
        unlink(fpath);
        rmdir(fdir);
        fonts_add_dir(SOURCE_DIR "/fonts", FONT_BUNDLED);
        fonts_add_dir("/mnt/ext1/system/fonts", FONT_ADDED);
        fonts_add_dir(argv[1], FONT_DEVICE);
        fonts_scan();
        fonts_apply();
        text_set_font(NULL, NULL);
    }

    /* Empty state with no data. */
    store_shutdown();
    char empty[1100];
    snprintf(empty, sizeof(empty), "%s/empty", argv[2]);
    store_init(empty);
    for (int l = 0; l < 2; l++) {
        i18n_set_lang((lang_t)l);
        ui_init();
        ui_open_screen(SCR_LIST);
        shot_no = 310;
        shot("empty");
        /* First start with no data: the short tour (buttons, then a card). */
        store_set_last_version("");
        guide_on_start();
        if (guide_steps() != 4)
            fprintf(stderr, "guide-check: FAIL fresh start gave %d steps\n", guide_steps());
        ui_refresh_screen(1);
        shot("guide_welcome");
        ui_key(l == LANG_AR ? UIK_PREV : UIK_NEXT);
        shot("guide_empty_1");
        ui_key(l == LANG_AR ? UIK_PREV : UIK_NEXT);
        shot("guide_empty_2");
        ui_key(l == LANG_AR ? UIK_PREV : UIK_NEXT);
        shot("guide_empty_3");
        ui_key(UIK_BACK);
        guide_on_start(); /* same version again: nothing */
        if (guide_active())
            fprintf(stderr, "guide-check: FAIL guide shown twice\n");
        /* Delete a source but keep its article: back on the normal page. */
        store_add_source("Test", "https://t.example/rss");
        article_t ta;
        memset(&ta, 0, sizeof(ta));
        hash_hex(l ? "kept-ar" : "kept-en", ta.id);
        ta.source_url = "https://t.example/rss";
        ta.source_name = "Test";
        ta.title = "Kept article";
        store_add_article(&ta, "one two three");
        ui_goto(SCR_SOURCES);
        screen_sources.action(ACT_DELETE_MODE, 0);
        screen_sources.action(ACT_TOGGLE, 0);
        screen_sources.action(ACT_DELETE_KEEP, 0);
        int ox, oy, ow, oh;
        if (hit_rect(ACT_DIALOG_OK, &ox, &oy, &ow, &oh) == 0)
            ui_tap(ox + ow / 2, oy + oh / 2);
        if (sources_deleting() || ui_current() != SCR_SOURCES || store_source_count() != 0 ||
            store_find_article(ta.id) < 0)
            fprintf(stderr, "sources-check: FAIL keep-delete (deleting %d, sources %d)\n", sources_deleting(),
                    store_source_count());
        shot("sources_after_delete");
        ui_go_back();
        char *ids[1] = {ta.id};
        store_delete_articles(ids, 1);
    }
    store_shutdown();

    /* Optional: a real refresh through the app's own code (Refresh button,
     * worker, overlay), against the data dir given as 4th argument. */
    if (argc > 4) {
        store_init(argv[4]);
        net_init(NULL);
        for (int l = 0; l < 2; l++) {
            i18n_set_lang((lang_t)l);
            ui_init();
            ui_open_screen(SCR_LIST);
            screen_list.action(ACT_REFRESH, 0);
            shot_no = 320;
            shot("refresh_live");
            ui_key(UIK_BACK); /* Close */
            shot("refresh_live_closed");
        }
        net_shutdown();
        store_shutdown();
    }
    fonts_shutdown();
    text_shutdown();
    gfx_shutdown();
    return 0;
}
