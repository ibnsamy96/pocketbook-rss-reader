#include "whatsnew.h"

#include "update.h"

#include <stdio.h>
#include <string.h>

/* Add the new version at the top before each release (English and Arabic,
 * short lines written for the reader's owner). scripts/release.sh checks
 * that the version being released is here. */
const whatsnew_t whatsnew_table[] = {
    {"1.1.0",
     "• A short guide on first start. See it again in Settings → How to use.\n"
     "• This screen: what's new after each update.\n"
     "• Downloaded articles no longer appear in the reader's Library. Settings → Device Library "
     "shows them there again.",
     "• دليل قصير عند أول تشغيل. يمكنك رؤيته مرة أخرى من الإعدادات ← طريقة الاستخدام.\n"
     "• هذه الشاشة: ما الجديد بعد كل تحديث.\n"
     "• لم تعد المقالات المنزّلة تظهر في مكتبة الجهاز. يمكنك إظهارها من الإعدادات ← مكتبة الجهاز."},
};
const int whatsnew_count = sizeof(whatsnew_table) / sizeof(whatsnew_table[0]);

int whatsnew_collect(const char *since, const char *current, int arabic, const char *version_fmt, char *out,
                     size_t n)
{
    if (!n)
        return 0;
    out[0] = 0;
    int idx[64], k = 0;
    for (int i = 0; i < whatsnew_count && k < 64; i++) {
        const char *v = whatsnew_table[i].version;
        if (since && *since && version_valid(since) && version_cmp(v, since) <= 0)
            continue;
        if (current && version_valid(current) && version_cmp(v, current) > 0)
            continue;
        idx[k++] = i;
    }
    size_t len = 0;
    for (int j = 0; j < k; j++) {
        const whatsnew_t *w = &whatsnew_table[idx[j]];
        int r;
        if (k > 1) {
            char head[96];
            snprintf(head, sizeof(head), version_fmt ? version_fmt : "%s", w->version);
            r = snprintf(out + len, n - len, "%s%s\n%s", j ? "\n\n" : "", head, arabic ? w->ar : w->en);
        } else {
            r = snprintf(out + len, n - len, "%s", arabic ? w->ar : w->en);
        }
        if (r < 0 || (size_t)r >= n - len) {
            out[n - 1] = 0;
            break;
        }
        len += (size_t)r;
    }
    return k;
}
