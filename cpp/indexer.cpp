#include "common.h"
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>

static const int MAX_LINE = 4096;
static const int HT_BUCKETS = 131071;

struct DocInfo {
    char *title;
    char *url;
};

struct TermPostings {
    char *term;
    int term_len;
    DynArray doc_ids;
};

static TermPostings *g_postings = NULL;

static int sort_idx_cmp(const void *a, const void *b) {
    int ia = *(const int *)a, ib = *(const int *)b;
    return strcmp(g_postings[ia].term, g_postings[ib].term);
}

struct FileList {
    char **paths;
    int count;
    int cap;
};

static void fl_init(FileList *fl) {
    fl->paths = NULL; fl->count = 0; fl->cap = 0;
}

static void fl_add(FileList *fl, const char *path) {
    if (fl->count >= fl->cap) {
        fl->cap = fl->cap == 0 ? 256 : fl->cap * 2;
        fl->paths = (char **)realloc(fl->paths, fl->cap * sizeof(char *));
    }
    fl->paths[fl->count] = (char *)malloc(strlen(path) + 1);
    strcpy(fl->paths[fl->count], path);
    fl->count++;
}

static void fl_free(FileList *fl) {
    for (int i = 0; i < fl->count; i++) free(fl->paths[i]);
    free(fl->paths);
}

static int fl_cmp(const void *a, const void *b) {
    return strcmp(*(const char **)a, *(const char **)b);
}

static void fl_sort(FileList *fl) {
    qsort(fl->paths, fl->count, sizeof(char *), fl_cmp);
}

static void fl_list(FileList *fl, const char *dir, const char *ext) {
    DIR *d = opendir(dir);
    if (!d) return;
    int ext_len = (int)strlen(ext);
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        int nlen = (int)strlen(e->d_name);
        if (nlen > ext_len && strcmp(e->d_name + nlen - ext_len, ext) == 0) {
            char full[2048];
            snprintf(full, sizeof(full), "%s/%s", dir, e->d_name);
            fl_add(fl, full);
        }
    }
    closedir(d);
    fl_sort(fl);
}

static void read_doc_meta(const char *txt_path, char *title, int tsz, char *url, int usz) {
    title[0] = '\0';
    url[0] = '\0';
    FILE *f = fopen(txt_path, "r");
    if (!f) return;
    if (fgets(title, tsz, f)) {
        int tl = (int)strlen(title);
        if (tl > 0 && title[tl - 1] == '\n') title[tl - 1] = '\0';
    }
    if (fgets(url, usz, f)) {
        int ul = (int)strlen(url);
        if (ul > 0 && url[ul - 1] == '\n') url[ul - 1] = '\0';
    }
    fclose(f);
}

