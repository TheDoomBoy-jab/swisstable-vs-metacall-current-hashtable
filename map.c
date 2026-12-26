#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint64_t hash(const char *s)
{
    uint64_t h = 5381;
    while (*s)
        h = h * 33 + (unsigned char)*s++;
    return h * 0x9E3779B97F4A7C15ULL;
}

enum { EMPTY = 0, DELETED = 1 };

struct slot { const char *key; int value; };

struct map {
    uint8_t *tag;
    struct slot *slot;
    size_t cap, count, used;
};

static uint8_t tag_of(uint64_t h) { return 0x80 | (h >> 57); }

static size_t find(const struct map *m, const char *key)
{
    if (m->cap == 0) return SIZE_MAX;
    uint64_t h = hash(key);
    size_t i = (h >> 32) & (m->cap - 1);
    while (m->tag[i] != EMPTY) {
        if (m->tag[i] == tag_of(h) && strcmp(m->slot[i].key, key) == 0)
            return i;
        i = (i + 1) & (m->cap - 1);
    }
    return SIZE_MAX;
}

static void place(struct map *m, const char *key, int value)
{
    uint64_t h = hash(key);
    size_t i = (h >> 32) & (m->cap - 1);
    while (m->tag[i] > DELETED)
        i = (i + 1) & (m->cap - 1);
    if (m->tag[i] == EMPTY) m->used++;
    m->tag[i] = tag_of(h);
    m->slot[i] = (struct slot){ key, value };
    m->count++;
}

static int grow(struct map *m)
{
    struct map bigger = { 0 };
    bigger.cap = 8;
    while ((m->count + 1) * 2 > bigger.cap) bigger.cap *= 2;
    bigger.tag = calloc(bigger.cap, 1);
    bigger.slot = calloc(bigger.cap, sizeof *bigger.slot);
    if (!bigger.tag || !bigger.slot) { free(bigger.tag); free(bigger.slot); return -1; }
    for (size_t i = 0; i < m->cap; i++)
        if (m->tag[i] > DELETED)
            place(&bigger, m->slot[i].key, m->slot[i].value);
    free(m->tag);
    free(m->slot);
    *m = bigger;
    return 0;
}

int map_put(struct map *m, const char *key, int value)
{
    size_t i = find(m, key);
    if (i != SIZE_MAX) { m->slot[i].value = value; return 0; }
    if ((m->used + 1) * 4 > m->cap * 3 && grow(m) != 0) return -1;
    place(m, key, value);
    return 0;
}

int map_get(const struct map *m, const char *key, int *value)
{
    size_t i = find(m, key);
    if (i == SIZE_MAX) return -1;
    *value = m->slot[i].value;
    return 0;
}

int map_remove(struct map *m, const char *key)
{
    size_t i = find(m, key);
    if (i == SIZE_MAX) return -1;
    m->tag[i] = DELETED;
    m->count--;
    return 0;
}

void map_free(struct map *m)
{
    free(m->tag);
    free(m->slot);
    *m = (struct map){ 0 };
}

#define N 100000

int main(void)
{
    static char names[N][16];
    struct map m = { 0 };
    int v;
    long sum = 0;
    for (int i = 0; i < N; i++) snprintf(names[i], sizeof names[i], "fn%d", i);

    clock_t start = clock();
    for (int i = 0; i < N; i++) map_put(&m, names[i], i);
    clock_t mid = clock();
    for (int i = 0; i < N; i++) if (map_get(&m, names[i], &v) == 0) sum += v;
    clock_t end = clock();

    printf("insert %.1f ms, lookup %.1f ms (sum %ld)\n",
           1000.0 * (mid - start) / CLOCKS_PER_SEC,
           1000.0 * (end - mid) / CLOCKS_PER_SEC, sum);
    map_free(&m);
    return 0;
}
