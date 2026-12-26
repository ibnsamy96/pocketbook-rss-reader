/* tags: the user's tags (tags.json in the data folder) and their colors.
 *
 * A tag has a number id (never reused), a name and one of TAG_COLORS
 * colors. Articles and sources refer to tags by id (store.h). The colors are
 * chosen for color e-ink screens; grayscale screens draw each one with its
 * own gray tone and pattern (tag_gray). */
#ifndef TAGS_H
#define TAGS_H

#include <stdint.h>

#define TAGS_MAX 50
#define TAG_NAME_MAX 40 /* characters */

typedef enum {
    TAG_RED,
    TAG_ORANGE,
    TAG_YELLOW,
    TAG_GREEN,
    TAG_TEAL,
    TAG_BLUE,
    TAG_PURPLE,
    TAG_PINK,
    TAG_BROWN,
    TAG_GRAY,
    TAG_COLORS
} tag_color_t;

typedef enum { TAGPAT_SOLID, TAGPAT_DIAGONAL, TAGPAT_DOTS, TAGPAT_HSTRIPES, TAGPAT_CROSS } tag_pattern_t;

typedef struct tag_s {
    int id;
    char *name;
    tag_color_t color;
} tag_t;

typedef enum { TAG_OK = 0, TAG_EMPTY, TAG_DUPLICATE, TAG_TOO_MANY, TAG_NOT_FOUND } tag_result_t;

/* Palette. */
uint32_t tag_color_rgb(tag_color_t c);
const char *tag_color_key(tag_color_t c); /* "red", … as saved */
tag_color_t tag_color_from_key(const char *key);
/* How the color looks on a grayscale screen: base tone, pattern, pattern tone. */
void tag_gray(tag_color_t c, uint8_t *tone, tag_pattern_t *pattern, uint8_t *ink);

/* Registry. tags_load/tags_clear are called by store_init/store_shutdown. */
void tags_load(void);
int tags_save(void);
void tags_clear(void);
int tags_count(void);
const tag_t *tags_get(int i);         /* in the user's order (by name) */
const tag_t *tags_by_id(int id);      /* NULL if there is no such tag */
int tags_index(int id);               /* -1 if not found */
/* The id of the tag with this name (trimmed and cut as tags_add does; case
 * and Arabic letter forms ignored), or 0. */
int tags_find(const char *name);
/* Adds a tag; *id gets its id. The name is trimmed and cut to TAG_NAME_MAX. */
tag_result_t tags_add(const char *name, tag_color_t color, int *id);
tag_result_t tags_rename(int id, const char *name);
tag_result_t tags_set_color(int id, tag_color_t color);
/* Deletes the tag and takes it off articles, sources and the filters
 * (store_untag_all). Saves nothing: call tags_save and store's savers. */
tag_result_t tags_delete(int id);

#endif
