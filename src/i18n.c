#include "i18n.h"

#include <string.h>

/* Format strings use printf conventions; keep the same %-specifiers in
 * every language. Arabic avoids plural forms by using "label: N". */

static const char *const strings_en[S_COUNT] = {
    [S_APP_TITLE] = "News",
    [S_REFRESH] = "Refresh",
    [S_ADD_SOURCE] = "Add source",
    [S_IMPORT] = "Import",
    [S_SETTINGS] = "Settings",
    [S_SOURCES] = "Sources",
    [S_BACK] = "Back",
    [S_EXIT] = "Exit",
    [S_ADD] = "Add",
    [S_CANCEL] = "Cancel",
    [S_DELETE] = "Delete",
    [S_OK] = "OK",
    [S_EMPTY_LIST] = "No articles yet.\nAdd a source or import a list, then tap Refresh.",
    [S_NO_SOURCES] = "No sources yet.",
    [S_SOURCE_NAME] = "Name",
    [S_FEED_URL] = "Feed URL",
    [S_IMPORT_TITLE] = "Import sources from URL",
    [S_IMPORT_HINT] = "Link to a JSON file with your sources. It is checked again on every refresh, "
                      "so editing the file online updates your sources.",
    [S_JSON_URL] = "JSON file URL",
    [S_DELETE_SOURCE_Q] = "Delete this source and its articles?",
    [S_LANGUAGE] = "Interface language",
    [S_LANG_NAME_EN] = "English",
    [S_LANG_NAME_AR] = "العربية",
    [S_IMPORT_URL] = "Sources file",
    [S_NOT_SET] = "Not set",
    [S_STOP_SYNC] = "Stop syncing",
    [S_REFRESHING] = "Refreshing",
    [S_CONNECTING] = "Connecting to Wi-Fi…",
    [S_IMPORTING] = "Updating sources list…",
    [S_NO_CONNECTION] = "No internet connection. Check Wi-Fi and try again.",
    [S_NEW_ARTICLES] = "New articles: %d",
    [S_FAILED_SOURCES] = "Sources that failed: %d",
    [S_IMPORTED_COUNT] = "Sources in file: %d",
    [S_IMPORT_FAILED] = "Could not load the sources file.",
    [S_INVALID_URL] = "Please enter a valid http:// or https:// link.",
    [S_SOURCE_EXISTS] = "This source already exists.",
    [S_SOURCE_ADDED] = "Source added. Tap Refresh to load it.",
    [S_IMPORTED_TAG] = "From sources file",
    [S_ARTICLES_COUNT] = "Articles: %d",
    [S_NO_TEXT] = "The full text of this article is not available.",
    [S_ABOUT] = "RSS Reader 1.0",
    [S_TAP_TO_EDIT] = "Tap to edit",
    [S_TAP_REFRESH] = "Tap Refresh to load the articles.",
    [S_SOURCES_N] = "Sources (%d)",
    [S_PAGE_OF] = "%d / %d",
};

static const char *const strings_ar[S_COUNT] = {
    [S_APP_TITLE] = "الأخبار",
    [S_REFRESH] = "تحديث",
    [S_ADD_SOURCE] = "إضافة مصدر",
    [S_IMPORT] = "استيراد",
    [S_SETTINGS] = "الإعدادات",
    [S_SOURCES] = "المصادر",
    [S_BACK] = "رجوع",
    [S_EXIT] = "خروج",
    [S_ADD] = "إضافة",
    [S_CANCEL] = "إلغاء",
    [S_DELETE] = "حذف",
    [S_OK] = "حسناً",
    [S_EMPTY_LIST] = "لا توجد مقالات بعد.\nأضف مصدراً أو استورد قائمة مصادر، ثم اضغط تحديث.",
    [S_NO_SOURCES] = "لا توجد مصادر بعد.",
    [S_SOURCE_NAME] = "الاسم",
    [S_FEED_URL] = "رابط الخلاصة",
    [S_IMPORT_TITLE] = "استيراد المصادر من رابط",
    [S_IMPORT_HINT] = "رابط ملف JSON يحتوي على مصادرك. يُفحص الملف مع كل تحديث، "
                      "فأي تعديل عليه يحدّث مصادرك تلقائياً.",
    [S_JSON_URL] = "رابط ملف JSON",
    [S_DELETE_SOURCE_Q] = "حذف هذا المصدر ومقالاته؟",
    [S_LANGUAGE] = "لغة الواجهة",
    [S_LANG_NAME_EN] = "English",
    [S_LANG_NAME_AR] = "العربية",
    [S_IMPORT_URL] = "ملف المصادر",
    [S_NOT_SET] = "غير محدد",
    [S_STOP_SYNC] = "إيقاف المزامنة",
    [S_REFRESHING] = "جارٍ التحديث",
    [S_CONNECTING] = "جارٍ الاتصال بشبكة Wi-Fi…",
    [S_IMPORTING] = "جارٍ تحديث قائمة المصادر…",
    [S_NO_CONNECTION] = "لا يوجد اتصال بالإنترنت. تحقق من شبكة Wi-Fi وحاول مرة أخرى.",
    [S_NEW_ARTICLES] = "مقالات جديدة: %d",
    [S_FAILED_SOURCES] = "مصادر تعذّر تحديثها: %d",
    [S_IMPORTED_COUNT] = "المصادر في الملف: %d",
    [S_IMPORT_FAILED] = "تعذّر تحميل ملف المصادر.",
    [S_INVALID_URL] = "يرجى إدخال رابط صحيح يبدأ بـ http:// أو https://",
    [S_SOURCE_EXISTS] = "هذا المصدر موجود بالفعل.",
    [S_SOURCE_ADDED] = "تمت إضافة المصدر. اضغط تحديث لتحميله.",
    [S_IMPORTED_TAG] = "من ملف المصادر",
    [S_ARTICLES_COUNT] = "المقالات: %d",
    [S_NO_TEXT] = "النص الكامل لهذا المقال غير متاح.",
    [S_ABOUT] = "قارئ RSS 1.0",
    [S_TAP_TO_EDIT] = "اضغط للتعديل",
    [S_TAP_REFRESH] = "اضغط تحديث لتحميل المقالات.",
    [S_SOURCES_N] = "المصادر (%d)",
    [S_PAGE_OF] = "%d / %d",
};

static const char *const months_en[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static const char *const months_ar[12] = {"يناير", "فبراير", "مارس", "أبريل", "مايو", "يونيو",
                                          "يوليو", "أغسطس", "سبتمبر", "أكتوبر", "نوفمبر", "ديسمبر"};

static lang_t cur = LANG_EN;

void i18n_set_lang(lang_t lang) { cur = (lang == LANG_AR) ? LANG_AR : LANG_EN; }
lang_t i18n_lang(void) { return cur; }
int i18n_rtl(void) { return cur == LANG_AR; }

const char *tr(str_id id)
{
    if (id < 0 || id >= S_COUNT)
        return "";
    const char *s = (cur == LANG_AR ? strings_ar : strings_en)[id];
    if (!s)
        s = strings_en[id];
    return s ? s : "";
}

const char *tr_month(int m)
{
    if (m < 0 || m > 11)
        return "";
    return cur == LANG_AR ? months_ar[m] : months_en[m];
}

const char *i18n_code(lang_t lang) { return lang == LANG_AR ? "ar" : "en"; }

lang_t i18n_from_code(const char *code)
{
    return code && strcmp(code, "ar") == 0 ? LANG_AR : LANG_EN;
}
