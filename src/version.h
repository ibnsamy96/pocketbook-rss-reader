/* version: the app's version (from the VERSION file, set by CMake) and
 * where updates are published. */
#ifndef VERSION_H
#define VERSION_H

#ifndef APP_VERSION
#define APP_VERSION "0.0.0"
#endif

/* GitHub Releases of the project. The app reads
 * <base>/latest/download/update.json and <base>/download/v<version>/<asset>. */
#ifndef UPDATE_BASE_URL
#define UPDATE_BASE_URL "https://github.com/ibnsamy96/pocketbook-rss-reader/releases"
#endif

#endif
