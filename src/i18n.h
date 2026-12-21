/* i18n: every user-visible string lives in i18n.c, one table per language. */
#ifndef I18N_H
#define I18N_H

typedef enum { LANG_EN = 0, LANG_AR = 1, LANG_COUNT } lang_t;

typedef enum {
    S_APP_TITLE,
    S_REFRESH,
    S_ADD_SOURCE,
    S_IMPORT,
    S_SETTINGS,
    S_SOURCES,
    S_BACK,
    S_EXIT,
    S_ADD,
    S_CANCEL,
    S_DELETE,
    S_OK,
    S_EMPTY_LIST,
    S_NO_SOURCES,
    S_SOURCE_NAME,
    S_FEED_URL,
    S_IMPORT_TITLE,
    S_IMPORT_HINT,
    S_JSON_URL,
    S_DELETE_SOURCE_Q,
    S_LANGUAGE,
    S_LANG_NAME_EN,
    S_LANG_NAME_AR,
    S_IMPORT_URL,
    S_NOT_SET,
    S_STOP_SYNC,
    S_REFRESHING,
    S_CONNECTING,
    S_IMPORTING,
    S_NO_CONNECTION,
    S_NEW_ARTICLES,
    S_FAILED_SOURCES,
    S_IMPORTED_COUNT,
    S_IMPORT_FAILED,
    S_INVALID_URL,
    S_SOURCE_EXISTS,
    S_SOURCE_ADDED,
    S_IMPORTED_TAG,
    S_ARTICLES_COUNT,
    S_NO_TEXT,
    S_ABOUT,
    S_TAP_TO_EDIT,
    S_TAP_REFRESH,
    S_SOURCES_N,
    S_PAGE_OF,
    S_COUNT
} str_id;

void i18n_set_lang(lang_t lang);
lang_t i18n_lang(void);
/* 1 when the interface is right-to-left (Arabic). */
int i18n_rtl(void);
const char *tr(str_id id);
/* Localized short month name, month 0..11. */
const char *tr_month(int month);
/* Language code stored in settings ("en" / "ar") and back. */
const char *i18n_code(lang_t lang);
lang_t i18n_from_code(const char *code);

#endif
