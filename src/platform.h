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

/* Leaves the app. */
void platform_exit(void);

#endif
