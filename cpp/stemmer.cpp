#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>

static const int MAX_WORD = 256;
static const int MAX_LINE = 512;

static int is_consonant(const char *w, int i) {
    char c = w[i];
    if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u') return 0;
    if (c == 'y') {
        if (i == 0) return 1;
        return !is_consonant(w, i - 1);
    }
    return 1;
}

static int measure(const char *w, int len) {
    int n = 0;
    int i = 0;
    while (i < len && is_consonant(w, i)) i++;
    if (i >= len) return 0;
    while (i < len) {
        while (i < len && !is_consonant(w, i)) i++;
        n++;
        while (i < len && is_consonant(w, i)) i++;
    }
    return n;
}

static int has_vowel(const char *w, int len) {
    for (int i = 0; i < len; i++) {
        if (!is_consonant(w, i)) return 1;
    }
    return 0;
}

static int ends_double_consonant(const char *w, int len) {
    if (len < 2) return 0;
    if (w[len - 1] != w[len - 2]) return 0;
    return is_consonant(w, len - 1);
}

static int ends_cvc(const char *w, int len) {
    if (len < 3) return 0;
    char c = w[len - 1];
    if (c == 'w' || c == 'x' || c == 'y') return 0;
    return is_consonant(w, len - 1) && !is_consonant(w, len - 2) &&
           is_consonant(w, len - 3);
}

static int ends_with(const char *w, int len, const char *suffix) {
    int slen = (int)strlen(suffix);
    if (slen > len) return 0;
    return memcmp(w + len - slen, suffix, slen) == 0;
}

static int replace_suffix(char *w, int *len, const char *from, const char *to) {
    int flen = (int)strlen(from);
    if (!ends_with(w, *len, from)) return 0;
    int base = *len - flen;
    int tlen = (int)strlen(to);
    memcpy(w + base, to, tlen);
    *len = base + tlen;
    w[*len] = '\0';
    return 1;
}

static void step1a(char *w, int *len) {
    if (ends_with(w, *len, "sses")) { *len -= 2; w[*len] = '\0'; }
    else if (ends_with(w, *len, "ies")) { *len -= 2; w[*len] = '\0'; }
    else if (!ends_with(w, *len, "ss") && ends_with(w, *len, "s")) { *len -= 1; w[*len] = '\0'; }
}

static void step1b(char *w, int *len) {
    if (ends_with(w, *len, "eed")) {
        int base = *len - 3;
        if (measure(w, base) > 0) { *len -= 1; w[*len] = '\0'; }
        return;
    }

    int did = 0;
    if (ends_with(w, *len, "ed")) {
        int base = *len - 2;
        if (has_vowel(w, base)) { *len = base; w[*len] = '\0'; did = 1; }
    } else if (ends_with(w, *len, "ing")) {
        int base = *len - 3;
        if (has_vowel(w, base)) { *len = base; w[*len] = '\0'; did = 1; }
    }

    if (did) {
        if (ends_with(w, *len, "at") || ends_with(w, *len, "bl") ||
            ends_with(w, *len, "iz")) {
            w[*len] = 'e'; *len += 1; w[*len] = '\0';
        } else if (ends_double_consonant(w, *len) && w[*len - 1] != 'l' &&
                   w[*len - 1] != 's' && w[*len - 1] != 'z') {
            *len -= 1; w[*len] = '\0';
        } else if (measure(w, *len) == 1 && ends_cvc(w, *len)) {
            w[*len] = 'e'; *len += 1; w[*len] = '\0';
        }
    }
}

static void step1c(char *w, int *len) {
    if (*len > 1 && w[*len - 1] == 'y' && has_vowel(w, *len - 1)) {
        w[*len - 1] = 'i';
    }
}

static void step2(char *w, int *len) {
    struct { const char *from; const char *to; } rules[] = {
        {"ational", "ate"}, {"tional", "tion"}, {"enci", "ence"},
        {"anci", "ance"}, {"izer", "ize"}, {"abli", "able"},
        {"alli", "al"}, {"entli", "ent"}, {"eli", "e"},
        {"ousli", "ous"}, {"ization", "ize"}, {"ation", "ate"},
        {"ator", "ate"}, {"alism", "al"}, {"iveness", "ive"},
        {"fulness", "ful"}, {"ousness", "ous"}, {"aliti", "al"},
        {"iviti", "ive"}, {"biliti", "ble"}, {"logi", "log"},
    };
    int nrules = sizeof(rules) / sizeof(rules[0]);

    for (int i = 0; i < nrules; i++) {
        int flen = (int)strlen(rules[i].from);
        if (ends_with(w, *len, rules[i].from)) {
            int base = *len - flen;
            if (measure(w, base) > 0) {
                replace_suffix(w, len, rules[i].from, rules[i].to);
            }
            return;
        }
    }
}

