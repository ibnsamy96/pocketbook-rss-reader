/* The app's name on the Applications screen: merging its lines into a
 * reader's language file (src/applabel.c). */
#include "applabel.h"
#include "check.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const applabel_entry_t E[] = {{"Rssreader", "Al-Saheefa"}, {"rssreader", "Al-Saheefa"}};

#define ENTRIES "@Rssreader=Al-Saheefa\n@rssreader=Al-Saheefa\n"

static void check_merge(const char *old, const char *first, const char *want)
{
    char *got = applabel_merge(old, first, E, 2);
    if (!want)
        CHECK(got == NULL);
    else
        CHECK_STR(got, want);
    free(got);
}

static void test_merge(void)
{
    /* No file: made only when the language's name is known. */
    check_merge(NULL, NULL, NULL);
    check_merge("", NULL, NULL);
    check_merge(NULL, "English", "English\n" ENTRIES);
    check_merge(" \n", "English", "English\n" ENTRIES);
    /* Before the first section; everything else kept. */
    check_merge("English\n@Koreader=KOReader\n[menu]\n@Rssreader=Old\nx=y\n", NULL,
                "English\n@Koreader=KOReader\n" ENTRIES "[menu]\n@Rssreader=Old\nx=y\n");
    /* Already there: no change. */
    check_merge("English\n" ENTRIES "@Other=Thing\n", NULL, NULL);
    /* An old label is replaced in place, the missing one added at the end. */
    check_merge("English\n@Rssreader=RSS Reader\n@Other=Thing\n", NULL,
                "English\n@Rssreader=Al-Saheefa\n@Other=Thing\n@rssreader=Al-Saheefa\n");
    /* Windows line endings are kept. */
    check_merge("English\r\n@Other=Thing\r\n", NULL,
                "English\r\n@Other=Thing\r\n@Rssreader=Al-Saheefa\r\n@rssreader=Al-Saheefa\r\n");
    /* The last line without an ending gets one. */
    check_merge("English\n@Other=Thing", NULL, "English\n@Other=Thing\n" ENTRIES);
    check_merge("English\n@rssreader=Al-Saheefa\n@Rssreader=Al-Saheefa", NULL,
                "English\n@rssreader=Al-Saheefa\n@Rssreader=Al-Saheefa\n");
    /* The first line is the language's name, never an entry. */
    check_merge("@Rssreader=Al-Saheefa\n", NULL, "@Rssreader=Al-Saheefa\n" ENTRIES);
    /* A key that only starts like the app's is someone else's. */
    check_merge("English\n@Rssreader2=X\n", NULL, "English\n@Rssreader2=X\n" ENTRIES);
}

static void test_update(void)
{
    char dir[] = "/tmp/pbrss-applabel-XXXXXX";
    if (!mkdtemp(dir)) {
        CHECK(0);
        return;
    }
    char sys[1100], user[1100], path[1200];
    snprintf(sys, sizeof(sys), "%s/ebrmain-language", dir);
    snprintf(user, sizeof(user), "%s/system/language", dir);
    mkdir(sys, 0755);
    const char *dirs[] = {"/nonexistent", sys};
    snprintf(path, sizeof(path), "%s/en.txt", sys);
    const char *en = "English\r\n@Library=Library\r\n";
    CHECK(file_write(path, en, strlen(en)) == 0);
    snprintf(path, sizeof(path), "%s/ar.txt", sys);
    const char *ar = "\xD8\xA7\xD9\x84\xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A\xD8\xA9\n@Library=x\n";
    CHECK(file_write(path, ar, strlen(ar)) == 0);

    /* A new file: the firmware's first line, then the app's lines. */
    CHECK(applabel_update("en", user, dirs, 2) == APPLABEL_WRITTEN);
    snprintf(path, sizeof(path), "%s/en.txt", user);
    size_t len = 0;
    char *s = file_read(path, &len);
    CHECK(s && !strncmp(s, "English\n@Rssreader=Al-Saheefa\n", 30));
    CHECK(s && strstr(s, "@rssreader-debug=Al-Saheefa debug\n"));
    CHECK(s && !strstr(s, "@Library")); /* the firmware's own entries are not copied */
    free(s);
    CHECK(applabel_update("en", user, dirs, 2) == APPLABEL_UNCHANGED);
    /* Arabic names for an Arabic reader. */
    CHECK(applabel_update("ar", user, dirs, 2) == APPLABEL_WRITTEN);
    snprintf(path, sizeof(path), "%s/ar.txt", user);
    s = file_read(path, &len);
    CHECK(s && strstr(s, "@Rssreader=\xD8\xA7\xD9\x84\xD8\xB5\xD8\xAD\xD9\x8A\xD9\x81\xD8\xA9\n"));
    free(s);
    /* No firmware file to take the name from: nothing is made. */
    CHECK(applabel_update("de", user, dirs, 2) == APPLABEL_NO_STOCK);
    snprintf(path, sizeof(path), "%s/de.txt", user);
    CHECK(!file_exists(path));
    /* A file that is not plain text is left alone. */
    snprintf(path, sizeof(path), "%s/fr.txt", user);
    CHECK(file_write(path, "Fran\xC3\xA7" "ais\n\0@x=y\n", 16) == 0);
    CHECK(applabel_update("fr", user, dirs, 2) == APPLABEL_NOT_TEXT);
    s = file_read(path, &len);
    CHECK(s && len == 16);
    free(s);
    /* Only language codes. */
    CHECK(applabel_update("../../x", user, dirs, 2) == APPLABEL_BAD_LANG);
    CHECK(applabel_update("", user, dirs, 2) == APPLABEL_BAD_LANG);
    CHECK(applabel_update(NULL, user, dirs, 2) == APPLABEL_BAD_LANG);
    /* No temp file left behind. */
    snprintf(path, sizeof(path), "%s/en.txt.tmp", user);
    CHECK(!file_exists(path));

    char cmd[1300];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    CHECK(system(cmd) == 0);
}

int main(void)
{
    test_merge();
    test_update();
    CHECK_DONE();
}
