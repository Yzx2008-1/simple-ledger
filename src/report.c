#include "report.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef struct
{
    char key[129];
    int64_t income, expense;
} Group;
typedef struct
{
    Group *rows;
    size_t count;
    int mode;
} Summary;
static int accumulate(const Record *r, void *context)
{
    Summary *s = context;
    char month[8];
    const char *key = "合计";
    if (s->mode == 1)
    {
        if (r->type)
            return 1;
        key = r->category;
    }
    if (s->mode == 2)
    {
        memcpy(month, r->date, 7);
        month[7] = 0;
        key = month;
    }
    if (s->mode == 3)
        key = r->member;
    size_t i;
    for (i = 0; i < s->count; i++)
        if (!strcmp(key, s->rows[i].key))
            break;
    if (i == s->count)
    {
        Group *p = realloc(s->rows, (s->count + 1) * sizeof *p);
        if (!p)
            return 0;
        s->rows = p;
        memset(&p[i], 0, sizeof p[i]);
        snprintf(p[i].key, sizeof p[i].key, "%s", key);
        s->count++;
    }
    int64_t *total = r->type ? &s->rows[i].income : &s->rows[i].expense;
    if (*total > INT64_MAX - r->cents)
        return 0;
    *total += r->cents;
    return 1;
}
static int by_amount(const void *a, const void *b)
{
    const Group *x = a, *y = b;
    return x->expense < y->expense ? 1 : x->expense > y->expense ? -1
                                                                 : strcmp(x->key, y->key);
}
static int by_key(const void *a, const void *b) { return strcmp(((const Group *)a)->key, ((const Group *)b)->key); }
int report_show(Database *db, const Filter *filter, int mode)
{
    Summary s = {NULL, 0, mode};
    int ok = db_list(db, filter, accumulate, &s);
    if (ok)
    {
        if (s.count > 1)
            qsort(s.rows, s.count, sizeof *s.rows, mode == 1 ? by_amount : by_key);
        if (!s.count)
            puts("无匹配记录，收入 0.00，支出 0.00，结余 0.00");
        for (size_t i = 0; i < s.count; i++)
        {
            char in[64], out[64], balance[64];
            Group *g = &s.rows[i];
            money_format(g->income, in, sizeof in);
            money_format(g->expense, out, sizeof out);
            money_format(g->income - g->expense, balance, sizeof balance);
            printf("%s | 收入 %s | 支出 %s | 结余 %s\n", g->key, in, out, balance);
        }
    }
    free(s.rows);
    return ok;
}
