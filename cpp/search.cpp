#include "common.h"
#include <dirent.h>

static int is_consonant_s(const char *w, int i)
{
    char c = w[i];
    if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u')
        return 0;
    if (c == 'y')
        return (i == 0) ? 1 : !is_consonant_s(w, i - 1);
    return 1;
}

static int measure_s(const char *w, int len)
{
    int n = 0, i = 0;
    while (i < len && is_consonant_s(w, i))
        i++;
    if (i >= len)
        return 0;
    while (i < len)
    {
        while (i < len && !is_consonant_s(w, i))
            i++;
        n++;
        while (i < len && is_consonant_s(w, i))
            i++;
    }
    return n;
}

static int has_vowel_s(const char *w, int len)
{
    for (int i = 0; i < len; i++)
        if (!is_consonant_s(w, i))
            return 1;
    return 0;
}

static int ends_double_c(const char *w, int len)
{
    if (len < 2)
        return 0;
    return (w[len - 1] == w[len - 2]) && is_consonant_s(w, len - 1);
}

static int ends_cvc_s(const char *w, int len)
{
    if (len < 3)
        return 0;
    char c = w[len - 1];
    if (c == 'w' || c == 'x' || c == 'y')
        return 0;
    return is_consonant_s(w, len - 1) && !is_consonant_s(w, len - 2) && is_consonant_s(w, len - 3);
}

static int endswith(const char *w, int len, const char *s)
{
    int sl = (int)strlen(s);
    return (sl <= len) && (memcmp(w + len - sl, s, sl) == 0);
}

static void stem_query_term(char *w)
{
    int len = (int)strlen(w);
    if (len <= 2)
        return;

    if (endswith(w, len, "sses"))
    {
        len -= 2;
        w[len] = 0;
    }
    else if (endswith(w, len, "ies"))
    {
        len -= 2;
        w[len] = 0;
    }
    else if (!endswith(w, len, "ss") && endswith(w, len, "s"))
    {
        len--;
        w[len] = 0;
    }

    if (endswith(w, len, "eed"))
    {
        if (measure_s(w, len - 3) > 0)
        {
            len--;
            w[len] = 0;
        }
    }
    else
    {
        int did = 0;
        if (endswith(w, len, "ed") && has_vowel_s(w, len - 2))
        {
            len -= 2;
            w[len] = 0;
            did = 1;
        }
        else if (endswith(w, len, "ing") && has_vowel_s(w, len - 3))
        {
            len -= 3;
            w[len] = 0;
            did = 1;
        }
        if (did)
        {
            if (endswith(w, len, "at") || endswith(w, len, "bl") || endswith(w, len, "iz"))
            {
                w[len] = 'e';
                len++;
                w[len] = 0;
            }
            else if (ends_double_c(w, len) && w[len - 1] != 'l' && w[len - 1] != 's' && w[len - 1] != 'z')
            {
                len--;
                w[len] = 0;
            }
            else if (measure_s(w, len) == 1 && ends_cvc_s(w, len))
            {
                w[len] = 'e';
                len++;
                w[len] = 0;
            }
        }
    }

    if (len > 1 && w[len - 1] == 'y' && has_vowel_s(w, len - 1))
        w[len - 1] = 'i';

    struct
    {
        const char *f;
        const char *t;
    } r2[] = {
        {"ational", "ate"},
        {"tional", "tion"},
        {"enci", "ence"},
        {"anci", "ance"},
        {"izer", "ize"},
        {"abli", "able"},
        {"alli", "al"},
        {"entli", "ent"},
        {"eli", "e"},
        {"ousli", "ous"},
        {"ization", "ize"},
        {"ation", "ate"},
        {"ator", "ate"},
        {"alism", "al"},
        {"iveness", "ive"},
        {"fulness", "ful"},
        {"ousness", "ous"},
        {"aliti", "al"},
        {"iviti", "ive"},
        {"biliti", "ble"},
        {"logi", "log"},
    };
    for (int i = 0; i < 21; i++)
    {
        int fl = (int)strlen(r2[i].f);
        if (endswith(w, len, r2[i].f) && measure_s(w, len - fl) > 0)
        {
            int tl = (int)strlen(r2[i].t);
            memcpy(w + len - fl, r2[i].t, tl);
            len = len - fl + tl;
            w[len] = 0;
            break;
        }
    }

    struct
    {
        const char *f;
        const char *t;
    } r3[] = {
        {"icate", "ic"},
        {"ative", ""},
        {"alize", "al"},
        {"iciti", "ic"},
        {"ical", "ic"},
        {"ful", ""},
        {"ness", ""},
    };
    for (int i = 0; i < 7; i++)
    {
        int fl = (int)strlen(r3[i].f);
        if (endswith(w, len, r3[i].f) && measure_s(w, len - fl) > 0)
        {
            int tl = (int)strlen(r3[i].t);
            memcpy(w + len - fl, r3[i].t, tl);
            len = len - fl + tl;
            w[len] = 0;
            break;
        }
    }

    const char *s4[] = {"al", "ance", "ence", "er", "ic", "able", "ible", "ant", "ement",
                        "ment", "ent", "ion", "ou", "ism", "ate", "iti", "ous", "ive", "ize"};
    for (int i = 0; i < 19; i++)
    {
        int sl = (int)strlen(s4[i]);
        if (endswith(w, len, s4[i]))
        {
            int base = len - sl;
            if (strcmp(s4[i], "ion") == 0)
            {
                if (base > 0 && (w[base - 1] == 's' || w[base - 1] == 't') && measure_s(w, base) > 1)
                {
                    len = base;
                    w[len] = 0;
                }
            }
            else if (measure_s(w, base) > 1)
            {
                len = base;
                w[len] = 0;
            }
            break;
        }
    }

    if (w[len - 1] == 'e')
    {
        int b = len - 1;
        if (measure_s(w, b) > 1)
        {
            len = b;
            w[len] = 0;
        }
        else if (measure_s(w, b) == 1 && !ends_cvc_s(w, b))
        {
            len = b;
            w[len] = 0;
        }
    }
    if (measure_s(w, len) > 1 && ends_double_c(w, len) && w[len - 1] == 'l')
    {
        len--;
        w[len] = 0;
    }
}

