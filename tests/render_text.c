/* Host tool: renders Arabic / English / mixed bidi samples to a PNG so the
 * text engine can be checked visually.
 * Usage: render_text <fonts_dir> <out.png> [font.ttf [bold.ttf]]
 * With a font file, text is drawn in that font, falling back to the bundled
 * one for characters it lacks. */
#include "fonts.h"
#include "gfx.h"
#include "text.h"

#include <stdio.h>

static const char *samples[] = {
    "مرحبا بالعالم",
    "اللغة العربية: الحروف المتصلة، والتشكيل مثل مُحَمَّد، والأرقام ١٢٣ و 2024.",
    "قال الرئيس في مؤتمر صحفي يوم 15 مارس 2024 إن شركة Apple ستفتتح فرعاً جديداً في القاهرة.",
    "The quick brown fox jumps over the lazy dog, 1234567890.",
    "English sentence with an Arabic phrase: السلام عليكم, then English again.",
    "سعر البرميل ارتفع إلى 85.5 دولار (بزيادة 3%) وفقاً لـ Reuters.",
    "عنوان طويل جداً يجب أن يُقطع بعلامة الحذف عندما يتجاوز عدد الأسطر المسموح به في القائمة الرئيسية للتطبيق",
};

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <fonts_dir> <out.png> [font.ttf [bold.ttf]]\n", argv[0]);
        fprintf(stderr, "  fonts_dir stands in for the reader's font folder (Automatic is picked from it)\n");
        return 2;
    }
    fonts_add_dir(argv[1], FONT_DEVICE);
    fonts_scan();
    if (gfx_init(1072, 1448) || text_init() || fonts_apply()) {
        fprintf(stderr, "init failed (no usable font in %s?)\n", argv[1]);
        return 1;
    }
    text_set_font(NULL, NULL);
    if (argc > 3 && text_set_font(argv[3], argc > 4 ? argv[4] : NULL)) {
        fprintf(stderr, "cannot load %s\n", argv[3]);
        return 1;
    }
    const int margin = 60, w = 1072 - 2 * margin;
    int y = 40;

    for (int i = 0; i < 6; i++) {
        y += text_draw_simple(samples[i], 34, i == 0 ? TFONT_BOLD : TFONT_REGULAR, margin, y, w, 0,
                              TALIGN_START, GFX_BLACK);
        y += 14;
        gfx_hline(margin, y, w, 1, GFX_GRAY);
        y += 14;
    }

    /* Truncation with ellipsis, 2 lines max, as in the article list. */
    y += text_draw_simple(samples[6], 30, TFONT_BOLD, margin + w / 3, y, w * 2 / 3, 2, TALIGN_START, GFX_BLACK);
    y += text_draw_simple("A very long English headline that must be truncated with an ellipsis after two lines in the list", 30, TFONT_BOLD, margin, y, w * 2 / 3, 2, TALIGN_START, GFX_BLACK);
    y += 20;
    gfx_frame(margin, y, w, 300, 2, GFX_BLACK);
    text_layout_t *l = text_layout("فقرة أولى في مربع.\nفقرة ثانية مع English words و 42 رقماً.", 28,
                                   TFONT_REGULAR, w - 40, 0, TDIR_AUTO, 130);
    text_layout_set_paragraph_gap(l, 16);
    text_draw(l, 0, text_layout_lines(l), margin + 20, y + 20, w - 40, TALIGN_START, GFX_BLACK);
    text_layout_free(l);
    y += 320;

    printf("is_rtl(ar)=%d is_rtl(en)=%d width(hello)=%d\n", text_is_rtl(samples[0]),
           text_is_rtl(samples[3]), text_width("hello", 34, TFONT_REGULAR));

    int rc = gfx_save_png(argv[2]);
    text_shutdown();
    gfx_shutdown();
    return rc ? 1 : 0;
}
