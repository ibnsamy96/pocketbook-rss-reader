#include "xml.h"

#include "charset.h"
#include "html.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int XMLCALL on_unknown_encoding(void *data, const char *name, XML_Encoding *info)
{
    (void)data;
    const unsigned short *t = charset_table(name);
    if (!t)
        return XML_STATUS_ERROR;
    for (int i = 0; i < 128; i++)
        info->map[i] = i;
    for (int i = 0; i < 128; i++)
        info->map[128 + i] = t[i];
    info->data = NULL;
    info->convert = NULL;
    info->release = NULL;
    return XML_STATUS_OK;
}

static char *fix_entities(const char *data, size_t len, size_t *out_len)
{
    strbuf b;
    sb_init(&b);
    const char *p = data, *end = data + len;
    while (p < end) {
        if (end - p >= 9 && strncmp(p, "<![CDATA[", 9) == 0) {
            const char *q = p + 9;
            while (q + 3 <= end && strncmp(q, "]]>", 3) != 0)
                q++;
            q = q + 3 <= end ? q + 3 : end;
            sb_append(&b, p, (size_t)(q - p));
            p = q;
            continue;
        }
        if (*p != '&') {
            const char *q = p;
            while (q < end && *q != '&' && *q != '<')
                q++;
            if (q == p)
                q++; /* a '<' that does not start CDATA */
            sb_append(&b, p, (size_t)(q - p));
            p = q;
            continue;
        }
        /* p at '&' */
        const char *q = p + 1;
        if (q < end && *q == '#') {
            sb_putc(&b, '&');
            p++;
            continue;
        }
        const char *ns = q;
        while (q < end && isalnum((unsigned char)*q) && q - ns < 12)
            q++;
        size_t nl = (size_t)(q - ns);
        if (nl && q < end && *q == ';') {
            static const char *const xml_ents[] = {"amp", "lt", "gt", "quot", "apos"};
            int is_xml = 0;
            for (int i = 0; i < 5; i++)
                if (strlen(xml_ents[i]) == nl && strncmp(ns, xml_ents[i], nl) == 0)
                    is_xml = 1;
            if (is_xml) {
                sb_append(&b, p, nl + 2);
            } else {
                unsigned cp = html_entity_lookup(ns, nl);
                char num[16];
                snprintf(num, sizeof(num), "&#%u;", cp ? cp : 0xFFFDu);
                sb_puts(&b, num);
            }
            p = q + 1;
            continue;
        }
        sb_puts(&b, "&amp;");
        p++;
    }
    *out_len = b.len;
    return sb_take(&b);
}

char *xml_prepare(const char *data, size_t len, size_t *out_len)
{
    *out_len = 0;
    if (!data)
        return NULL;
    if (len >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        data += 3;
        len -= 3;
    }
    while (len && isspace((unsigned char)*data)) {
        data++;
        len--;
    }
    return fix_entities(data, len, out_len);
}

void xml_use_charsets(XML_Parser p) { XML_SetUnknownEncodingHandler(p, on_unknown_encoding, NULL); }
