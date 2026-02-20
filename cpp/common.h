#ifndef COMMON_H
#define COMMON_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static uint32_t jenkins_hash(const char *key, int len) {
    uint32_t hash = 0;
    for (int i = 0; i < len; i++) {
        hash += (uint8_t)key[i];
        hash += hash << 10;
        hash ^= hash >> 6;
    }
    hash += hash << 3;
    hash ^= hash >> 11;
    hash += hash << 15;
    return hash;
}

struct DynArray {
    uint32_t *data;
    int count;
    int cap;
};

static void dynarray_init(DynArray *a) {
    a->data = NULL;
    a->count = 0;
    a->cap = 0;
}

static void dynarray_push(DynArray *a, uint32_t val) {
    if (a->count >= a->cap) {
        a->cap = a->cap == 0 ? 16 : a->cap * 2;
        a->data = (uint32_t *)realloc(a->data, a->cap * sizeof(uint32_t));
    }
    a->data[a->count++] = val;
}

static void dynarray_free(DynArray *a) {
    free(a->data);
    a->data = NULL;
    a->count = 0;
    a->cap = 0;
}

static void swap_u32(uint32_t *a, uint32_t *b) {
    uint32_t t = *a; *a = *b; *b = t;
}

static int partition_u32(uint32_t *arr, int lo, int hi) {
    uint32_t pivot = arr[hi];
    int i = lo - 1;
    for (int j = lo; j < hi; j++) {
        if (arr[j] <= pivot) {
            i++;
            swap_u32(&arr[i], &arr[j]);
        }
    }
    swap_u32(&arr[i + 1], &arr[hi]);
    return i + 1;
}

static void quicksort_u32(uint32_t *arr, int lo, int hi) {
    if (lo < hi) {
        int p = partition_u32(arr, lo, hi);
        quicksort_u32(arr, lo, p - 1);
        quicksort_u32(arr, p + 1, hi);
    }
}

struct StrBuf {
    char *data;
    int len;
    int cap;
};

static void strbuf_init(StrBuf *s) {
    s->data = NULL;
    s->len = 0;
    s->cap = 0;
}

static void strbuf_append(StrBuf *s, const char *str, int slen) {
    if (s->len + slen >= s->cap) {
        s->cap = (s->len + slen + 1) * 2;
        s->data = (char *)realloc(s->data, s->cap);
    }
    memcpy(s->data + s->len, str, slen);
    s->len += slen;
    s->data[s->len] = '\0';
}

static void strbuf_free(StrBuf *s) {
    free(s->data);
    s->data = NULL;
    s->len = 0;
    s->cap = 0;
}

struct HTEntry {
    char *key;
    int key_len;
    int value;
    HTEntry *next;
};

struct HashTable {
    HTEntry **buckets;
    int num_buckets;
    int count;
};

static void ht_init(HashTable *ht, int nbuckets) {
    ht->num_buckets = nbuckets;
    ht->count = 0;
    ht->buckets = (HTEntry **)calloc(nbuckets, sizeof(HTEntry *));
}

static int ht_bucket(HashTable *ht, const char *key, int key_len) {
    return jenkins_hash(key, key_len) % ht->num_buckets;
}

static HTEntry *ht_find(HashTable *ht, const char *key, int key_len) {
    int b = ht_bucket(ht, key, key_len);
    HTEntry *e = ht->buckets[b];
    while (e) {
        if (e->key_len == key_len && memcmp(e->key, key, key_len) == 0)
            return e;
        e = e->next;
    }
    return NULL;
}

static int ht_get_or_insert(HashTable *ht, const char *key, int key_len, int default_val) {
    HTEntry *e = ht_find(ht, key, key_len);
    if (e) return e->value;

    int b = ht_bucket(ht, key, key_len);
    e = (HTEntry *)malloc(sizeof(HTEntry));
    e->key = (char *)malloc(key_len + 1);
    memcpy(e->key, key, key_len);
    e->key[key_len] = '\0';
    e->key_len = key_len;
    e->value = default_val;
    e->next = ht->buckets[b];
    ht->buckets[b] = e;
    ht->count++;
    return default_val;
}

