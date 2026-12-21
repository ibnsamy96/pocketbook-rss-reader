/* search: finds downloaded articles by words in their title, description or
 * text, offline. */
#ifndef SEARCH_H
#define SEARCH_H

/* Folds text for matching: lower case for Latin letters; for Arabic,
 * أ إ آ ٱ -> ا, ة -> ه, ى -> ي, and diacritics (tashkeel) and tatweel are
 * dropped; runs of white space become one space. Returns malloc'd UTF-8. */
char *search_normalize(const char *utf8);

/* Article indexes (newest first) whose title, description or text contain
 * the query. *out is malloc'd (may be NULL when there are none). Returns the
 * count, or -1 if the query is empty. */
int search_articles(const char *query, int **out);

#endif
