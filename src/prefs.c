#include "prefs.h"

#include "cJSON.h"

#include <stdlib.h>
#include <string.h>

static const reading_prefs_t presets[RM_COUNT - 1] = {
    /* title body list summ meta ui  line para margin align letter word bold */
    {100, 100, 100, 100, 100, 100, 108, 100, 100, ALIGN_START, 0, 0, 0},  /* Standard */
    {100, 100, 100, 100, 100, 100, 112, 100, 100, ALIGN_START, 0, 0, 1},  /* High contrast */
    {100, 104, 100, 100, 100, 100, 165, 140, 160, ALIGN_START, 6, 35, 0}, /* Easy reading */
    {140, 140, 130, 130, 125, 120, 150, 130, 110, ALIGN_START, 0, 0, 0},  /* Large print */
};

static theme_mode_t s_theme;
static int s_bg, s_fg, s_invert_pics;
static reading_prefs_t s_reading;
static reading_mode_t s_mode;
static int s_zen;
static int s_tips; /* one-time tips already shown (bits) */
static notes_view_t s_notes_view;
static notes_export_prefs_t s_nexp;

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void prefs_defaults(void)
{
    s_theme = THEME_DEVICE;
    s_bg = 255;
    s_fg = 0;
    s_invert_pics = 0;
    s_reading = presets[RM_STANDARD];
    s_mode = RM_STANDARD;
    s_zen = 0; /* the tips seen are kept: not a display choice */
    s_notes_view = NOTES_BY_ARTICLE;
    s_nexp.format = NEXP_PDF;
    s_nexp.group = NGROUP_ARTICLE;
    s_nexp.newest = 1;
    s_nexp.include = NINC_NOTES | NINC_QUOTES | NINC_DATES | NINC_SOURCE;
}

static void sanitize(reading_prefs_t *r)
{
    r->title = clampi(r->title, READ_SIZE_MIN, READ_SIZE_MAX);
    r->body = clampi(r->body, READ_SIZE_MIN, READ_SIZE_MAX);
    r->list_title = clampi(r->list_title, READ_SIZE_MIN, READ_SIZE_MAX);
    r->summary = clampi(r->summary, READ_SIZE_MIN, READ_SIZE_MAX);
    r->meta = clampi(r->meta, READ_SIZE_MIN, READ_SIZE_MAX);
    r->ui = clampi(r->ui, READ_SIZE_MIN, 160);
    r->line = clampi(r->line, 100, 220);
    r->para = clampi(r->para, 0, 300);
    r->margin = clampi(r->margin, 50, 250);
    r->align = r->align == ALIGN_JUSTIFY ? ALIGN_JUSTIFY : ALIGN_START;
    r->letter = clampi(r->letter, 0, 15);
    r->word = clampi(r->word, 0, 100);
    r->bold = r->bold ? 1 : 0;
}

static reading_mode_t match_mode(const reading_prefs_t *r)
{
    for (int m = 0; m < RM_COUNT - 1; m++)
        if (!memcmp(r, &presets[m], sizeof(*r)))
            return (reading_mode_t)m;
    return RM_CUSTOM;
}

static int ji(const cJSON *o, const char *k, int def)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsNumber(v) ? (int)v->valuedouble : def;
}

static const char *js(const cJSON *o, const char *k)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

static const char *theme_names[] = {"device", "light", "dark", "custom"};
static const char *mode_names[] = {"standard", "contrast", "easy", "large", "custom"};

void prefs_load(const cJSON *root)
{
    prefs_defaults();
    const cJSON *t = cJSON_GetObjectItemCaseSensitive(root, "theme");
    if (cJSON_IsObject(t)) {
        const char *m = js(t, "mode");
        for (int i = 0; m && i < 4; i++)
            if (!strcmp(m, theme_names[i]))
                s_theme = (theme_mode_t)i;
        int bg = clampi(ji(t, "bg", 255), 0, 255), fg = clampi(ji(t, "fg", 0), 0, 255);
        if (prefs_colors_readable(bg, fg)) {
            s_bg = bg;
            s_fg = fg;
        }
        s_invert_pics = ji(t, "invert_pictures", 0) ? 1 : 0;
    }
    const cJSON *r = cJSON_GetObjectItemCaseSensitive(root, "reading");
    if (cJSON_IsObject(r)) {
        reading_prefs_t v = presets[RM_STANDARD];
        v.title = ji(r, "title", v.title);
        v.body = ji(r, "body", v.body);
        v.list_title = ji(r, "list_title", v.list_title);
        v.summary = ji(r, "summary", v.summary);
        v.meta = ji(r, "meta", v.meta);
        v.ui = ji(r, "ui", v.ui);
        v.line = ji(r, "line", v.line);
        v.para = ji(r, "para", v.para);
        v.margin = ji(r, "margin", v.margin);
        v.align = ji(r, "align", v.align);
        v.letter = ji(r, "letter", v.letter);
        v.word = ji(r, "word", v.word);
        v.bold = ji(r, "bold", v.bold);
        sanitize(&v);
        s_reading = v;
        s_mode = match_mode(&v);
    }
    s_zen = ji(root, "zen", 0) ? 1 : 0;
    s_tips = ji(root, "tips", 0);
    const char *nv = js(root, "notes_view");
    s_notes_view = nv && !strcmp(nv, "all") ? NOTES_ALL : NOTES_BY_ARTICLE;
    const cJSON *ne = cJSON_GetObjectItemCaseSensitive(root, "notes_export");
    if (cJSON_IsObject(ne)) {
        notes_export_prefs_t e = s_nexp;
        e.format = ji(ne, "format", e.format);
        e.group = ji(ne, "group", e.group);
        e.newest = ji(ne, "newest", e.newest);
        e.include = ji(ne, "include", e.include);
        prefs_set_notes_export(&e);
    }
}

