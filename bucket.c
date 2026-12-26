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

struct pair { const char *key; int value; };
struct bucket { struct pair *pair; size_t count, cap; };
struct map { struct bucket *bucket; size_t cap, count, prime; };

static const size_t primes[] = { 5, 11, 23, 53, 101, 211, 431, 863, 1741, 3491,
    6991, 14009, 28019, 56039, 112087, 224221, 448451, 896897 };
#define NPRIMES (sizeof primes / sizeof primes[0])

static struct pair *find(const struct map *m, const char *key) {
    if (m->cap == 0) return NULL;
    struct bucket *b = &m->bucket[hash(key) % m->cap];
    for (size_t i = 0; i < b->count; i++)
        if (strcmp(b->pair[i].key, key) == 0) return &b->pair[i];
    return NULL;
}

static int push(struct bucket *b, const char *key, int value) {
    if (b->count == b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 2;
        struct pair *p = realloc(b->pair, cap * sizeof *p);
        if (!p) return -1;
        b->pair = p;
        b->cap = cap;
    }
    b->pair[b->count++] = (struct pair){ key, value };
    return 0;
}

static void free_buckets(struct bucket *bucket, size_t cap) {
    for (size_t i = 0; i < cap; i++) free(bucket[i].pair);
    free(bucket);
}

static int resize(struct map *m, size_t prime) {
    size_t cap = primes[prime];
    struct bucket *bigger = calloc(cap, sizeof *bigger);
    if (!bigger) return -1;
    for (size_t i = 0; i < m->cap; i++)
        for (size_t j = 0; j < m->bucket[i].count; j++) {
            struct pair p = m->bucket[i].pair[j];
            if (push(&bigger[hash(p.key) % cap], p.key, p.value) != 0) {
                free_buckets(bigger, cap);
                return -1;
            }
        }
    free_buckets(m->bucket, m->cap);
    m->bucket = bigger;
    m->cap = cap;
    m->prime = prime;
    return 0;
}

int map_put(struct map *m, const char *key, int value) {
    struct pair *p = find(m, key);
    if (p) { p->value = value; return 0; }
    if (m->cap == 0 && resize(m, 0) != 0) return -1;
    if (push(&m->bucket[hash(key) % m->cap], key, value) != 0) return -1;
    m->count++;
    if (m->count * 100 >= m->cap * 77 && m->prime + 1 < NPRIMES) return resize(m, m->prime + 1);
    return 0;
}

int map_get(const struct map *m, const char *key, int *value) {
    struct pair *p = find(m, key);
    if (!p) return -1;
    *value = p->value;
    return 0;
}

int map_remove(struct map *m, const char *key) {
    struct pair *p = find(m, key);
    if (!p) return -1;
    struct bucket *b = &m->bucket[hash(key) % m->cap];
    *p = b->pair[--b->count];
    m->count--;
    if (m->prime > 0 && m->count * 10 <= m->cap) return resize(m, m->prime - 1);
    return 0;
}

void map_free(struct map *m) {
    free_buckets(m->bucket, m->cap);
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
