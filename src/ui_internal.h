/* Internal interface shared by the ui_*.c screens. */
#ifndef UI_INTERNAL_H
#define UI_INTERNAL_H

#include "gfx.h"
#include "i18n.h"
#include "text.h"
#include "ui.h"
#include "update.h"
#include "sync.h"

#include <stdint.h>

typedef enum {
    SCR_LIST = 0,
    SCR_ARTICLE,
    SCR_SOURCES,  /* manage sources: list with checkboxes */
    SCR_SETTINGS,
    SCR_EDIT,     /* source details: add, edit, delete */
    SCR_ADD_SOURCES,
    SCR_FILES,    /* pick a sources file on the reader */
    SCR_FONTS,
    SCR_FONT_HELP,
    SCR_SEARCH,
    SCR_SHARE,
    SCR_EXPORT,   /* PDF export: template, colors, font, preview */
    SCR_REPORT,   /* debug report saved (rssreader-debug.app) */
    SCR_KEYWORDS, /* suggested articles: words and how suggestions show */
    SCR_HEADLINES, /* Check feeds: pick the headlines to download */
    SCR_SECTION,   /* a simple Settings section: language, sources, library, about */
    SCR_DISPLAY,   /* Settings > Appearance: colors and reading modes */
    SCR_READING,   /* Settings > Reading: font, sizes, spacing, preview */
    SCR_STATS,     /* Statistics: overview, time, sources, habits */
    SCR_QR,        /* text as a QR code */
    SCR_NOTE,      /* one highlight and its note */
    SCR_NOTES,     /* all highlights and notes */
    SCR_NOTES_EXPORT, /* export notes: file type, grouping, contents, PDF look */
    SCR_TAGS,         /* every tag */
    SCR_TAG_ARTICLES, /* one tag's articles */
    SCR_TAG_EDIT,     /* a tag's name and color */
    SCR_TAG_PICK,     /* tags of articles, or a source's tag */
    SCR_LICENSES,     /* About > Licenses: the list */
    SCR_LICENSE,      /* one license text, in pages */
    SCR_STORY,        /* About > What is Al-Saheefa?, in pages */
    SCR_PDF_PAGE,     /* PDF export: header, footer and highlights */
    SCR_BOOK,         /* select mode: the chosen articles as a PDF book */
    SCR_COUNT
} screen_id;

