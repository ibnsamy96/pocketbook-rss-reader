/* charset: conversion of common legacy single-byte charsets to UTF-8. */
#ifndef CHARSET_H
#define CHARSET_H

#include <stddef.h>

/* Table for the upper half (0x80-0xFF) of a single-byte charset, or NULL if
 * the name is UTF-8, unknown or not single-byte. */
const unsigned short *charset_table(const char *name);

/* Converts data in the given charset to UTF-8 (malloc'd, NUL-terminated).
 * UTF-8/unknown charsets are copied unchanged. */
char *charset_to_utf8(const char *data, size_t len, const char *charset, size_t *out_len);

/* Finds the charset declared in an HTML document's <meta> tags or an XML
 * declaration, writing it to out. Returns 1 if found. */
int charset_sniff(const char *data, size_t len, char *out, size_t outsz);

/* Appends the UTF-8 encoding of code point c to buf; returns bytes written. */
int utf8_encode(unsigned c, char *buf);

#endif
