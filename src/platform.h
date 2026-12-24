/* platform: services the UI needs from the device (or the host test driver). */
#ifndef PLATFORM_H
#define PLATFORM_H

typedef void (*platform_input_done)(const char *text, void *ud); /* text NULL if cancelled */

/* Opens the on-screen keyboard. done() may be called later, from the event loop. */
void platform_text_input(const char *title, const char *initial, int maxlen, int url_keyboard,
                         platform_input_done done, void *ud);

/* Connects to the network if needed. Returns 0 when online. */
int platform_connect(void);

/* The reader's main storage folder (shown as the drive over USB). Exported
 * backups go here and sources files are looked for here. */
const char *platform_storage_root(void);

/* Runs fn(ud) in a background thread. Returns 0 when started; -1 if it
 * could not be started (fn has not run). The host test driver runs it to
 * completion before returning. */
int platform_run_async(void (*fn)(void *ud), void *ud);

/* Calls cb once, on the UI thread, after about ms milliseconds. */
void platform_timer(int ms, void (*cb)(void));

/* Opens a document (a PDF) in the reader's own viewer. Returns 0 if started. */
int platform_open_file(const char *path);

/* Asks the reader to rescan its files so the Library shows files the app
 * added, renamed or removed. Returns 0 if the request was sent. */
int platform_library_scan(void);

/* Leaves the app. */
void platform_exit(void);
/* 1 if the reader's own settings ask for a dark (inverted) screen; 0 when
 * it has no such setting. */
int platform_device_dark(void);

#endif