typedef enum {
    ACT_NONE = 0,
    ACT_BACK,
    ACT_REFRESH,
    ACT_ADD_SOURCE,
    ACT_IMPORT,
    ACT_SETTINGS,
    ACT_SOURCES,
    ACT_PAGE_PREV,
    ACT_PAGE_NEXT,
    ACT_OPEN_ARTICLE,
    ACT_DELETE_SOURCE,
    ACT_LANG,
    ACT_EDIT_FIELD,
    ACT_FORM_OK,
    ACT_DIALOG_OK,
    ACT_DIALOG_CANCEL,
    ACT_DIALOG_ALT, /* the middle button of ui_choice3 */
    ACT_TOGGLE,          /* param: source index */
    ACT_SELECT_ALL,
    ACT_DELETE_SELECTED,
    ACT_EXPORT,
    ACT_OPEN_SOURCE,     /* param: source index */
    ACT_CHOOSE_FILE,
    ACT_CHOOSE_OPML,
    ACT_PICK_FILE,       /* param: file index */
    ACT_FONTS,
    ACT_CHECK_UPDATES,
    ACT_LIBRARY_TOGGLE,
    ACT_HOW_TO_USE,
    ACT_GUIDE_NEXT,
    ACT_GUIDE_SKIP,
    ACT_REPORT_CLOSE,
    ACT_DELETE_MODE,
    ACT_SOURCE_SWITCH,
    ACT_KEYWORDS,
    ACT_KEYWORD_ADD,
    ACT_KEYWORD_REMOVE,
    ACT_SUGGEST_MODE,
    ACT_SHOW_HEADLINES,
    ACT_STAR,
    ACT_UNSTAR,
    ACT_ZEN,
    ACT_FILTER_STAR,  /* param: FILTER_STAR_* */
    ACT_SECTION,      /* param: settings_section_t */
    ACT_GOTO,         /* param: screen_id */
    ACT_HL_EXCLUDED,  /* headlines: show or hide the excluded ones */
    ACT_STATS,        /* opens the statistics */
    ACT_SEL_HIGHLIGHT, /* the selection bar */
    ACT_SEL_NOTE,
    ACT_SEL_QR,
    ACT_SEL_CANCEL,
    ACT_NOTE_OPEN,    /* param: note index */
    ACT_NOTES_ARTICLE, /* the notes of the article shown */
    ACT_NOTES,        /* opens the notes view */
    ACT_NOTE_GO,      /* the note card */
    ACT_NOTE_EDIT,
    ACT_NOTE_QR,
    ACT_NOTE_DELETE,
    ACT_NOTE_DOWNLOAD, /* the note card of a deleted article */
    ACT_NOTE_LINK_QR,
    ACT_NOTES_VIEW,   /* the notes view; param: notes_view_t */
    ACT_NOTES_SEARCH,
    ACT_NOTES_CLEAR,
    ACT_NOTES_FILTER,
    ACT_NOTES_EXPORT,
    ACT_NOTES_DELETE,
    ACT_NF_TYPE,      /* notes filter panel */
    ACT_NF_ART,
    ACT_NF_DATE,
    ACT_NF_SRC,
    ACT_NF_RESET,
    ACT_NF_APPLY,
    ACT_NX_FORMAT,    /* notes export */
    ACT_NX_GROUP,
    ACT_NX_ORDER,
    ACT_NX_INCLUDE,
    ACT_NX_TEMPLATE,
    ACT_NX_THEME,
    ACT_NX_FONT,
    ACT_NX_SAVE,
    ACT_STATS_TAB,    /* param: tab */
    ACT_EXCLUDED,     /* opens the excluded words */
    ACT_THEME,        /* param: theme_mode_t */
    ACT_CUSTOM_BG,    /* param: color index */
    ACT_CUSTOM_FG,
    ACT_INVERT_PICS,
    ACT_READING_MODE, /* param: reading_mode_t */
    ACT_READ_DEC,     /* param: reading field */
    ACT_READ_INC,
    ACT_READ_ALIGN,   /* param: text_align_pref_t */
    ACT_READ_TAB,
    ACT_READ_RESET,
    ACT_HL_TOGGLE,
    ACT_HL_SOURCE,
    ACT_HL_ALL,
    ACT_HL_DOWNLOAD,
    ACT_HL_DOWNLOAD_ALL,
    ACT_HL_SEARCH,
    ACT_HL_SEARCH_CLEAR,
    ACT_FILTERS,
    ACT_FILTER_CLEAR,
    ACT_FILTER_READ,
    ACT_FILTER_ALL_SRC,
    ACT_FILTER_SRC,
    ACT_FILTER_RESET,
    ACT_FILTER_APPLY,
    ACT_DELETE_KEEP,
    ACT_PICK_FONT,       /* param: font family index */
    ACT_RESCAN_FONTS,
    ACT_FONT_HELP,
    ACT_SEARCH,
    ACT_SHARE,
    ACT_REFRESH_CANCEL,
    ACT_UPDATE_CANCEL, /* the update progress box */
    ACT_REFRESH_CLOSE,
    ACT_SELECT_MODE,
    ACT_SELECT_DONE,
    ACT_MARK_READ,
    ACT_MARK_UNREAD,
    ACT_TOGGLE_READ,     /* article screen header */
    ACT_FINISH_READ,     /* end-of-article box */
    ACT_OPEN_EXPORT,
    ACT_PDF_TEMPLATE,    /* param: template */
    ACT_PDF_THEME,       /* param: theme */
    ACT_PDF_FONT,
    ACT_PDF_EXPORT,
    ACT_PDF_PAGE,        /* opens Header, footer and highlights */
    ACT_PDF_HEAD,        /* param: a PDF_HEAD_* bit, turned on or off */
    ACT_PDF_FOOT,        /* param: a PDF_FOOT_* bit */
    ACT_PDF_HL,          /* param: PDF_HL_* */
    ACT_MAKE_BOOK,       /* select mode: the chosen articles as a book */
    ACT_BOOK_NAME,       /* the book's name: the keyboard */
    ACT_BOOK_SUGGEST,    /* param: a suggested name */
    ACT_BOOK_COVER,      /* param: COVER_* */
    ACT_BOOK_PAGES,      /* the article pages: the export screen's choices */
    ACT_BOOK_MAKE,
    ACT_TAGS,         /* opens the Tags page */
    ACT_TAG_OPEN,     /* param: tag id */
    ACT_TAG_EDIT,     /* param: tag id */
    ACT_TAG_NEW,
    ACT_TAG_NAME,
    ACT_TAG_COLOR,    /* param: tag_color_t */
    ACT_TAG_SAVE,
    ACT_TAG_DELETE,
    ACT_TAG_PICK,     /* param: tag id (0: no tag) */
    ACT_TAG_ARTICLE,  /* article page: its tags */
    ACT_TAG_SELECTED, /* select mode: tag the chosen articles */
    ACT_FILTER_TAG,   /* param: tag id, 0: no tag */
    ACT_LICENSES,     /* About: opens the licenses */
    ACT_LICENSE_OPEN, /* param: license index */
    ACT_STORY,        /* About: what the name means */
} action_t;

