/* Host tool: extracts article text and image from a saved web page.
 * Usage: page_dump <page.html> [base_url] */
#include "charset.h"
#include "html.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc < 2)
        return 2;
    size_t len;
    char *raw = file_read(argv[1], &len);
    if (!raw)
        return 1;
    char cs[32] = "";
    charset_sniff(raw, len, cs, sizeof(cs));
    size_t ulen;
    char *html = charset_to_utf8(raw, len, cs, &ulen);
    char *img = html_find_image(html, ulen, argc > 2 ? argv[2] : "https://example.com/");
    char *txt = html_extract_article(html, ulen);
    printf("charset=[%s] image=%s\ntext (%zu bytes):\n%s\n", cs, img ? img : "-", strlen(txt), txt);
    free(img);
    free(txt);
    free(html);
    free(raw);
    return 0;
}