static void ht_set(HashTable *ht, const char *key, int key_len, int value) {
    HTEntry *e = ht_find(ht, key, key_len);
    if (e) {
        e->value = value;
        return;
    }
    int b = ht_bucket(ht, key, key_len);
    e = (HTEntry *)malloc(sizeof(HTEntry));
    e->key = (char *)malloc(key_len + 1);
    memcpy(e->key, key, key_len);
    e->key[key_len] = '\0';
    e->key_len = key_len;
    e->value = value;
    e->next = ht->buckets[b];
    ht->buckets[b] = e;
    ht->count++;
}

static void ht_free(HashTable *ht) {
    for (int i = 0; i < ht->num_buckets; i++) {
        HTEntry *e = ht->buckets[i];
        while (e) {
            HTEntry *next = e->next;
            free(e->key);
            free(e);
            e = next;
        }
    }
    free(ht->buckets);
    ht->buckets = NULL;
    ht->count = 0;
}

struct FlatEntry {
    char *key;
    int key_len;
    int value;
};

static FlatEntry *ht_flatten(HashTable *ht, int *out_count) {
    FlatEntry *arr = (FlatEntry *)malloc(ht->count * sizeof(FlatEntry));
    int idx = 0;
    for (int b = 0; b < ht->num_buckets; b++) {
        HTEntry *e = ht->buckets[b];
        while (e) {
            arr[idx].key = e->key;
            arr[idx].key_len = e->key_len;
            arr[idx].value = e->value;
            idx++;
            e = e->next;
        }
    }
    *out_count = idx;
    return arr;
}

static int flat_cmp_key(const void *a, const void *b) {
    const FlatEntry *fa = (const FlatEntry *)a;
    const FlatEntry *fb = (const FlatEntry *)b;
    return strcmp(fa->key, fb->key);
}

static const char SIDX_MAGIC[4] = {'S', 'I', 'D', 'X'};
static const uint32_t SIDX_VERSION = 1;

struct SidxHeader {
    char magic[4];
    uint32_t version;
    uint32_t num_terms;
    uint32_t num_docs;
    uint64_t dict_offset;
    uint64_t postings_offset;
    uint64_t forward_offset;
};

static char *read_entire_file(const char *path, long *out_size) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)malloc(sz + 1);
    fread(buf, 1, sz, f);
    buf[sz] = '\0';
    fclose(f);
    if (out_size) *out_size = sz;
    return buf;
}

static void intersect_postings(const uint32_t *a, int na, const uint32_t *b, int nb,
                               DynArray *result) {
    int i = 0, j = 0;
    while (i < na && j < nb) {
        if (a[i] == b[j]) {
            dynarray_push(result, a[i]);
            i++; j++;
        } else if (a[i] < b[j]) {
            i++;
        } else {
            j++;
        }
    }
}

static void union_postings(const uint32_t *a, int na, const uint32_t *b, int nb,
                           DynArray *result) {
    int i = 0, j = 0;
    while (i < na && j < nb) {
        if (a[i] == b[j]) {
            dynarray_push(result, a[i]);
            i++; j++;
        } else if (a[i] < b[j]) {
            dynarray_push(result, a[i]);
            i++;
        } else {
            dynarray_push(result, b[j]);
            j++;
        }
    }
    while (i < na) dynarray_push(result, a[i++]);
    while (j < nb) dynarray_push(result, b[j++]);
}

static void diff_postings(const uint32_t *a, int na, const uint32_t *b, int nb,
                          DynArray *result) {
    int i = 0, j = 0;
    while (i < na && j < nb) {
        if (a[i] == b[j]) {
            i++; j++;
        } else if (a[i] < b[j]) {
            dynarray_push(result, a[i]);
            i++;
        } else {
            j++;
        }
    }
    while (i < na) dynarray_push(result, a[i++]);
}

#endif
