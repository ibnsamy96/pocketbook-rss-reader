/* Highlights and notes, saved in notes.json in the data folder (not in
 * articles/, so they survive deleting their article). A highlight without a
 * note has note == NULL. */
#ifndef NOTES_H
#define NOTES_H

#include <stdint.h>

struct article;

typedef struct {
    char id[17];
    char article_id[17];
    char *article_title;
    char *source_name;
    char *source_url;
    char *link;
    char *quote;  /* the highlighted text */
    char *note;   /* NULL: a highlight only */
    int start, end; /* char offsets in the article's text: [start, end) */
    int64_t created, edited; /* edited 0: never */
} note_t;

void notes_load(void);
void notes_clear(void);
int notes_save(void);

int notes_count(void);
const note_t *notes_get(int i);
int notes_find(const char *id);
/* Adds a highlight of article_id (its title, source and link are copied
 * from the store). Returns its index, or -1 (article unknown, empty quote,
 * overlapping range is allowed). note may be NULL or empty. */
int notes_add(const char *article_id, int start, int end, const char *quote, const char *note);
/* Sets (or clears, with NULL or "") the note; updates edited. */
void notes_set_note(int i, const char *note);
void notes_remove(int i);
/* Number of highlights of an article, and those with a note. */
int notes_count_for(const char *article_id, int *with_note);
/* 1 if the note's article is no longer saved. */
int notes_article_deleted(const note_t *n);
/* After an article was downloaded again (its text may have changed): each
 * of its highlights whose text is no longer at [start, end) is looked up in
 * body and moved there. Returns how many of its highlights are in body;
 * the others stay listed in Notes only. */
int notes_reanchor(const char *article_id, const char *body);

#endif