static void step3(char *w, int *len) {
    struct { const char *from; const char *to; } rules[] = {
        {"icate", "ic"}, {"ative", ""}, {"alize", "al"},
        {"iciti", "ic"}, {"ical", "ic"}, {"ful", ""},
        {"ness", ""},
    };
    int nrules = sizeof(rules) / sizeof(rules[0]);

    for (int i = 0; i < nrules; i++) {
        int flen = (int)strlen(rules[i].from);
        if (ends_with(w, *len, rules[i].from)) {
            int base = *len - flen;
            if (measure(w, base) > 0) {
                replace_suffix(w, len, rules[i].from, rules[i].to);
            }
            return;
        }
    }
}

static void step4(char *w, int *len) {
    const char *suffixes[] = {
        "al", "ance", "ence", "er", "ic", "able", "ible",
        "ant", "ement", "ment", "ent", "ion", "ou", "ism",
        "ate", "iti", "ous", "ive", "ize",
    };
    int ns = sizeof(suffixes) / sizeof(suffixes[0]);

    for (int i = 0; i < ns; i++) {
        int slen = (int)strlen(suffixes[i]);
        if (ends_with(w, *len, suffixes[i])) {
            int base = *len - slen;
            if (strcmp(suffixes[i], "ion") == 0) {
                if (base > 0 && (w[base - 1] == 's' || w[base - 1] == 't') &&
                    measure(w, base) > 1) {
                    *len = base; w[*len] = '\0';
                }
            } else if (measure(w, base) > 1) {
                *len = base; w[*len] = '\0';
            }
            return;
        }
    }
}

static void step5a(char *w, int *len) {
    if (w[*len - 1] == 'e') {
        int base = *len - 1;
        if (measure(w, base) > 1) {
            *len = base; w[*len] = '\0';
        } else if (measure(w, base) == 1 && !ends_cvc(w, base)) {
            *len = base; w[*len] = '\0';
        }
    }
}

static void step5b(char *w, int *len) {
    if (measure(w, *len) > 1 && ends_double_consonant(w, *len) &&
        w[*len - 1] == 'l') {
        *len -= 1; w[*len] = '\0';
    }
}

static void porter_stem(char *word) {
    int len = (int)strlen(word);
    if (len <= 2) return;

    step1a(word, &len);
    step1b(word, &len);
    step1c(word, &len);
    step2(word, &len);
    step3(word, &len);
    step4(word, &len);
    step5a(word, &len);
    step5b(word, &len);
}


