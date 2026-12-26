/* xml: what feeds and OPML files share before expat reads them. */
#ifndef XML_H
#define XML_H

#include <expat.h>
#include <stddef.h>

/* Prepares a document for expat: skips a UTF-8 BOM and white space before
 * the XML declaration (expat rejects both), and rewrites HTML entities
 * (&nbsp; &hellip;) and bare '&' outside CDATA sections, which are XML
 * errors, into valid references. Returns malloc'd text, its length in
 * *out_len, or NULL. */
char *xml_prepare(const char *data, size_t len, size_t *out_len);

/* Lets p read the single-byte charsets expat doesn't know itself
 * (windows-1256, ISO-8859-6, …: see charset.h). */
void xml_use_charsets(XML_Parser p);

#endif
