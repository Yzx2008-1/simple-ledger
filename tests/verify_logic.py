#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""独立逻辑验证：逐行复现 C 源码核心算法，核对导出/筛选/统计正确性。
用途：沙箱无法执行新编译的 exe 时，验证算法层面是否正确。
注意：这是逻辑等价验证，不替代 C 测试；真实运行请在本地跑 ./build.ps1。
"""
import os
import sqlite3
import tempfile

PASS = []
FAIL = []

def check(name, cond, detail=""):
    (PASS if cond else FAIL).append(name)
    print(("  OK  " if cond else " FAIL ") + name + ("  " + detail if detail and not cond else ""))

# ---------- 1. money_format（复现 record.c:56-60） ----------
def money_format(cents):
    # 对应 C 的 ABS trick：避免 cents==INT64_MIN 时取负溢出
    n = abs(cents)
    sign = "-" if cents < 0 else ""
    return "%s%d.%02d" % (sign, n // 100, n % 100)

check("money_format(10050)", money_format(10050) == "100.50", money_format(10050))
check("money_format(2025)", money_format(2025) == "20.25", money_format(2025))
check("money_format(350)", money_format(350) == "3.50", money_format(350))
check("money_format(5)", money_format(5) == "0.05", money_format(5))
check("money_format(-1)", money_format(-1) == "-0.01", money_format(-1))
check("money_format(INT64_MIN)", money_format(-9223372036854775808) == "-92233720368547758.08")

# ---------- 2. write_field / CSV 行（复现 export.c:15-53） ----------
def write_field(s):
    if any(c in s for c in (',', '"', '\r', '\n')):
        return '"' + s.replace('"', '""') + '"'
    return s

check("字段-无特殊字符不加引号", write_field("abc") == "abc")
check("字段-逗号加引号", write_field("小明,Test") == '"小明,Test"', write_field("小明,Test"))
check("字段-引号翻倍", write_field('月薪"奖金"') == '"月薪""奖金"""', write_field('月薪"奖金"'))
check("字段-换行加引号", write_field("午餐\n聚餐") == '"午餐\n聚餐"')

def csv_row(r):
    parts = [str(r["id"]), write_field(r["date"]), write_field(r["member"]),
             str(r["type"]), write_field(r["category"]), write_field(money_format(r["cents"])),
             write_field(r["note"])]
    return ",".join(parts) + "\n"

row = csv_row({"id": 1, "date": "2026-12-01", "member": "小明,Test", "type": 1,
               "category": "工资", "cents": 10050, "note": '月薪"奖金"'})
check("CSV行-整体格式", row == '1,2026-12-01,"小明,Test",1,工资,100.50,"月薪""奖金"""\n', repr(row))

# ---------- 3. 建库 + db_list 筛选 SQL（复现 database.c:18,49） ----------
tmpdir = tempfile.mkdtemp(prefix="sl_verify_")
dbpath = os.path.join(tmpdir, "ledger.db")
con = sqlite3.connect(dbpath)
con.execute("CREATE TABLE records(id INTEGER PRIMARY KEY,date TEXT NOT NULL,member_name TEXT NOT NULL,"
            "record_type INTEGER NOT NULL CHECK(record_type IN(0,1)),category TEXT NOT NULL,"
            "amount_cents INTEGER NOT NULL CHECK(amount_cents>0),note TEXT)")
con.execute("CREATE INDEX records_date ON records(date DESC,id DESC)")
data = [
    (1, "2026-12-01", "小明,Test", 1, "工资", 10050, '月薪"奖金"'),
    (2, "2026-12-02", "小红", 0, "餐饮", 2025, "午餐\n聚餐"),
    (3, "2026-11-30", "家庭共同", 0, "交通", 350, "地铁"),
]
con.executemany("INSERT INTO records VALUES(?,?,?,?,?,?,?)", data)
con.commit()

SQL = ("SELECT * FROM records WHERE (?1='' OR date>=?1) AND (?2='' OR date<=?2) "
       "AND (?3='' OR member_name=?3) AND (?4=-1 OR record_type=?4) "
       "AND (?5='' OR category=?5) AND (?6='' OR instr(coalesce(note,''),?6)>0) "
       "ORDER BY date DESC,id DESC")

def db_list(start="", end="", member="", typ=-1, category="", keyword=""):
    rows = con.execute(SQL, (start, end, member, typ, category, keyword)).fetchall()
    return [{"id": r[0], "date": r[1], "member": r[2], "type": r[3],
             "category": r[4], "cents": r[5], "note": r[6]} for r in rows]

