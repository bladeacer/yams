#include "config.h"
#include "debug.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

/* Persistent preferences live at ${XDG_CONFIG_HOME:-~/.config}/yams/config in
 * plain "key = value" form. Only user-facing preference state is persisted;
 * runtime state (status messages, retry timers) stays out of the file. */

#define CONFIG_SAVE_DEBOUNCE_MS 2000

static char path_override[4096] = {0};
static bool autosave_enabled = false;
static bool loading = false;
static bool dirty = false;
static long last_save_ms = 0;

void config_file_set_path(const char *path) {
    if (!path || !path[0]) {
        path_override[0] = '\0';
        return;
    }
    snprintf(path_override, sizeof(path_override), "%s", path);
}

static void config_dir(char *dst, size_t size) {
    const char *base = getenv("XDG_CONFIG_HOME");
    if (base && base[0]) {
        snprintf(dst, size, "%s/yams", base);
        return;
    }
    const char *home = getenv("HOME");
    if (home && home[0]) {
        snprintf(dst, size, "%s/.config/yams", home);
        return;
    }
    dst[0] = '\0';
}

static void config_path(char *dst, size_t size) {
    if (path_override[0]) {
        snprintf(dst, size, "%s", path_override);
        return;
    }
    char dir[512];
    config_dir(dir, sizeof(dir));
    if (!dir[0]) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, size, "%s/config", dir);
}

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t')
        s++;
    char *end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\n' ||
                       end[-1] == '\r'))
        end--;
    *end = '\0';
    return s;
}

static void apply_art_mode(const char *value) {
    for (int i = 0; i < ART_MODE_COUNT; i++) {
        if (strcmp(art_modes[i].name, value) == 0) {
            set_art_mode(art_modes[i].id);
            return;
        }
    }
    /* Fall back to a numeric id for hand-edited files. */
    char *end = NULL;
    long id = strtol(value, &end, 10);
    if (end && end != value && *end == '\0')
        set_art_mode((int)id);
}

bool config_file_load(void) {
    char path[512];
    config_path(path, sizeof(path));
    if (!path[0])
        return false;
    FILE *f = fopen(path, "r");
    if (!f)
        return false;

    loading = true;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char *hash = strchr(line, '#');
        if (hash)
            *hash = '\0';
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        char *key = trim(line);
        char *value = trim(eq + 1);
        if (!key[0] || !value[0])
            continue;
        if (strcmp(key, "art_mode") == 0) {
            apply_art_mode(value);
        } else if (strcmp(key, "seek_interval") == 0) {
            set_seek_interval(atoi(value));
        } else if (strcmp(key, "art_debounce") == 0) {
            set_art_debounce(atoi(value));
        } else if (strcmp(key, "player") == 0) {
            set_player_name(value);
        } else {
            DBG("config: ignoring unknown key '%s'", key);
        }
    }
    loading = false;
    fclose(f);
    return true;
}

static void ensure_parent_dir(const char *path) {
    char dir[512];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (!slash)
        return;
    *slash = '\0';
    for (char *p = dir + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(dir, 0755);
            *p = '/';
        }
    }
    mkdir(dir, 0755);
}

static bool write_config_file(void) {
    char path[512];
    config_path(path, sizeof(path));
    if (!path[0])
        return false;
    ensure_parent_dir(path);

    char tmp[560];
    snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", path, (long)getpid());
    FILE *f = fopen(tmp, "w");
    if (!f) {
        DBG("config: cannot write '%s'", tmp);
        return false;
    }
    int mode = get_art_mode();
    if (mode < 0 || mode >= ART_MODE_COUNT)
        mode = 0;
    fprintf(f, "# yams configuration\n");
    fprintf(f, "art_mode = %s\n", art_modes[mode].name);
    fprintf(f, "seek_interval = %d\n", get_seek_interval());
    fprintf(f, "art_debounce = %d\n", get_art_debounce());
    fprintf(f, "player = %s\n", get_player_name());
    if (fflush(f) != 0 || fclose(f) != 0) {
        DBG("config: write failed for '%s'", tmp);
        unlink(tmp);
        return false;
    }
    if (rename(tmp, path) != 0) {
        DBG("config: rename '%s' -> '%s' failed", tmp, path);
        unlink(tmp);
        return false;
    }
    return true;
}

void config_file_set_autosave(bool enabled) {
    autosave_enabled = enabled;
}

void config_file_request_save(void) {
    if (!autosave_enabled || loading)
        return;
    long now = get_ms();
    if (now - last_save_ms >= CONFIG_SAVE_DEBOUNCE_MS) {
        if (write_config_file()) {
            last_save_ms = now;
            dirty = false;
        }
    } else {
        dirty = true;
    }
}

void config_file_flush(void) {
    if (!autosave_enabled || !dirty)
        return;
    if (get_ms() - last_save_ms >= CONFIG_SAVE_DEBOUNCE_MS) {
        if (write_config_file()) {
            last_save_ms = get_ms();
            dirty = false;
        }
    }
}