/* ---- layout: all sizes are for a 1072 px wide screen and scaled. */
int px(int v);
extern int ui_W, ui_H;

/* Mirrors a logical (left-to-right) x position for the Arabic layout. */
int mx(int x, int w);
/* Alignment of the interface's start and end sides. */
text_align_t align_start(void);
text_align_t align_end(void);

/* Font sizes (scaled). */
typedef struct {
    int header, title_list, meta, summary, button, body, article_title, small, label, field;
} font_sizes_t;
extern font_sizes_t FS;
/* Recomputes FS from the Reading preferences. */
void ui_apply_reading(void);
/* The background and text gray levels of the theme in use. */
void ui_theme_colors(int *bg, int *fg);
/* 1 when the background is darker than the text. */
int ui_dark(void);

/* ---- hit regions, rebuilt on every draw */
void hits_clear(void);
/* Registers a tap target in physical (already mirrored) coordinates. */
void hit_add(int x, int y, int w, int h, action_t action, int param);

/* ---- shared drawing */
/* Top bar with optional back button; returns its height. */
int draw_header(const char *title, int with_back, const char *end_text);
/* As a header title (without Back): the app's name in its own fonts. */
extern const char HEADER_BRAND[];
/* Same, with a button at the end side: an icon (icon_t, -1 for none) and an
 * optional label. The end text then sits just before it. */
typedef struct {
    int icon; /* icon_t, or -1 for none */
    const char *label;
    action_t action;
    int param;
} header_btn_t;
/* Header with up to a few icon buttons at the end side (btns[0] outermost). */
int draw_header_buttons(const char *title, int with_back, const char *end_text, const header_btn_t *btns, int nbtns);
/* A drawn "go on" chevron (points to the end side), at logical x lx. */
void draw_chevron_forward(int lx, int y, int size, uint8_t color);
int draw_header_button(const char *title, int with_back, const char *end_text, int icon, const char *btn_label,
                       action_t btn_action);
/* One article in the list style: thumbnail, title, source and date, summary.
 * Tapping it sends action with param. */
/* checkbox: -1 none, 0 unticked, 1 ticked (select mode). */
void draw_article_row(int idx, int y, int h, action_t action, int param, int checkbox);
/* How many article rows fit in list_h pixels. */
int article_rows_per_page(int list_h);
/* Bottom pager "‹ 2 / 7 ›" at y; arrows follow the reading direction. */
void draw_pager(int y, int h, int page, int pages);
typedef enum { BTN_OUTLINE, BTN_FILLED, BTN_PLAIN } btn_style_t;
/* Button in logical coordinates (mirrored inside). */
void draw_button(int lx, int y, int w, int h, const char *label, btn_style_t style, action_t action, int param);
/* Centred multi-line message in a box (used for empty states). */
void draw_centered_text(const char *text, int y, int h, int size, uint8_t color);
/* A row that opens something: an icon (icon_t, -1 none), a title, a gray
 * summary under it and a chevron at the end side; full width at y. */
