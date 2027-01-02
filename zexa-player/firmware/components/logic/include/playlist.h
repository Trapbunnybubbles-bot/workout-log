// Track list held in fixed memory: names in an arena, sorted by folder then
// name, numbers in natural order. Pure logic.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { uint16_t dir, name; } pl_track_t;

typedef struct {
    char *arena;            // at most 65536 bytes, so 16-bit offsets reach all of it
    uint32_t arena_size, used;
    uint16_t *dirs;         // arena offset of each folder path; dirs[0] is the root, ""
    uint16_t max_dirs, dir_count;
    pl_track_t *tracks;
    uint16_t max_tracks, count;
    bool truncated;         // something did not fit
} playlist_t;

void pl_init(playlist_t *pl, char *arena, uint32_t arena_size, uint16_t *dirs, uint16_t max_dirs,
             pl_track_t *tracks, uint16_t max_tracks);
bool pl_add_dir(playlist_t *pl, uint16_t parent, const char *name);
bool pl_add_track(playlist_t *pl, uint16_t dir, const char *name);
const char *pl_dir(const playlist_t *pl, uint16_t dir);          // "", "/Album", "/Album/CD1"
const char *pl_name(const playlist_t *pl, uint16_t track);
bool pl_path(const playlist_t *pl, uint16_t track, char *out, size_t size);  // "/Album/a.mp3"
void pl_sort(playlist_t *pl);
int pl_find(const playlist_t *pl, const char *path);             // -1 if absent

int pl_natcmp(const char *a, const char *b);
bool pl_is_mp3(const char *name);     // right extension, and not a hidden or macOS "._" file
bool pl_skip_dir(const char *name);

int pl_next(int count, int cur);      // wraps
int pl_prev(int count, int cur);
#define PL_RESTART_MS 3000
bool pl_prev_restarts(uint32_t elapsed_ms);   // PREV goes to the start of this track