dec = db_list(start="2026-12-01", end="2026-12-31")
check("筛选-12月2条", len(dec) == 2, str(len(dec)))
check("筛选-排除11月", all(r["date"].startswith("2026-12") for r in dec))
check("筛选-排序最新优先", [r["id"] for r in dec] == [2, 1], str([r["id"] for r in dec]))
check("筛选-按成员", [r["id"] for r in db_list(member="小红")] == [2])
check("筛选-按类型支出", {r["id"] for r in db_list(typ=0)} == {2, 3})
check("筛选-按分类", [r["id"] for r in db_list(category="交通")] == [3])
check("筛选-关键词字面匹配", [r["id"] for r in db_list(keyword="地铁")] == [3])
check("筛选-SQL注入文本不生效", len(db_list(member="' OR 1=1 --")) == 0)

# ---------- 4. CSV 导出：BOM + 转义 + 原子写（复现 export.c:55-122） ----------
def export_csv(rows, path):
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(b"\xEF\xBB\xBF")
        f.write(b"id,date,member,type,category,amount,note\n")
        for r in rows:
            f.write(csv_row(r).encode("utf-8"))
    os.replace(tmp, path)   # 等价 Windows MoveFileExA(REPLACE_EXISTING)
    return True

csvpath = os.path.join(tmpdir, "records.csv")
export_csv(dec, csvpath)
blob = open(csvpath, "rb").read()
text = blob.decode("utf-8-sig")
check("导出-BOM存在", blob.startswith(b"\xEF\xBB\xBF"))
check("导出-表头", text.splitlines()[0] == "id,date,member,type,category,amount,note")
check("导出-中文逗号转义在文件中", '"小明,Test"' in text)
check("导出-引号翻倍在文件中", '"月薪""奖金"""' in text)
check("导出-换行转义在文件中", '"午餐\n聚餐"' in text)
check("导出-金额100.50", "100.50" in text)
check("导出-金额20.25", "20.25" in text)
check("导出-被过滤的地铁不在", "地铁" not in text)
check("导出-被过滤的3.50不在", "3.50" not in text)
check("导出-无残留tmp", not os.path.exists(csvpath + ".tmp"))

# 覆盖写：全量导出应包含地铁
export_csv(db_list(), csvpath)
text2 = open(csvpath, "rb").read().decode("utf-8-sig")
check("覆盖写-成功", "地铁" in text2 and "3.50" in text2)
check("覆盖写-无残留tmp", not os.path.exists(csvpath + ".tmp"))

# 空结果：header-only
empty = os.path.join(tmpdir, "empty.csv")
export_csv(db_list(start="1999-01-01", end="1999-01-31"), empty)
etext = open(empty, "rb").read().decode("utf-8-sig")
check("空结果-header only", len(etext.splitlines()) == 1 and "id,date" in etext)

# 坏路径失败且不产生残留
bad = os.path.join(tmpdir, "no_such_dir", "out.csv")
try:
    export_csv(db_list(), bad)
    ok = False
except (FileNotFoundError, OSError):
    ok = True
check("坏路径-干净失败", ok)

# ---------- 5. 分组统计（复现 report.c:16-53） ----------
def summarize(rows, mode):
    groups = {}
    for r in rows:
        if mode == 1 and r["type"]:
            continue
        if mode == 1:
            key = r["category"]
        elif mode == 2:
            key = r["date"][:7]
        elif mode == 3:
            key = r["member"]
        else:
            key = "合计"
        g = groups.setdefault(key, {"income": 0, "expense": 0})
        g["income" if r["type"] else "expense"] += r["cents"]
    return groups

allrows = db_list()
mode0 = summarize(allrows, 0)["合计"]
check("统计-总收入=10050", mode0["income"] == 10050, str(mode0))
check("统计-总支出=2375", mode0["expense"] == 2375, str(mode0))
check("统计-结余=7675", money_format(mode0["income"] - mode0["expense"]) == "76.75")
mode1 = summarize(allrows, 1)
check("统计-分类支出只含支出类", set(mode1) == {"餐饮", "交通"}, str(set(mode1)))
check("统计-餐饮=20.25", money_format(mode1["餐饮"]["expense"]) == "20.25")
mode2 = summarize(allrows, 2)
check("统计-按月份分2组", set(mode2) == {"2026-12", "2026-11"}, str(set(mode2)))
mode3 = summarize(allrows, 3)
check("统计-按成员3组", len(mode3) == 3, str(len(mode3)))

con.close()

print("\n==== 结果：%d 通过 / %d 失败 ====" % (len(PASS), len(FAIL)))
if FAIL:
    print("失败项：", FAIL)
    raise SystemExit(1)
print("ALL LOGIC CHECKS PASSED")