void draw_nav_row(int y, int h, int icon, const char *title, const char *summary, action_t action, int param);
/* A box that opens another page (logical x lx): its name, what is chosen (a
 * few lines, in gray) and a chevron at the end side. */
void draw_link_tile(int lx, int y, int w, int h, const char *name, const char *value, action_t act);
/* The height of a tile with a one-line name and one line of value. */
int tile_height_1(void);
/* A row of n buttons across the screen, names[cur] filled; tapping one sends
 * act with its number. Returns its height. */
int draw_segmented(int y, const str_id *names, int n, int cur, action_t act);
/* A labelled checkbox row (logical margins m); returns its height. */
int draw_check_row(int y, const char *label, int checked, action_t action, int param);
/* Square checkbox at physical x, y with side s. */
void draw_checkbox(int x, int y, int s, int checked);
/* An On/Off switch at screen position x (already mirrored by the caller). */
void draw_switch(int x, int y, int w, int h, int on);
/* Draws a grayscale image with clipping. */
void draw_gray(int x, int y, int w, int h, const uint8_t *px_data);
struct tag_s;
/* A tag color: its gray pattern (true tones in every theme) inside a thin
 * frame, and the real color on color screens. Physical coordinates. */
void tag_swatch(int x, int y, int w, int h, int color);
/* A tag chip at logical x (mirrored in Arabic): swatch and name in a frame,
 * at most max_w wide. Returns its width. tag NULL: text only (e.g. "+ Tag"). */
int tag_chip(int lx, int y, int h, const struct tag_s *tag, const char *text, int size, int max_w);
/* Width tag_chip would use. */
int tag_chip_width(int h, const struct tag_s *tag, const char *text, int size, int max_w);
/* "21 Dec 2026, 14:30" in the interface language. */
void format_date(int64_t t, char *buf, int n);
/* "Source · date" for an article whose text is rtl or not. The date (in the
 * interface language) is embedded so it never splits inside the other
 * direction. */
/* "source · date · extra": extra (may be NULL) is in the interface language. */
void format_meta(const char *source, int64_t t, int rtl, const char *extra, char *buf, int n);
/* "4 min" and "850 words", with the Arabic number forms. */
void format_minutes(int minutes, char *buf, int n);
void format_words(int words, char *buf, int n);

/* ---- navigation */
void ui_goto(screen_id s);
void ui_go_back(void);
void ui_go_home(void);
int list_selecting(void);
/* Manage sources in delete mode (checkboxes shown); cancel leaves it. */
int sources_deleting(void);
void sources_delete_cancel(void);
void list_select_cancel(void);
/* Goes back n screens with a single redraw. */
void ui_go_back_n(int n);
void ui_refresh_screen(int full);
screen_id ui_current(void);

/* ---- dialogs (drawn over the current screen) */
typedef void (*confirm_fn)(int yes, void *ud);
void ui_message(const char *text);
/* A message that calls fn(yes, ud) when it is closed (yes: OK 1, Back 0). */
void ui_message_then(const char *text, confirm_fn fn, void *ud);
void ui_confirm(const char *text, const char *yes_label, confirm_fn fn, void *ud);
/* Like ui_confirm, with its own label for the left (no) button. */
void ui_choice(const char *text, const char *no_label, const char *yes_label, confirm_fn fn, void *ud);
/* Two choices and Cancel: fn gets 2 for yes_label (the filled button), 1 for
 * alt_label, 0 for Cancel, Back or Menu. */
void ui_choice3(const char *text, const char *alt_label, const char *yes_label, confirm_fn fn, void *ud);
int ui_dialog_active(void);
/* Modal progress box, refreshed partially. */
void ui_progress(const char *title, const char *line, int done, int total);
/* The same, with a bold note under the bar (up to six lines; NULL for none). */
void ui_progress_note(const char *title, const char *line, const char *note, int done, int total);
void ui_progress_box(const char *title, const char *line, const char *note, int done, int total, const char *btn,
                     action_t action, int update);

