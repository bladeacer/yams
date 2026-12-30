#ifndef CONFIG_H
#define CONFIG_H

#include <chafa.h>

#include <stdbool.h>

#define ART_MODE_COUNT 25

typedef struct {
    int id;
    const char *name;
    ChafaSymbolTags tags;
    ChafaPixelMode pixel_mode;
    int is_ascii;
} ArtModeEntry;

extern const ArtModeEntry art_modes[ART_MODE_COUNT];

void set_art_debounce(int ms);
int get_art_debounce(void);

void set_player_name(const char *name);
const char *get_player_name(void);

/* Persistent preference file. Load at startup before use; enable autosave
 * after the initial load and CLI overrides are in place. */
bool config_file_load(void);
void config_file_set_path(const char *path);
void config_file_set_autosave(bool enabled);
void config_file_request_save(void);
void config_file_flush(void);

#endif
