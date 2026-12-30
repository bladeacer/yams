#ifndef DEBUG_H
#define DEBUG_H

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>

extern FILE *log_file;

/* Override the log file path (CLI --log-file). */
static char log_path_override[4096] = {0};
static void debug_set_log_path(const char *path) {
    if (path && path[0])
        snprintf(log_path_override, sizeof(log_path_override), "%s", path);
}

/* Log target lives under ${XDG_STATE_HOME:-~/.local/state}/yams/ so running
 * from any CWD keeps one log file, unless --log-file overrode it. */
#define YAMS_LOG_PATH_INIT                                                     \
    do {                                                                       \
        if (log_path_override[0]) {                                            \
            log_file = fopen(log_path_override, "a");                          \
            break;                                                             \
        }                                                                      \
        const char *state_home = getenv("XDG_STATE_HOME");                     \
        char dir[400];                                                         \
        if (state_home && state_home[0])                                       \
            snprintf(dir, sizeof(dir), "%s/yams", state_home);                 \
        else {                                                                 \
            const char *home = getenv("HOME");                                 \
            if (!home || !home[0])                                             \
                break;                                                         \
            snprintf(dir, sizeof(dir), "%s/.local/state/yams", home);          \
        }                                                                      \
        mkdir(dir, 0755);                                                      \
        char path[512];                                                        \
        snprintf(path, sizeof(path), "%s/yams.log", dir);                      \
        log_file = fopen(path, "a");                                           \
    } while (0)

#if !defined(NDEBUG) && !defined(YAMS_NO_LOGGING)
    #define init_debug() YAMS_LOG_PATH_INIT
    #define close_debug() do { if(log_file) fclose(log_file); } while(0)
    #define DBG(...) \
        do { \
            if (log_file) { \
                time_t dbg_now = time(NULL); \
                struct tm *t = localtime(&dbg_now); \
                fprintf(log_file, "[%02d:%02d:%02d][DEBUG] ", t->tm_hour, t->tm_min, t->tm_sec); \
                fprintf(log_file, __VA_ARGS__); \
                fprintf(log_file, "\n"); \
                fflush(log_file); \
            } \
        } while (0)
#else
    #define init_debug() ((void)0)
    #define close_debug() ((void)0)
    #define DBG(...) ((void)0)
#endif

#endif