/* ---- actions shared between screens */
void ui_do_refresh(void);
/* Asks OPML or JSON, then saves all sources to a file in the reader's main
 * folder and shows where. */
void ui_do_export(void);

/* ---- screens */
typedef struct {
    void (*enter)(void);                  /* called when the screen is opened */
    void (*draw)(void);                   /* draws everything and registers hits */
    void (*action)(action_t a, int param);
    void (*page)(int delta);              /* page turn: +1 next, -1 previous */
} screen_t;

typedef enum { SEC_LANGUAGE = 0, SEC_SOURCES, SEC_LIBRARY, SEC_ABOUT } settings_section_t;
void settings_open_section(settings_section_t s);
const char *settings_mode_name(int reading_mode);
const char *settings_font_name(void);
/* Opens the suggested (KW_SUGGEST) or excluded (KW_EXCLUDE) words page. */
void keywords_open(int kind);
extern const screen_t screen_section, screen_display, screen_reading, screen_stats;
void stats_open(void);
extern const screen_t screen_list, screen_article, screen_sources, screen_settings, screen_edit, screen_add_sources,
    screen_files, screen_fonts, screen_font_help, screen_search, screen_share, screen_export, screen_report, screen_keywords, screen_headlines;
extern const screen_t screen_licenses, screen_license, screen_story, screen_pdf_page, screen_book;
/* Licenses: how many there are, and the pages of the one shown (0 when its file is missing). */
int licenses_count(void);
int license_pages(void);
int story_pages(void);
/* A QR code of text, centred, with its top at y; returns its side, or -1. */
int draw_qr_code(const char *text, int y, int max_side);

/* Screen-specific entry points. */
void article_set_index(int index);
/* Saves the reading position and the time read; called when the article
 * screen is left or covered. */
void article_leave(void);
/* Text selection in the article (hold, drag, release). */
int article_hold(int x, int y);
void article_drag(int x, int y);
void article_release(int x, int y);
/* Redraws the screen, showing only rows [y0, y1) (fast: black and white). */
void ui_refresh_band(int y0, int y1, int fast);
void article_select_for_test(int c0, int c1);
int article_test_line(int k, int *x0, int *x1, int *y, int *h, int *rtl);
/* Shows text as a QR code (cut to what a code can hold). */
void qr_show(const char *text);
/* The same for an article's link: the screen says "link". */
void qr_show_link(const char *url);
/* The card of one highlight (by note id); from_article: opened from it. */
void note_open(const char *note_id, int from_article);
/* The notes view: all, or one article's. */
void notes_open(void);
/* ---- tags (ui_tags.c) */
extern const screen_t screen_tags, screen_tag_articles, screen_tag_edit, screen_tag_pick;
void tags_open(void);
const char *tag_color_name(int color);
/* The editor: id 0 makes a new tag. done (may be NULL) gets the id after Save. */
void tag_edit_open(int id, void (*done)(int id));
/* The picker for articles (by index), or a source's one tag (done gets the
 * tag chosen, 0 for none, after the picker closed). */
void tag_pick_articles(const int *idx, int n);
void tag_pick_source(int source, int current, void (*done)(int tag));
void notes_open_article(const char *article_id);
void notes_back(void);
void notes_search(const char *text);
/* Export screen for these notes (ids). */
void notes_export_open(const char (*ids)[17], int n);
int article_back(void);
void article_open_at(int index, int pos);
extern const screen_t screen_qr, screen_note, screen_notes, screen_notes_export;
int list_page_of(int article_index);
/* The store index of the first article on the current page, or -1. */
int list_first_visible(void);
/* The home header: title, count, Search, the filter button (filled when
 * filters are on) and a reset × next to it. */
void list_draw_header(void);
/* Applies the stored filters again (after they change). */
void list_filters_changed(void);

