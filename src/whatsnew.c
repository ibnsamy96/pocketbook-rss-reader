#include "whatsnew.h"

#include "update.h"

#include <stdio.h>
#include <string.h>

/* Add the new version at the top before each release (English and Arabic,
 * short lines written for the reader's owner). scripts/release.sh checks
 * that the version being released is here. */
const whatsnew_t whatsnew_table[] = {
    {"2.3.0",
     "• Make a book: tick articles in Select (up to 100) and tap Book at the top. They become one PDF, "
     "saved in the Articles folder.\n"
     "• Give the book a name, or tap a suggestion, and choose one of six covers: Front page, Frame, Block, "
     "Minimal, Pattern or Picture. Article pages has the same choices as Export PDF.\n"
     "• The book has its cover, then Contents, where tapping a title opens its article. Each article starts "
     "on a new page, and the reader's own Contents list has every article.",
     "• إنشاء كتاب: اختر مقالات من «اختيار» (حتى 100 مقال) ثم اضغط «كتاب» في الأعلى، فتصير ملف PDF واحدًا "
     "يُحفظ في مجلد Articles.\n"
     "• سمِّ الكتاب أو اضغط اسمًا مقترحًا، واختر غلافًا من ستة: صفحة أولى، أو إطار، أو كتلة، أو بسيط، أو "
     "زخرفة، أو صورة. وفي «صفحات المقالات» الخيارات نفسها التي في «تصدير PDF».\n"
     "• يبدأ الكتاب بغلافه ثم «المحتويات»، والضغط على عنوان فيها يفتح مقاله. يبدأ كل مقال في صفحة جديدة، "
     "وتضم قائمة المحتويات في القارئ نفسه كل المقالات."},
    {"2.2.0",
     "• Article PDFs can have a header and a footer. In Export PDF → Header, footer and highlights, "
     "choose what they show: the title, the source and the date at the top from page 2; the page number, "
     "the app's name, the site's address and the export date at the bottom.\n"
     "• The PDF can show your highlights, marked in the text. With notes, the highlights that have a note "
     "are numbered in the margin, and the notes are listed after the article.\n"
     "• The preview shows any page: turn its pages with the arrows under it, the page keys or a swipe.",
     "• يمكن أن يكون لملفات PDF للمقالات ترويسة وتذييل. اختر ما يظهر فيهما من «تصدير PDF» ← «الترويسة "
     "والتذييل والتظليلات»: العنوان والمصدر والتاريخ في أعلى الصفحات بدءًا من الثانية، ورقم الصفحة واسم "
     "التطبيق وعنوان الموقع وتاريخ التصدير في أسفلها.\n"
     "• يمكن أن يُظهر ملف PDF تظليلاتك في النص. ومع الملاحظات، تُرقَّم التظليلات التي لها ملاحظة في "
     "الهامش، وتُجمع الملاحظات بعد المقال.\n"
     "• تعرض المعاينة أي صفحة: قلّب صفحاتها بالسهمين تحتها، أو بأزرار تقليب الصفحات، أو بالسحب."},
    {"2.1.0",
     "• Add sources has three ways: type a source, import a JSON file, or import an OPML file, the list "
     "other feed readers export. An OPML file's folders can become tags.\n"
     "• Export asks for the format: OPML, to use your sources in another feed reader, or JSON, a full "
     "backup with each source's tag and maximum.\n"
     "• Syncing with sources files is gone for now. The sources that came from a synced file stay, as "
     "your own.\n"
     "• The file list names each file's folder: Main folder, Download folder, the app's folder or SD card.",
     "• في «إضافة مصادر» ثلاث طرق: أن تكتب مصدرًا، أو تستورد ملف JSON، أو تستورد ملف OPML، وهو "
     "القائمة التي تصدّرها قارئات الخلاصات الأخرى. ويمكن أن تصبح مجلدات ملف OPML وسومًا.\n"
     "• يسألك التصدير عن الصيغة: OPML لاستخدام مصادرك في قارئ خلاصات آخر، أو JSON نسخةً احتياطية "
     "كاملة مع وسم كل مصدر وأقصى عدد لمقالاته.\n"
     "• أُزيلت المزامنة مع ملفات المصادر مؤقتًا. أما المصادر التي جاءت من ملف متزامن فتبقى ضمن مصادرك.\n"
     "• تُظهر قائمة الملفات مجلد كل ملف باسمه: المجلد الرئيسي أو مجلد Download أو مجلد التطبيق أو "
     "بطاقة الذاكرة."},
    {"2.0.0",
     "• RSS Reader is now Al-Saheefa (الصحيفة), Arabic for “the newspaper”. Its name heads the home "
     "page, in its own fonts.\n"
     "• About & help opens like a newspaper's masthead. What is Al-Saheefa? tells what the name means "
     "and the story of the Arabic newspapers it remembers, from 1828 to 1962.\n"
     "• After the reader restarts, the Applications screen calls the app Al-Saheefa (الصحيفة when the "
     "reader is in Arabic).\n"
     "• Licenses also shows the licenses of the name's two fonts.",
     "• أصبح اسم «قارئ RSS» «الصحيفة». ويتصدّر اسمها الصفحة الرئيسية بخطّه الخاص.\n"
     "• تُفتح صفحة «حول التطبيق والمساعدة» مثل ترويسة جريدة، وفيها «ما الصحيفة؟»: معنى الاسم "
     "وحكاية الصحف العربية التي يستحضرها، من 1828 إلى 1962.\n"
     "• بعد إعادة تشغيل الجهاز، تُظهر شاشة التطبيقات اسم «الصحيفة» (أو Al-Saheefa إن كانت لغة "
     "الجهاز غير العربية).\n"
     "• تعرض «الرخص» أيضًا رخصتي خطّي الاسم."},
    {"1.8.0",
     "• The license files no longer show up in the reader's Library. Read them in the app: "
     "Settings → About & help → Licenses.",
     "• لم تعد ملفات الرخص تظهر في مكتبة القارئ. اقرأها داخل التطبيق: "
     "الإعدادات ← حول التطبيق والمساعدة ← الرخص."},
    {"1.7.0",
     "• An update can be cancelled while it downloads or installs: tap Cancel (or Back) on the "
     "progress box. Nothing is changed, and the app stays the version it was.\n"
     "• If the reader turns off in the middle of an update, the next start puts things back in order.\n"
     "• Small text fixes.",
     "• يمكن إلغاء التحديث أثناء التنزيل أو التثبيت: اضغط إلغاء (أو زر الرجوع) في نافذة التقدم. "
     "لا يتغير شيء، ويبقى التطبيق على إصداره.\n"
     "• إذا انطفأ الجهاز في منتصف التحديث، يرتّب التطبيق الملفات عند تشغيله التالي.\n"
     "• تصحيحات صغيرة في النصوص."},
    {"1.6.0",
     "• Articles are no longer deleted automatically after 50 per source. Each source can have a "
     "maximum instead (Manage sources → the source); starred articles and articles you tagged "
     "yourself don't count and are never deleted.\n"
     "• A note whose article was deleted can download it again, or show its link as a QR code.\n"
     "• Your data is saved more safely, with a backup copy of each file, and the reading position "
     "is saved when the app goes to the background.\n"
     "• Fixes: notes export updates the Library, select mode keeps your place, some words joined "
     "in page text, pages in your app's language first. The guide shows the newer buttons.",
     "• لم تعد المقالات تُحذف تلقائيًا بعد 50 مقالًا لكل مصدر. يمكن بدلًا من ذلك تحديد حد أقصى لكل "
     "مصدر (إدارة المصادر ← المصدر)؛ المقالات المميزة بنجمة والتي وضعت عليها وسمًا بنفسك لا تُحتسب "
     "ولا تُحذف أبدًا.\n"
     "• يمكن من ملاحظة حُذف مقالها تنزيل المقال مجددًا، أو عرض رابطه كرمز QR.\n"
     "• تُحفظ بياناتك بأمان أكبر مع نسخة احتياطية من كل ملف، ويُحفظ موضع القراءة عند انتقال "
     "التطبيق إلى الخلفية.\n"
     "• إصلاحات: تصدير الملاحظات يحدّث المكتبة، ووضع الاختيار يحافظ على موضعك، وكلمات ملتصقة في نص "
     "الصفحات، والصفحات بلغة التطبيق أولًا. ويعرض الدليل الأزرار الأحدث."},
    {"1.5.1",
     "• After you export a PDF or change Settings → Device Library, the app asks the reader to "
     "update its Library, so you usually don't need to restart it.",
     "• بعد تصدير ملف PDF أو تغيير الإعدادات ← مكتبة الجهاز، يطلب التطبيق من القارئ تحديث مكتبته، "
     "فلا تحتاج عادةً إلى إعادة تشغيله."},
    {"1.5.0",
     "• Tags: group articles like folders, but an article can have several tags. Make tags and give "
     "each one a color. Color readers show the real color; other readers show a gray pattern.\n"
     "• Tag an article from its first page (+ Tag), several at once with Select → Tag, or a whole "
     "source: its new articles are tagged by themselves.\n"
     "• The Tags page (the tag at the top) shows each tag's articles, and Filters can show only "
     "some tags.",
     "• الوسوم: اجمع المقالات كالمجلدات، لكن المقالة الواحدة يمكن أن تحمل أكثر من وسم. أنشئ وسومًا "
     "واختر لون كل منها. الأجهزة الملوّنة تعرض اللون نفسه، والأجهزة الأخرى تعرض نقشًا رماديًا.\n"
     "• ضع وسمًا على مقالة من صفحتها الأولى (+ وسم)، أو على عدة مقالات معًا من «اختيار» ثم «وسم»، "
     "أو على مصدر كامل فتأخذه مقالاته الجديدة تلقائيًا.\n"
     "• صفحة الوسوم (الوسم في الأعلى) تعرض مقالات كل وسم، والتصفية تعرض وسومًا معيّنة فقط."},
    {"1.4.1",
     "• The app brings its own font again (IBM Plex Sans Arabic), so text no longer shows as boxes "
     "on readers whose fonts can't draw it. Your other fonts can still be chosen in Settings.",
     "• يأتي التطبيق بخطه الخاص مرة أخرى (IBM Plex Sans Arabic)، فلا يظهر النص على شكل مربعات في "
     "الأجهزة التي لا تستطيع خطوطها عرضه. وما زال بإمكانك اختيار خطوطك الأخرى من الإعدادات."},
    {"1.4.0",
     "• Highlights and notes: hold a word in an article and drag to select. Highlight it, add a "
     "note, or show it as a QR code. Notes (on the home bar) lists them all, with search, filters "
     "and export to PDF, text or Markdown. They stay after an article is deleted.\n"
     "• Settings in sections. Appearance: dark, custom colors, and reading modes (High contrast, "
     "Easy reading, Large print). Reading: font, sizes and spacing. The full-screen button in an article hides the bars.\n"
     "• Articles open where you stopped, and the list shows how far you read.\n"
     "• Stars, with a filter. Excluded words hide headlines you don't want.\n"
     "• Statistics: your reading time, sources and habits.",
     "• التظليل والملاحظات: اضغط مطولاً على كلمة في المقال واسحب لتحديد النص. ظلّله أو أضف "
     "ملاحظة أو اعرضه كرمز QR. تعرضها كلها صفحة الملاحظات (في الشريط الرئيسي)، مع البحث والتصفية "
     "والتصدير إلى PDF أو نص أو Markdown. وتبقى بعد حذف المقال.\n"
     "• الإعدادات في أقسام. المظهر: داكن، وألوان مخصّصة، وأوضاع قراءة (تباين عالٍ، قراءة مريحة، "
     "خط كبير). القراءة: الخط والأحجام والتباعد. زر ملء الشاشة في المقال يخفي الأشرطة.\n"
     "• تفتح المقالات حيث توقفت، وتُظهر القائمة كم قرأت منها.\n"
     "• النجوم مع تصفية لها. والكلمات المستبعدة تخفي العناوين التي لا تريدها.\n"
     "• الإحصاءات: وقت قراءتك ومصادرك وعاداتك."},
    {"1.3.0",
     "• Check feeds (was Refresh) first shows the new headlines. Tick the ones you want, a whole "
     "source, or all, search them, then download.\n"
     "• Suggested words (Settings): headlines with your words are highlighted, or also ticked.\n"
     "• Manage sources: a switch turns a source off. It isn't checked, and its articles stay.\n"
     "• The app uses the reader's own fonts and no longer ships one.\n"
     "• Updates now also remove files the app no longer needs.",
     "• فحص المصادر (بدلاً من التحديث) يعرض العناوين الجديدة أولاً. اختر ما تريد منها، أو مصدراً "
     "كاملاً، أو الكل، وابحث فيها، ثم نزّلها.\n"
     "• الكلمات المقترحة (الإعدادات): تُميَّز العناوين التي فيها كلماتك، أو تُختار أيضاً.\n"
     "• إدارة المصادر: مفتاح لإيقاف المصدر. لا يُفحص، وتبقى مقالاته.\n"
     "• يستخدم التطبيق خطوط الجهاز نفسه ولم يعد يأتي بخط خاص.\n"
     "• التحديثات تحذف الآن أيضاً الملفات التي لم يعد التطبيق يحتاجها."},
    {"1.2.1",
     "• The app's log file no longer shows up in the reader's Library. The debug app still puts it "
     "in its report.",
     "• لم يعد ملف سجل التطبيق يظهر في مكتبة الجهاز. وما زال تطبيق التشخيص يضعه في تقريره."},
    {"1.2.0",
     "• Filters: tap the funnel at the top of the list to show only unread (or read) articles, "
     "or only some sources. They are remembered.\n"
     "• Each article shows its reading time, and the article page its word count.\n"
     "• Manage sources: tap Delete to pick sources, then delete them with their articles or keep "
     "the articles.\n"
     "• In Arabic, the Back arrow and the row arrows point the right way.\n"
     "• The debug app now tells you where it saved its report and how to send it.",
     "• التصفية: اضغط على القمع أعلى القائمة لعرض المقالات غير المقروءة (أو المقروءة) فقط، "
     "أو مصادر معيّنة فقط. ويتذكرها التطبيق.\n"
     "• يظهر وقت القراءة لكل مقال، وعدد الكلمات في صفحة المقال.\n"
     "• إدارة المصادر: اضغط حذف لاختيار المصادر، ثم احذفها مع مقالاتها أو أبقِ المقالات.\n"
     "• في العربية، أصبح سهم الرجوع وأسهم الصفوف في الاتجاه الصحيح.\n"
     "• يخبرك تطبيق التشخيص الآن بمكان حفظ التقرير وكيفية إرساله."},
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