int main(int argc, char *argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <stemmed_dir> <text_dir> <output.sidx>\n", argv[0]);
        return 1;
    }

    const char *stemmed_dir = argv[1];
    const char *text_dir = argv[2];
    const char *output_path = argv[3];

    clock_t t_start = clock();

    FileList stm_files, txt_files;
    fl_init(&stm_files);
    fl_init(&txt_files);
    fl_list(&stm_files, stemmed_dir, ".stm");
    fl_list(&txt_files, text_dir, ".txt");

    int num_docs = stm_files.count;
    if (num_docs == 0) {
        fprintf(stderr, "No .stm files found in %s\n", stemmed_dir);
        return 1;
    }
    fprintf(stderr, "Found %d stemmed files, %d text files\n", num_docs, txt_files.count);

    HashTable term_ht;
    ht_init(&term_ht, HT_BUCKETS);

    int postings_cap = 4096;
    int postings_count = 0;
    TermPostings *postings = (TermPostings *)malloc(postings_cap * sizeof(TermPostings));

    DocInfo *docs = (DocInfo *)calloc(num_docs, sizeof(DocInfo));

    for (int di = 0; di < num_docs; di++) {
        if (di < txt_files.count) {
            char title[2048], url[2048];
            read_doc_meta(txt_files.paths[di], title, sizeof(title), url, sizeof(url));
            docs[di].title = (char *)malloc(strlen(title) + 1);
            strcpy(docs[di].title, title);
            docs[di].url = (char *)malloc(strlen(url) + 1);
            strcpy(docs[di].url, url);
        } else {
            docs[di].title = (char *)malloc(1);
            docs[di].title[0] = '\0';
            docs[di].url = (char *)malloc(1);
            docs[di].url[0] = '\0';
        }

        FILE *fp = fopen(stm_files.paths[di], "r");
        if (!fp) continue;

        HashTable seen;
        ht_init(&seen, 1024);

        char line[MAX_LINE];
        while (fgets(line, MAX_LINE, fp)) {
            int ll = (int)strlen(line);
            if (ll > 0 && line[ll - 1] == '\n') line[--ll] = '\0';
            if (ll < 2) continue;

            if (ht_find(&seen, line, ll)) continue;
            ht_set(&seen, line, ll, 1);

            HTEntry *entry = ht_find(&term_ht, line, ll);
            int tid;
            if (entry) {
                tid = entry->value;
            } else {
                tid = postings_count;
                ht_set(&term_ht, line, ll, tid);

                if (postings_count >= postings_cap) {
                    postings_cap *= 2;
                    postings = (TermPostings *)realloc(postings, postings_cap * sizeof(TermPostings));
                }
                postings[postings_count].term = (char *)malloc(ll + 1);
                memcpy(postings[postings_count].term, line, ll + 1);
                postings[postings_count].term_len = ll;
                dynarray_init(&postings[postings_count].doc_ids);
                postings_count++;
            }
            dynarray_push(&postings[tid].doc_ids, (uint32_t)di);
        }

        ht_free(&seen);
        fclose(fp);

        if ((di + 1) % 1000 == 0 || di + 1 == num_docs) {
            fprintf(stderr, "\rIndexing %d/%d docs, %d terms", di + 1, num_docs, postings_count);
        }
    }
    fprintf(stderr, "\n");

    for (int i = 0; i < postings_count; i++) {
        DynArray *da = &postings[i].doc_ids;
        if (da->count > 1) {
            quicksort_u32(da->data, 0, da->count - 1);
        }
    }

    int *sorted_idx = (int *)malloc(postings_count * sizeof(int));
    for (int i = 0; i < postings_count; i++) sorted_idx[i] = i;

    g_postings = postings;
    qsort(sorted_idx, postings_count, sizeof(int), sort_idx_cmp);

    FILE *out = fopen(output_path, "wb");
    if (!out) {
        fprintf(stderr, "Cannot open %s for writing\n", output_path);
        return 1;
    }

    SidxHeader hdr;
    memcpy(hdr.magic, SIDX_MAGIC, 4);
    hdr.version = SIDX_VERSION;
    hdr.num_terms = postings_count;
    hdr.num_docs = num_docs;
    hdr.dict_offset = 0;
    hdr.postings_offset = 0;
    hdr.forward_offset = 0;

    fwrite(&hdr, sizeof(SidxHeader), 1, out);

    hdr.dict_offset = ftell(out);

    long dict_start = ftell(out);

    for (int si = 0; si < postings_count; si++) {
        int i = sorted_idx[si];
        uint16_t tlen = (uint16_t)postings[i].term_len;
        uint32_t hash = jenkins_hash(postings[i].term, postings[i].term_len);
        uint32_t df = postings[i].doc_ids.count;
        uint64_t poff = 0;

        fwrite(&tlen, 2, 1, out);
        fwrite(postings[i].term, 1, tlen, out);
        fwrite(&hash, 4, 1, out);
        fwrite(&df, 4, 1, out);
        fwrite(&poff, 8, 1, out);
    }

    hdr.postings_offset = ftell(out);

    uint64_t *actual_poff = (uint64_t *)malloc(postings_count * sizeof(uint64_t));
    for (int si = 0; si < postings_count; si++) {
        int i = sorted_idx[si];
        actual_poff[si] = ftell(out);
        uint32_t cnt = postings[i].doc_ids.count;
        fwrite(&cnt, 4, 1, out);
        fwrite(postings[i].doc_ids.data, 4, cnt, out);
    }

    hdr.forward_offset = ftell(out);
    for (int di = 0; di < num_docs; di++) {
        uint32_t doc_id = (uint32_t)di;
        fwrite(&doc_id, 4, 1, out);

        uint16_t ulen = (uint16_t)strlen(docs[di].url);
        fwrite(&ulen, 2, 1, out);
        fwrite(docs[di].url, 1, ulen, out);

        uint16_t tlen = (uint16_t)strlen(docs[di].title);
        fwrite(&tlen, 2, 1, out);
        fwrite(docs[di].title, 1, tlen, out);
    }

    fseek(out, 0, SEEK_SET);
    fwrite(&hdr, sizeof(SidxHeader), 1, out);

    fseek(out, dict_start, SEEK_SET);
    for (int si = 0; si < postings_count; si++) {
        int i = sorted_idx[si];
        uint16_t tlen = (uint16_t)postings[i].term_len;
        uint32_t hash = jenkins_hash(postings[i].term, postings[i].term_len);
        uint32_t df = postings[i].doc_ids.count;

        fwrite(&tlen, 2, 1, out);
        fwrite(postings[i].term, 1, tlen, out);
        fwrite(&hash, 4, 1, out);
        fwrite(&df, 4, 1, out);
        fwrite(&actual_poff[si], 8, 1, out);
    }

    fclose(out);

    clock_t t_end = clock();
    double elapsed = (double)(t_end - t_start) / CLOCKS_PER_SEC;

    printf("Documents:          %d\n", num_docs);
    printf("Unique terms:       %d\n", postings_count);

    long long total_term_len = 0;
    for (int i = 0; i < postings_count; i++)
        total_term_len += postings[i].term_len;
    printf("Avg term length:    %.2f\n",
           postings_count > 0 ? (double)total_term_len / postings_count : 0);
    printf("Index time:         %.2f sec\n", elapsed);
    printf("Per doc:            %.4f sec\n", num_docs > 0 ? elapsed / num_docs : 0);
    printf("Index file:         %s\n", output_path);

    free(actual_poff);
    free(sorted_idx);
    for (int i = 0; i < postings_count; i++) {
        free(postings[i].term);
        dynarray_free(&postings[i].doc_ids);
    }
    free(postings);
    for (int i = 0; i < num_docs; i++) {
        free(docs[i].title);
        free(docs[i].url);
    }
    free(docs);
    ht_free(&term_ht);
    fl_free(&stm_files);
    fl_free(&txt_files);

    return 0;
}
