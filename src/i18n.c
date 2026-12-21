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
    [S_EMPTY_LIST] = "No articles yet.\nTap Refresh, or add sources in Manage.",
    [S_NO_SOURCES] = "No sources yet.",
    [S_SOURCE_NAME] = "Name",
    [S_FEED_URL] = "Feed URL",
    [S_IMPORT_TITLE] = "Import sources from URL",
    [S_IMPORT_HINT] = "A link to a JSON file with your sources: https://… online, or file:///mnt/ext1/… on "
                      "this reader. It is read again on every refresh, so editing the file updates your sources.",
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
    [S_SOURCES_N] = "Manage sources (%d)",
    [S_PAGE_OF] = "%d / %d",
    [S_MANAGE] = "Manage",
    [S_SELECT_ALL] = "Select all",
    [S_SELECTED_N] = "Selected: %d",
    [S_DELETE_N_Q] = "Delete the selected sources and their articles?\nSelected: %d",
    [S_SELECT_FIRST] = "Tick the sources you want to delete first.",
    [S_EXPORT] = "Export",
    [S_EXPORTED] = "Sources saved: %d\n%s",
    [S_EXPORT_FAILED] = "Could not save the file.",
    [S_SOURCE_DETAILS] = "Source",
    [S_SAVE] = "Save",
    [S_TYPE_MANUAL] = "Added by you",
    [S_SAVED_ARTICLES] = "Saved articles: %d",
    [S_LATEST] = "Latest article: %s",
    [S_DETACH_NOTE] = "Saving changes detaches this source from the sources file.",
    [S_SOURCE_SAVED] = "Changes saved.",
    [S_SYNC_TITLE] = "Sync with a sources file",
    [S_FROM_FILE_TITLE] = "Add from a file on this reader",
    [S_FROM_FILE_HINT] = "Adds the sources in a .json file once, for example a backup made with Export. Put the file in the main folder of the reader.",
    [S_CHOOSE_FILE] = "Choose file",
    [S_FILES_TITLE] = "Choose a file",
    [S_NO_FILES] = "No .json files found.\nCopy one to the main folder of the reader.",
    [S_ADDED_SKIPPED] = "Sources added: %d\nSkipped (duplicates or invalid): %d",
    [S_FILE_INVALID] = "This is not a valid sources file.",
    [S_INVALID_IMPORT_URL] = "Please enter an http://, https:// or file:// link.",
    [S_LINK] = "Link",
    [S_FONT] = "Font",
    [S_RESCAN_FONTS] = "Rescan fonts",
    [S_HOW_ADD_FONT] = "How to add a font",
    [S_ORIGIN_BUNDLED] = "Built into the app (default)",
    [S_ORIGIN_DEVICE] = "Font of the reader",
    [S_ORIGIN_ADDED] = "Added by you",
    [S_FONT_SAMPLE] = "Sample text 123 · نص تجريبي",
    [S_FONT_STEP1] = "1. Get a font file ending in .ttf or .otf, for example from fonts.google.com. For Arabic text, choose a font that supports Arabic.",
    [S_FONT_STEP2] = "2. Connect the reader to your computer with the USB cable, and choose the computer connection (PC link) on the reader.",
    [S_FONT_STEP3] = "3. Copy the font file into this folder (create it if it does not exist):",
    [S_FONT_STEP3_PC] = "On the computer, it is the folder system/fonts on the reader's drive.",
    [S_FONT_STEP4] = "4. Disconnect the cable, open the app, go to Settings > Font, and choose the font. If it is not listed, tap Rescan fonts.",
    [S_FONT_NOT_LOADED] = "This font could not be loaded. The current font is kept.",
    [S_FONTS_FOUND] = "Fonts: %d",
    [S_SEARCH] = "Search",
    [S_SEARCH_TITLE] = "Search articles",
    [S_RESULTS_N] = "Results: %d",
    [S_NO_RESULTS] = "No results for “%s”.\nTap the search box to try other words.",
    [S_SHARE] = "Share",
    [S_CLOSE] = "Close",
    [S_SCAN_HINT] = "Scan with your phone's camera to open the article.",
    [S_NO_LINK] = "This article has no link to share.",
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
    [S_EMPTY_LIST] = "لا توجد مقالات بعد.\nاضغط تحديث، أو أضف مصادر من إدارة.",
    [S_NO_SOURCES] = "لا توجد مصادر بعد.",
    [S_SOURCE_NAME] = "الاسم",
    [S_FEED_URL] = "رابط الخلاصة",
    [S_IMPORT_TITLE] = "استيراد المصادر من رابط",
    [S_IMPORT_HINT] = "رابط ملف JSON يحتوي على مصادرك: \xE2\x80\x8E" "https://…\xE2\x80\x8E" " على الإنترنت، أو \xE2\x80\x8E" "file:///mnt/ext1/…\xE2\x80\x8E" " "
                      "على هذا الجهاز. يُقرأ الملف مع كل تحديث، فأي تعديل عليه يحدّث مصادرك تلقائياً.",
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
    [S_SOURCES_N] = "إدارة المصادر (%d)",
    [S_PAGE_OF] = "%d / %d",
    [S_MANAGE] = "إدارة",
    [S_SELECT_ALL] = "تحديد الكل",
    [S_SELECTED_N] = "المحدد: %d",
    [S_DELETE_N_Q] = "حذف المصادر المحددة ومقالاتها؟\nالمحدد: %d",
    [S_SELECT_FIRST] = "حدّد المصادر التي تريد حذفها أولاً.",
    [S_EXPORT] = "تصدير",
    [S_EXPORTED] = "تم حفظ المصادر: %d\n%s",
    [S_EXPORT_FAILED] = "تعذّر حفظ الملف.",
    [S_SOURCE_DETAILS] = "المصدر",
    [S_SAVE] = "حفظ",
    [S_TYPE_MANUAL] = "أضفته بنفسك",
    [S_SAVED_ARTICLES] = "المقالات المحفوظة: %d",
    [S_LATEST] = "آخر مقال: %s",
    [S_DETACH_NOTE] = "حفظ التعديلات يفصل هذا المصدر عن ملف المصادر.",
    [S_SOURCE_SAVED] = "تم حفظ التعديلات.",
    [S_SYNC_TITLE] = "المزامنة مع ملف مصادر",
    [S_FROM_FILE_TITLE] = "الإضافة من ملف على الجهاز",
    [S_FROM_FILE_HINT] = "يضيف المصادر الموجودة في ملف \xE2\x80\x8E" ".json\xE2\x80\x8E" " مرة واحدة، مثل نسخة احتياطية صُنعت بزر التصدير. ضع الملف في المجلد الرئيسي للجهاز.",
    [S_CHOOSE_FILE] = "اختيار ملف",
    [S_FILES_TITLE] = "اختيار ملف",
    [S_NO_FILES] = "لم يُعثر على ملفات \xE2\x80\x8E" ".json\xE2\x80\x8E" "\nانسخ ملفاً إلى المجلد الرئيسي للجهاز.",
    [S_ADDED_SKIPPED] = "المصادر المضافة: %d\nالمتخطاة (مكررة أو غير صالحة): %d",
    [S_FILE_INVALID] = "هذا الملف ليس ملف مصادر صالحاً.",
    [S_INVALID_IMPORT_URL] = "يرجى إدخال رابط يبدأ بـ http://\xE2\x80\x8E" " أو https://\xE2\x80\x8E" " أو file://\xE2\x80\x8E" "",
    [S_LINK] = "الرابط",
    [S_FONT] = "الخط",
    [S_RESCAN_FONTS] = "إعادة البحث عن الخطوط",
    [S_HOW_ADD_FONT] = "كيف أضيف خطاً",
    [S_ORIGIN_BUNDLED] = "مدمج في التطبيق (الافتراضي)",
    [S_ORIGIN_DEVICE] = "من خطوط الجهاز",
    [S_ORIGIN_ADDED] = "أضفته بنفسك",
    [S_FONT_SAMPLE] = "نص تجريبي 123 · Sample text",
    [S_FONT_STEP1] = "١. احصل على ملف خط ينتهي بـ \xE2\x80\x8E" ".ttf\xE2\x80\x8E" " أو \xE2\x80\x8E" ".otf\xE2\x80\x8E" "، مثلاً من موقع \xE2\x80\x8E" "fonts.google.com\xE2\x80\x8E" ". للنصوص العربية اختر خطاً يدعم العربية.",
    [S_FONT_STEP2] = "٢. صِل الجهاز بالحاسوب بكابل USB، واختر على الجهاز وضع الاتصال بالحاسوب (PC link).",
    [S_FONT_STEP3] = "٣. انسخ ملف الخط إلى هذا المجلد (أنشئه إن لم يكن موجوداً):",
    [S_FONT_STEP3_PC] = "على الحاسوب هو المجلد \xE2\x80\x8E" "system/fonts\xE2\x80\x8E" " داخل وحدة تخزين الجهاز.",
    [S_FONT_STEP4] = "٤. افصل الكابل، وافتح التطبيق، ثم اذهب إلى الإعدادات > الخط واختر الخط. إن لم يظهر فاضغط «إعادة البحث عن الخطوط».",
    [S_FONT_NOT_LOADED] = "تعذّر تحميل هذا الخط. سيبقى الخط الحالي.",
    [S_FONTS_FOUND] = "الخطوط: %d",
    [S_SEARCH] = "بحث",
    [S_SEARCH_TITLE] = "البحث في المقالات",
    [S_RESULTS_N] = "النتائج: %d",
    [S_NO_RESULTS] = "لا توجد نتائج لـ «%s».\nاضغط مربع البحث لتجربة كلمات أخرى.",
    [S_SHARE] = "مشاركة",
    [S_CLOSE] = "إغلاق",
    [S_SCAN_HINT] = "امسح الرمز بكاميرا هاتفك لفتح المقال.",
    [S_NO_LINK] = "لا يوجد رابط لهذا المقال.",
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