struct LoadedIndex
{
    char *file_data;
    long file_size;
    SidxHeader hdr;

    struct DictEntry
    {
        char *term;
        int term_len;
        uint32_t hash;
        uint32_t df;
        uint64_t posting_offset;
    } *dict;

    struct FwdEntry
    {
        char *title;
        char *url;
    } *forward;

    HashTable term_ht;
};

static int load_index(LoadedIndex *idx, const char *path)
{
    idx->file_data = read_entire_file(path, &idx->file_size);
    if (!idx->file_data)
        return -1;

    char *p = idx->file_data;
    memcpy(&idx->hdr, p, sizeof(SidxHeader));
    if (memcmp(idx->hdr.magic, SIDX_MAGIC, 4) != 0)
    {
        fprintf(stderr, "Invalid index file (bad magic)\n");
        return -1;
    }

    idx->dict = (LoadedIndex::DictEntry *)malloc(
        idx->hdr.num_terms * sizeof(LoadedIndex::DictEntry));

    ht_init(&idx->term_ht, 131071);

    p = idx->file_data + idx->hdr.dict_offset;
    for (uint32_t i = 0; i < idx->hdr.num_terms; i++)
    {
        uint16_t tlen;
        memcpy(&tlen, p, 2);
        p += 2;

        idx->dict[i].term = (char *)malloc(tlen + 1);
        memcpy(idx->dict[i].term, p, tlen);
        idx->dict[i].term[tlen] = '\0';
        idx->dict[i].term_len = tlen;
        p += tlen;

        memcpy(&idx->dict[i].hash, p, 4);
        p += 4;
        memcpy(&idx->dict[i].df, p, 4);
        p += 4;
        memcpy(&idx->dict[i].posting_offset, p, 8);
        p += 8;

        ht_set(&idx->term_ht, idx->dict[i].term, tlen, (int)i);
    }

    idx->forward = (LoadedIndex::FwdEntry *)calloc(
        idx->hdr.num_docs, sizeof(LoadedIndex::FwdEntry));

    p = idx->file_data + idx->hdr.forward_offset;
    for (uint32_t i = 0; i < idx->hdr.num_docs; i++)
    {
        uint32_t doc_id;
        memcpy(&doc_id, p, 4);
        p += 4;

        uint16_t ulen;
        memcpy(&ulen, p, 2);
        p += 2;
        idx->forward[doc_id].url = (char *)malloc(ulen + 1);
        memcpy(idx->forward[doc_id].url, p, ulen);
        idx->forward[doc_id].url[ulen] = '\0';
        p += ulen;

        uint16_t tlen;
        memcpy(&tlen, p, 2);
        p += 2;
        idx->forward[doc_id].title = (char *)malloc(tlen + 1);
        memcpy(idx->forward[doc_id].title, p, tlen);
        idx->forward[doc_id].title[tlen] = '\0';
        p += tlen;
    }

    return 0;
}

