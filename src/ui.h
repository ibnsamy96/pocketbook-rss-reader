/* ui: the app's screens, drawn into the gfx canvas.
 *
 * Platform code (InkView on the device, a test driver on the host) feeds
 * taps, swipes and keys in, and implements the hooks in platform.h. */
#ifndef UI_H
#define UI_H

typedef enum { UIK_NEXT, UIK_PREV, UIK_BACK, UIK_MENU } ui_key_t;

void ui_init(void);
/* Stops background work (a running refresh) before the app exits. Returns 0
 * if it is still running after a few seconds: then nothing may be freed. */
int ui_shutdown(void);
/* The app went to the background (Home, another app): saves the reading
 * place and time, in case the reader closes the app there. */
void ui_app_background(void);
/* The app is shown again: reading time counts from now. */
void ui_app_foreground(void);
/* Redraws the current screen with a full e-ink refresh. */
void ui_redraw_full(void);
/* Called once at start, after ui_init: the guide on a fresh install, or
 * What's new after an update (shown on the next redraw). */
void guide_on_start(void);
/* Shows only the "debug report saved" screen for path (rssreader-debug.app). */
void ui_show_report(const char *path);
void ui_tap(int x, int y);
/* Applies the display theme (Appearance and High contrast) to the output
 * palette; again when the reader's dark setting changes. */
void ui_apply_theme(void);
/* A finger held still (about half a second), then moved, then lifted.
 * Used to select text in an article; elsewhere a hold does nothing and the
 * press ends as usual. ui_hold returns 1 if the screen took the hold. */
int ui_hold(int x, int y);
void ui_drag(int x, int y);
void ui_release(int x, int y);
/* dir > 0: finger moved right; dir < 0: finger moved left. */
void ui_swipe(int dir);
void ui_key(ui_key_t key);

/* Test helpers: jump straight to screens. */
void ui_open_article(int index);
void ui_open_screen(int screen);

#endif