static uint32_t jenkins_hash_s(const char *key, int len) {
    uint32_t h = 0;
    for (int i = 0; i < len; i++) {
        h += (uint8_t)key[i];
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

#define FREQ_HT_SIZE 524287

struct FreqNode {
    char *term;
    int count;
    FreqNode *next;
};

static FreqNode *freq_buckets[FREQ_HT_SIZE];
static int freq_count = 0;

static void add_term(const char *term) {
    int len = (int)strlen(term);
    uint32_t bucket = jenkins_hash_s(term, len) % FREQ_HT_SIZE;
    FreqNode *n = freq_buckets[bucket];
    while (n) {
        if (strcmp(n->term, term) == 0) {
            n->count++;
            return;
        }
        n = n->next;
    }
    n = (FreqNode *)malloc(sizeof(FreqNode));
    n->term = (char *)malloc(len + 1);
    memcpy(n->term, term, len + 1);
    n->count = 1;
    n->next = freq_buckets[bucket];
    freq_buckets[bucket] = n;
    freq_count++;
}

struct FlatFreq {
    char *term;
    int count;
};

static int flat_freq_cmp(const void *a, const void *b) {
    return ((const FlatFreq *)b)->count - ((const FlatFreq *)a)->count;
}

struct FileList {
    char **names;
    int count;
    int cap;
};

static void filelist_init(FileList *fl) {
    fl->names = NULL;
    fl->count = 0;
    fl->cap = 0;
}

static void filelist_add(FileList *fl, const char *name) {
    if (fl->count >= fl->cap) {
        fl->cap = fl->cap == 0 ? 256 : fl->cap * 2;
        fl->names = (char **)realloc(fl->names, fl->cap * sizeof(char *));
    }
    fl->names[fl->count] = (char *)malloc(strlen(name) + 1);
    strcpy(fl->names[fl->count], name);
    fl->count++;
}

static void filelist_free(FileList *fl) {
    for (int i = 0; i < fl->count; i++) free(fl->names[i]);
    free(fl->names);
}

static int str_cmp(const void *a, const void *b) {
    return strcmp(*(const char **)a, *(const char **)b);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <input_tokens_dir> <output_dir>\n", argv[0]);
        return 1;
    }

    const char *input_dir = argv[1];
    const char *output_dir = argv[2];

    char stemmed_dir[512];
    snprintf(stemmed_dir, sizeof(stemmed_dir), "%s/stemmed", output_dir);
    mkdir(output_dir, 0755);
    mkdir(stemmed_dir, 0755);

    FileList files;
    filelist_init(&files);

    DIR *d = opendir(input_dir);
    if (!d) {
        fprintf(stderr, "Cannot open directory: %s\n", input_dir);
        return 1;
    }
    struct dirent *entry;
    while ((entry = readdir(d)) != NULL) {
        int nlen = (int)strlen(entry->d_name);
        if (nlen > 4 && strcmp(entry->d_name + nlen - 4, ".tok") == 0) {
            char full[1024];
            snprintf(full, sizeof(full), "%s/%s", input_dir, entry->d_name);
            filelist_add(&files, full);
        }
    }
    closedir(d);

    qsort(files.names, files.count, sizeof(char *), str_cmp);

    long long total_tokens = 0;
    long long total_stemmed_len = 0;

    for (int fi = 0; fi < files.count; fi++) {
        FILE *fp = fopen(files.names[fi], "r");
        if (!fp) continue;

        const char *basename = strrchr(files.names[fi], '/');
        basename = basename ? basename + 1 : files.names[fi];
        char outname[1024];
        int blen = (int)strlen(basename);
        snprintf(outname, sizeof(outname), "%s/", stemmed_dir);
        int olen = (int)strlen(outname);
        memcpy(outname + olen, basename, blen - 4);
        memcpy(outname + olen + blen - 4, ".stm", 4);
        outname[olen + blen] = '\0';

        FILE *out = fopen(outname, "w");

        char line[MAX_LINE];
        while (fgets(line, MAX_LINE, fp)) {
            int ll = (int)strlen(line);
            if (ll > 0 && line[ll - 1] == '\n') line[--ll] = '\0';
            if (ll == 0) continue;

            char word[MAX_WORD];
            strncpy(word, line, MAX_WORD - 1);
            word[MAX_WORD - 1] = '\0';

            porter_stem(word);

            int wl = (int)strlen(word);
            if (wl >= 2) {
                fprintf(out, "%s\n", word);
                add_term(word);
                total_tokens++;
                total_stemmed_len += wl;
            }
        }

        fclose(fp);
        fclose(out);

        if ((fi + 1) % 1000 == 0 || fi + 1 == files.count) {
            fprintf(stderr, "\rStemmed %d/%d files", fi + 1, files.count);
        }
    }
    fprintf(stderr, "\n");

    FlatFreq *flat = (FlatFreq *)malloc(freq_count * sizeof(FlatFreq));
    int fi2 = 0;
    for (int b = 0; b < FREQ_HT_SIZE; b++) {
        FreqNode *n = freq_buckets[b];
        while (n) {
            flat[fi2].term = n->term;
            flat[fi2].count = n->count;
            fi2++;
            n = n->next;
        }
    }
    qsort(flat, freq_count, sizeof(FlatFreq), flat_freq_cmp);

    char freq_path[512];
    snprintf(freq_path, sizeof(freq_path), "%s/freq_stemmed.txt", output_dir);
    FILE *fout = fopen(freq_path, "w");
    for (int i = 0; i < freq_count; i++) {
        fprintf(fout, "%s\t%d\n", flat[i].term, flat[i].count);
    }
    fclose(fout);
    free(flat);

    double avg_len = total_tokens > 0 ? (double)total_stemmed_len / total_tokens : 0;
    char stats_path[512];
    snprintf(stats_path, sizeof(stats_path), "%s/stats_stemmed.txt", output_dir);
    FILE *sout = fopen(stats_path, "w");
    fprintf(sout, "Files:              %d\n", files.count);
    fprintf(sout, "Total stems:        %lld\n", total_tokens);
    fprintf(sout, "Unique stems:       %d\n", freq_count);
    fprintf(sout, "Average stem len:   %.2f\n", avg_len);
    fclose(sout);

    printf("Files:              %d\n", files.count);
    printf("Total stems:        %lld\n", total_tokens);
    printf("Unique stems:       %d\n", freq_count);
    printf("Average stem len:   %.2f\n", avg_len);

    filelist_free(&files);
    return 0;
}
