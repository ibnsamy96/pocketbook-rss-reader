/* Reading statistics: a log in reading.json (per day, per article, per hour
 * and weekday) and the numbers the statistics page shows. Times are local. */
#ifndef STATS_H
#define STATS_H

#include <stdint.h>
#include <time.h>

#define STATS_PAGE_CAP 300 /* one page view counts at most 5 minutes */

void stats_load(void);
void stats_clear(void);
int stats_save(void);

/* An article page was on screen for seconds (capped). */
void stats_page_view(const char *article_id, const char *source_url, int seconds, time_t now);
void stats_opened(const char *article_id, const char *source_url, time_t now);
/* Reached the end (or marked read) the first time; words of the article. */
void stats_finished(const char *article_id, const char *source_url, int words, time_t now);
void stats_downloaded(int n, int suggested, time_t now);
void stats_deleted(int n);

/* Seconds spent on an article / a source. */
int stats_article_seconds(const char *article_id);
int stats_source_seconds(const char *source_url);
int stats_source_finished(const char *source_url);

typedef struct {
    int64_t total_sec, today_sec, week_sec; /* week: the last 7 days */
    int reading_days, streak, best_streak;
    int64_t words_read; /* of finished articles */
    int wpm;            /* measured on finished articles, 0 unknown */
    int avg_day_sec;    /* per day with reading */
    int avg_article_sec;
    int opened, finished;
    int last14[14];     /* seconds, [13] = today */
    int weeks12[12];    /* seconds, [11] = this week (the last 7 days) */
    int hours[24];      /* seconds by hour of day */
    int weekdays[7];    /* seconds by weekday, 0 = Sunday */
    int downloads12[12]; /* downloads per week, [11] = the last 7 days */
    int downloaded, suggested_downloaded, deleted;
    char longest_id[17]; /* longest finished article, "" none */
    int longest_words;
} stats_summary_t;

void stats_compute(stats_summary_t *s, time_t now);

#endif