/* ---- filter panel (ui_filters.c): over the list, under its header */
void filters_open(void);
void filters_close(void);
int filters_active(void);
void filters_draw(void);
void filters_action(action_t a, int param);
/* Clears the stored filters and redraws the list. */
void filters_clear(void);
void list_reset(void);
/* Opens the source details screen; index -1 adds a new source. */
void source_edit_open(int index);
/* Opens the file picker for .json sources files (0) or OPML files (1). */
void files_open(int opml);
/* A headline row (headlines page, and the examples of the suggested-words
 * page) in the logical area lx..lx+w: checkbox, title (2 lines), "New" tag
 * and meta. A suggested one has a bar at the start edge, a star and a bold
 * title. action ACT_NONE: no tap area. */
void headline_row_draw(int lx, int w, int y, int h, const char *title, const char *meta, int checked, int suggested,
                       int excluded,
                       int is_new, action_t action, int param);
int headline_row_height(void);
/* Back on the headlines page: drops them (after a confirm if some are ticked). */
void headlines_back(void);
/* Searches the headlines as if typed on the keyboard (screenshot tool). */
void headlines_search(const char *text);
/* Adds a suggested word as if typed on the keyboard (screenshot tool). */
void keywords_add_word(const char *text);
/* Opens the keyboard for a search, then shows the results. */
void search_start(void);
/* Opens the share panel (QR code and link) of an article. */
void share_open(int article_index);
/* Opens the PDF export screen of an article. */
void export_open(int article_index);
/* The same screen for a book's article pages: no Export, Done instead. */
void export_open_for_book(int article_index);
/* Opens Make a book with these articles (store indexes, in order). */
void book_open(const int *articles, int n);
/* What the PDF's header and footer show and its highlights, in three lines
 * (the export screen's tile). */
void pdf_page_summary(char *buf, size_t n);
/* Opens the font list: for the app (0) or for PDF files (1). */
void fonts_open(int for_pdf);
/* Update dialogs (ui_settings.c), also used by the screenshot tool.
 * result is an update_result_t. */
void settings_update_checked(int result, const char *version, const char *notes);
void settings_update_installed(int result, const char *version);
/* Draws the update's progress: the update_install callback. */
/* The update runs in a background thread; its progress box (with Cancel)
 * stays over the screen until it ends. */
int settings_update_active(void);
void settings_update_draw(int update);
void settings_update_cancel(void);
/* ui_shots: shows the box in a given state without updating anything;
 * active 0 hides it again. */
void settings_update_stage(int active, update_phase_t phase, long done, long total, int file, int files,
                           int cancelling);

/* ---- guide overlay (ui_guide.c): drawn instead of the current screen. */
int guide_active(void);
void guide_draw(void);
void guide_action(action_t a);
/* Keys and swipes: forward or back a step, or back = close. */
void guide_key(int forward, int back);
void guide_close(void);
/* The first-start tour (also Settings → How to use). */
void guide_start_tour(void);
/* The "What's new" card for versions after since, up to current. Returns 0
 * if there is nothing to show. */
int guide_start_whatsnew(const char *since, const char *current);
/* Steps of the open guide, 0 if none (tests). */
int guide_steps(void);
/* The first tap area registered for a, while a screen draws. Returns 0 if found. */
int hit_rect(action_t a, int *x, int *y, int *w, int *h);

/* ---- refresh overlay (ui_refresh.c): drawn instead of the current screen
 * while a refresh runs and until it is closed. */
int refresh_overlay_active(void);
/* Starts the refresh in the background and shows the overlay. */
void refresh_overlay_start(void);
void refresh_overlay_draw(void);
void refresh_overlay_action(action_t a);
/* Back key: cancels a running refresh, or closes the finished overlay. */
void refresh_overlay_back(void);
/* Downloads the headlines picked on the headlines page, with the overlay. */
void refresh_overlay_start_download(void);
/* The headlines of the last check (the headlines page works on them). */
headlines_t *refresh_headlines(void);
void refresh_headlines_drop(void);
/* Test hooks: show the overlay for a status staged with sync_status_set:
 * as a check (download 0) or a download (1). */
void refresh_overlay_show(sync_status_t *staged, int download);
void refresh_overlay_hide(void);

#endif