static void get_posting_list(LoadedIndex *idx, int term_idx, uint32_t **out, int *out_count)
{
    uint64_t off = idx->dict[term_idx].posting_offset;
    char *p = idx->file_data + off;
    uint32_t cnt;
    memcpy(&cnt, p, 4);
    p += 4;
    *out = (uint32_t *)p;
    *out_count = (int)cnt;
}

struct QueryParser
{
    const char *input;
    int pos;
    int len;
    LoadedIndex *idx;
    uint32_t num_docs;
};

static void skip_spaces(QueryParser *qp)
{
    while (qp->pos < qp->len && qp->input[qp->pos] == ' ')
        qp->pos++;
}

static DynArray parse_or_expr(QueryParser *qp);
static DynArray parse_and_expr(QueryParser *qp);
static DynArray parse_not_expr(QueryParser *qp);
static DynArray parse_atom(QueryParser *qp);

static DynArray parse_or_expr(QueryParser *qp)
{
    DynArray left = parse_and_expr(qp);
    while (1)
    {
        skip_spaces(qp);
        if (qp->pos + 1 < qp->len && qp->input[qp->pos] == '|' && qp->input[qp->pos + 1] == '|')
        {
            qp->pos += 2;
            DynArray right = parse_and_expr(qp);
            DynArray merged;
            dynarray_init(&merged);
            union_postings(left.data, left.count, right.data, right.count, &merged);
            dynarray_free(&left);
            dynarray_free(&right);
            left = merged;
        }
        else
        {
            break;
        }
    }
    return left;
}

static DynArray parse_and_expr(QueryParser *qp)
{
    DynArray left = parse_not_expr(qp);
    while (1)
    {
        skip_spaces(qp);
        if (qp->pos >= qp->len)
            break;
        char c = qp->input[qp->pos];

        int is_and = 0;
        if (qp->pos + 1 < qp->len && c == '&' && qp->input[qp->pos + 1] == '&')
        {
            qp->pos += 2;
            is_and = 1;
        }
        else if (c != '|' && c != ')' && c != '\0')
        {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '!' || c == '(')
            {
                is_and = 1;
            }
        }

        if (!is_and)
            break;

        DynArray right = parse_not_expr(qp);
        DynArray merged;
        dynarray_init(&merged);
        intersect_postings(left.data, left.count, right.data, right.count, &merged);
        dynarray_free(&left);
        dynarray_free(&right);
        left = merged;
    }
    return left;
}