void prefs_save(cJSON *root)
{
    cJSON *t = cJSON_AddObjectToObject(root, "theme");
    cJSON_AddStringToObject(t, "mode", theme_names[s_theme]);
    cJSON_AddNumberToObject(t, "bg", s_bg);
    cJSON_AddNumberToObject(t, "fg", s_fg);
    if (s_invert_pics)
        cJSON_AddNumberToObject(t, "invert_pictures", 1);
    cJSON_AddStringToObject(root, "reading_mode", mode_names[s_mode]);
    cJSON *r = cJSON_AddObjectToObject(root, "reading");
    cJSON_AddNumberToObject(r, "title", s_reading.title);
    cJSON_AddNumberToObject(r, "body", s_reading.body);
    cJSON_AddNumberToObject(r, "list_title", s_reading.list_title);
    cJSON_AddNumberToObject(r, "summary", s_reading.summary);
    cJSON_AddNumberToObject(r, "meta", s_reading.meta);
    cJSON_AddNumberToObject(r, "ui", s_reading.ui);
    cJSON_AddNumberToObject(r, "line", s_reading.line);
    cJSON_AddNumberToObject(r, "para", s_reading.para);
    cJSON_AddNumberToObject(r, "margin", s_reading.margin);
    cJSON_AddNumberToObject(r, "align", s_reading.align);
    cJSON_AddNumberToObject(r, "letter", s_reading.letter);
    cJSON_AddNumberToObject(r, "word", s_reading.word);
    cJSON_AddNumberToObject(r, "bold", s_reading.bold);
    cJSON_AddNumberToObject(root, "zen", s_zen);
    if (s_tips)
        cJSON_AddNumberToObject(root, "tips", s_tips);
    cJSON_AddStringToObject(root, "notes_view", s_notes_view == NOTES_ALL ? "all" : "article");
    cJSON *ne = cJSON_AddObjectToObject(root, "notes_export");
    cJSON_AddNumberToObject(ne, "format", s_nexp.format);
    cJSON_AddNumberToObject(ne, "group", s_nexp.group);
    cJSON_AddNumberToObject(ne, "newest", s_nexp.newest);
    cJSON_AddNumberToObject(ne, "include", s_nexp.include);
}

theme_mode_t prefs_theme_mode(void) { return s_theme; }
void prefs_set_theme_mode(theme_mode_t m) { s_theme = m <= THEME_CUSTOM ? m : THEME_DEVICE; }
int prefs_custom_bg(void) { return s_bg; }
int prefs_custom_fg(void) { return s_fg; }
int prefs_colors_readable(int bg, int fg) { return abs(bg - fg) >= 120; }
int prefs_set_custom_colors(int bg, int fg)
{
    if (!prefs_colors_readable(bg, fg))
        return -1;
    s_bg = clampi(bg, 0, 255);
    s_fg = clampi(fg, 0, 255);
    return 0;
}
int prefs_invert_pictures(void) { return s_invert_pics; }
void prefs_set_invert_pictures(int on) { s_invert_pics = on ? 1 : 0; }

const reading_prefs_t *prefs_reading(void) { return &s_reading; }
const reading_prefs_t *prefs_reading_defaults(void) { return &presets[RM_STANDARD]; }
void prefs_set_reading(const reading_prefs_t *r)
{
    reading_prefs_t v = *r;
    sanitize(&v);
    s_reading = v;
    s_mode = match_mode(&v);
}
reading_mode_t prefs_reading_mode(void) { return s_mode; }
void prefs_set_reading_mode(reading_mode_t m)
{
    if (m >= RM_CUSTOM)
        return;
    s_reading = presets[m];
    s_mode = m;
}
const reading_prefs_t *prefs_mode_preset(reading_mode_t m) { return m < RM_CUSTOM ? &presets[m] : NULL; }

int prefs_zen(void) { return s_zen; }
void prefs_set_zen(int on) { s_zen = on ? 1 : 0; }
int prefs_tip_seen(int bit) { return (s_tips & bit) != 0; }
void prefs_set_tip_seen(int bit) { s_tips |= bit; }
void prefs_set_tips(int bits) { s_tips = bits; }
notes_view_t prefs_notes_view(void) { return s_notes_view; }
void prefs_set_notes_view(notes_view_t v) { s_notes_view = v == NOTES_ALL ? NOTES_ALL : NOTES_BY_ARTICLE; }
const notes_export_prefs_t *prefs_notes_export(void) { return &s_nexp; }
void prefs_set_notes_export(const notes_export_prefs_t *e)
{
    s_nexp.format = clampi(e->format, 0, NEXP_FORMATS - 1);
    s_nexp.group = clampi(e->group, 0, NGROUP_COUNT - 1);
    s_nexp.newest = e->newest ? 1 : 0;
    s_nexp.include = e->include & (NINC_NOTES | NINC_QUOTES | NINC_DATES | NINC_SOURCE);
    if (!(s_nexp.include & (NINC_NOTES | NINC_QUOTES)))
        s_nexp.include |= NINC_QUOTES; /* something to export */
}
