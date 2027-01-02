#include "playlist.h"
#include <stdio.h>
#include <string.h>

void pl_init(playlist_t *pl, char *arena, uint32_t arena_size, uint16_t *dirs, uint16_t max_dirs,
             pl_track_t *tracks, uint16_t max_tracks)
{
    *pl = (playlist_t){ .arena = arena, .arena_size = arena_size > 65536 ? 65536 : arena_size,
                        .dirs = dirs, .max_dirs = max_dirs, .tracks = tracks, .max_tracks = max_tracks };
    arena[0] = 0;
    pl->used = 1;
    dirs[0] = 0;
    pl->dir_count = 1;
}

const char *pl_dir(const playlist_t *pl, uint16_t d) { return pl->arena + pl->dirs[d]; }
const char *pl_name(const playlist_t *pl, uint16_t t) { return pl->arena + pl->tracks[t].name; }

bool pl_add_dir(playlist_t *pl, uint16_t parent, const char *name)
{
    const size_t lp = strlen(pl_dir(pl, parent)), ln = strlen(name);
    if (pl->dir_count >= pl->max_dirs || pl->used + lp + ln + 2 > pl->arena_size) {
        pl->truncated = true;
        return false;
    }
    char *p = pl->arena + pl->used;
    memcpy(p, pl_dir(pl, parent), lp);
    p[lp] = '/';
    memcpy(p + lp + 1, name, ln + 1);
    pl->dirs[pl->dir_count++] = (uint16_t)pl->used;
    pl->used += lp + ln + 2;
    return true;
}

bool pl_add_track(playlist_t *pl, uint16_t dir, const char *name)
{
    const size_t ln = strlen(name);
    if (pl->count >= pl->max_tracks || pl->used + ln + 1 > pl->arena_size) {
        pl->truncated = true;
        return false;
    }
    memcpy(pl->arena + pl->used, name, ln + 1);
    pl->tracks[pl->count++] = (pl_track_t){ .dir = dir, .name = (uint16_t)pl->used };
    pl->used += ln + 1;
    return true;
}

bool pl_path(const playlist_t *pl, uint16_t t, char *out, size_t size)
{
    if (t >= pl->count) return false;
    const int n = snprintf(out, size, "%s/%s", pl_dir(pl, pl->tracks[t].dir), pl_name(pl, t));
    return n > 0 && (size_t)n < size;
}

static bool digit(unsigned char c) { return c >= '0' && c <= '9'; }

// '/' sorts before everything else, so a folder comes before its neighbours'
// subfolders; letters ignore ASCII case.
static int rank(unsigned char c)
{
    if (c == '/') return 1;
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return c ? c + 1 : 0;
}

int pl_natcmp(const char *a, const char *b)
{
    const char *const a0 = a, *const b0 = b;
    while (*a && *b) {
        if (digit((unsigned char)*a) && digit((unsigned char)*b)) {
            while (*a == '0') a++;
            while (*b == '0') b++;
            size_t la = 0, lb = 0;
            while (digit((unsigned char)a[la])) la++;
            while (digit((unsigned char)b[lb])) lb++;
            if (la != lb) return la < lb ? -1 : 1;
            const int c = memcmp(a, b, la);
            if (c) return c < 0 ? -1 : 1;
            a += la;
            b += lb;
        } else {
            const int d = rank((unsigned char)*a) - rank((unsigned char)*b);
            if (d) return d < 0 ? -1 : 1;
            a++;
            b++;
        }
    }
    if (*a || *b) return *a ? 1 : -1;
    const int c = strcmp(a0, b0);      // "01" and "1": still a fixed order
    return c < 0 ? -1 : c > 0;
}

static int track_cmp(const playlist_t *pl, pl_track_t x, pl_track_t y)
{
    if (x.dir != y.dir) {
        const int c = pl_natcmp(pl_dir(pl, x.dir), pl_dir(pl, y.dir));
        if (c) return c;
    }
    return pl_natcmp(pl->arena + x.name, pl->arena + y.name);
}

static void sift(playlist_t *pl, uint32_t root, uint32_t end)
{
    pl_track_t *t = pl->tracks;
    for (;;) {
        uint32_t kid = 2 * root + 1;
        if (kid >= end) return;
        if (kid + 1 < end && track_cmp(pl, t[kid], t[kid + 1]) < 0) kid++;
        if (track_cmp(pl, t[root], t[kid]) >= 0) return;
        const pl_track_t x = t[root];
        t[root] = t[kid];
        t[kid] = x;
        root = kid;
    }
}

// Heapsort: no recursion, no extra memory, no bad case.
void pl_sort(playlist_t *pl)
{
    const uint32_t n = pl->count;
    for (uint32_t i = n / 2; i-- > 0;) sift(pl, i, n);
    for (uint32_t end = n; end > 1; end--) {
        const pl_track_t x = pl->tracks[0];
        pl->tracks[0] = pl->tracks[end - 1];
        pl->tracks[end - 1] = x;
        sift(pl, 0, end - 1);
    }
}

int pl_find(const playlist_t *pl, const char *path)
{
    const char *slash = strrchr(path, '/');
    if (!slash) return -1;
    const size_t ld = (size_t)(slash - path);
    for (int i = 0; i < pl->count; i++) {
        const char *d = pl_dir(pl, pl->tracks[i].dir);
        if (strcmp(pl_name(pl, (uint16_t)i), slash + 1) == 0 && strlen(d) == ld && memcmp(d, path, ld) == 0)
            return i;
    }
    return -1;
}

bool pl_is_mp3(const char *name)
{
    const size_t n = strlen(name);
    if (n < 5 || name[0] == '.') return false;
    const char *e = name + n - 4;
    return e[0] == '.' && (e[1] | 32) == 'm' && (e[2] | 32) == 'p' && e[3] == '3';
}

bool pl_skip_dir(const char *name)
{
    return name[0] == '.' || strcmp(name, "System Volume Information") == 0;
}

int pl_next(int count, int cur) { return count <= 0 ? -1 : (cur + 1) % count; }
int pl_prev(int count, int cur) { return count <= 0 ? -1 : (cur <= 0 ? count - 1 : cur - 1); }
bool pl_prev_restarts(uint32_t elapsed_ms) { return elapsed_ms > PL_RESTART_MS; }