static DynArray parse_not_expr(QueryParser *qp)
{
    skip_spaces(qp);
    if (qp->pos < qp->len && qp->input[qp->pos] == '!')
    {
        qp->pos++;
        DynArray inner = parse_atom(qp);

        DynArray all;
        dynarray_init(&all);
        for (uint32_t i = 0; i < qp->num_docs; i++)
            dynarray_push(&all, i);

        DynArray result;
        dynarray_init(&result);
        diff_postings(all.data, all.count, inner.data, inner.count, &result);
        dynarray_free(&all);
        dynarray_free(&inner);
        return result;
    }
    return parse_atom(qp);
}

static DynArray parse_atom(QueryParser *qp)
{
    skip_spaces(qp);
    DynArray result;
    dynarray_init(&result);

    if (qp->pos >= qp->len)
        return result;

    if (qp->input[qp->pos] == '(')
    {
        qp->pos++;
        result = parse_or_expr(qp);
        skip_spaces(qp);
        if (qp->pos < qp->len && qp->input[qp->pos] == ')')
            qp->pos++;
        return result;
    }

    char term[256];
    int tlen = 0;
    while (qp->pos < qp->len)
    {
        char c = qp->input[qp->pos];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-')
        {
            if (tlen < 255)
            {
                term[tlen++] = (c >= 'A' && c <= 'Z') ? c + 32 : c;
            }
            qp->pos++;
        }
        else
        {
            break;
        }
    }
    term[tlen] = '\0';

    if (tlen < 2)
        return result;

    stem_query_term(term);
    tlen = (int)strlen(term);
    if (tlen < 2)
        return result;

    HTEntry *entry = ht_find(&qp->idx->term_ht, term, tlen);
    if (!entry)
        return result;

    int tidx = entry->value;
    uint32_t *postings;
    int pcount;
    get_posting_list(qp->idx, tidx, &postings, &pcount);

    for (int i = 0; i < pcount; i++)
        dynarray_push(&result, postings[i]);

    return result;
}

static DynArray execute_query(LoadedIndex *idx, const char *query)
{
    QueryParser qp;
    qp.input = query;
    qp.pos = 0;
    qp.len = (int)strlen(query);
    qp.idx = idx;
    qp.num_docs = idx->hdr.num_docs;
    return parse_or_expr(&qp);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: %s <index.sidx> [--limit N] [--offset N]\n", argv[0]);
        return 1;
    }

    int limit = 50;
    int offset = 0;
    for (int i = 2; i < argc; i++)
    {
        if (strcmp(argv[i], "--limit") == 0 && i + 1 < argc)
        {
            limit = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--offset") == 0 && i + 1 < argc)
        {
            offset = atoi(argv[++i]);
        }
    }

    LoadedIndex idx;
    fprintf(stderr, "Loading index from %s...\n", argv[1]);
    if (load_index(&idx, argv[1]) != 0)
    {
        fprintf(stderr, "Failed to load index\n");
        return 1;
    }
    fprintf(stderr, "Loaded: %u terms, %u docs\n", idx.hdr.num_terms, idx.hdr.num_docs);

    char line[4096];
    while (fgets(line, sizeof(line), stdin))
    {
        int ll = (int)strlen(line);
        if (ll > 0 && line[ll - 1] == '\n')
            line[--ll] = '\0';
        if (ll == 0)
            continue;

        DynArray results = execute_query(&idx, line);

        int start = offset;
        int end = results.count;
        if (start > end)
            start = end;
        if (limit > 0 && end - start > limit)
            end = start + limit;

        printf("QUERY: %s\n", line);
        printf("RESULTS: %d total\n", results.count);
        for (int i = start; i < end; i++)
        {
            uint32_t did = results.data[i];
            if (did < idx.hdr.num_docs)
            {
                printf("%s\t%s\n",
                       idx.forward[did].title ? idx.forward[did].title : "",
                       idx.forward[did].url ? idx.forward[did].url : "");
            }
        }
        printf("\n");
        fflush(stdout);

        dynarray_free(&results);
    }

    return 0;
}
