#include "database.h"
#include "export.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void add(Database *db, const char *date, const char *member, int type,
                const char *category, int64_t cents, const char *note)
{
    Record r = {0};
    strcpy(r.date, date);
    strcpy(r.member, member);
    r.type = type;
    strcpy(r.category, category);
    r.cents = cents;
    strcpy(r.note, note);
    assert(db_save(db, &r, 0));
}

static int file_has(const char *path, const char *needle)
{
    char buf[16384];
    size_t n;
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return 0;
    n = fread(buf, 1, sizeof buf - 1, fp);
    buf[n] = 0;
    fclose(fp);
    return strstr(buf, needle) != NULL;
}

int main(void)
{
    Database db;
    Filter f = {0};
    char err[256];
    char badpath[512];
    const char *csv = "build/test_export.csv";

    remove("build/test_export.db");
    remove(csv);
    assert(db_open(&db, "build/test_export.db"));
    add(&db, "2026-12-01", "小明,Test", 1, "工资", 10050, "月薪\"奖金\"");
    add(&db, "2026-12-02", "小红", 0, "餐饮", 2025, "午餐\n聚餐");
    add(&db, "2026-11-30", "家庭共同", 0, "交通", 350, "地铁");

    f.type = -1;
    strcpy(f.start, "2026-12-01");
    strcpy(f.end, "2026-12-31");
    assert(export_csv(&db, &f, csv, err, sizeof err));

    assert(file_has(csv, "\xEF\xBB\xBFid,date,member,type,category,amount,note"));
    assert(file_has(csv, "小明,Test"));            /* quoted comma */
    assert(file_has(csv, "\"月薪\"\"奖金\"\""));   /* doubled quote */
    assert(file_has(csv, "\"午餐\n聚餐\""));       /* quoted newline */
    assert(file_has(csv, "100.50"));               /* cents -> yuan */
    assert(file_has(csv, "20.25"));
    assert(!file_has(csv, "地铁"));                /* filtered out by date */
    assert(!file_has(csv, "3.50"));

    /* Overwrite must succeed and keep only the matching rows. */
    memset(&f, 0, sizeof f);
    f.type = -1;
    assert(export_csv(&db, &f, csv, err, sizeof err));
    assert(file_has(csv, "地铁"));
    assert(file_has(csv, "3.50"));

    /* A bad path must fail cleanly and report why, never claim success. */
    strcpy(badpath, "no_such_dir_xyz/out.csv");
    assert(!export_csv(&db, &f, badpath, err, sizeof err));
    assert(err[0] != 0);

    /* Empty result still writes a valid header-only file. */
    memset(&f, 0, sizeof f);
    f.type = -1;
    strcpy(f.start, "1999-01-01");
    strcpy(f.end, "1999-01-31");
    assert(export_csv(&db, &f, csv, err, sizeof err));
    assert(file_has(csv, "\xEF\xBB\xBFid,date,member"));

    db_close(&db);
    remove("build/test_export.db");
    remove(csv);
    remove("build/test_export.csv.tmp");
    puts("test_export OK");
    return 0;
}
