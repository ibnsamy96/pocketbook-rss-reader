/* html: a small, forgiving HTML-to-text converter.
 *
 * Output is plain UTF-8 text with one paragraph per line ('\n').
 * Scripts, styles, navigation, forms, asides and elements whose class or id
 * look like ads/sharing/related links are dropped.
 */
#ifndef HTML_H
#define HTML_H

#include <stddef.h>

/* Converts an HTML fragment (e.g. feed content) to text. */
char *html_to_text(const char *html, size_t len);

/* Extracts the main article text from a full web page. Prefers the content
 * of itemprop="articleBody", then the largest <article>, then <main>, then
 * the whole body, and drops short boilerplate lines. */
char *html_extract_article(const char *html, size_t len);

/* First usable <img> in the HTML (resolved against base), or for full pages
 * the og:image meta tag. Returns malloc'd URL or NULL. */
char *html_find_image(const char *html, size_t len, const char *base);

/* Code point of a named HTML entity (without '&' and ';'), or 0. */
unsigned html_entity_lookup(const char *name, size_t len);

/* Decodes entities and strips tags from a short string (titles). */
char *html_clean_inline(const char *s);

#endif
