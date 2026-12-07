#include "cli.h"
#include <direct.h>
#include <windows.h>
#include <errno.h>
#include <stdio.h>
int main(void) {
 Database db; SetConsoleCP(CP_UTF8); SetConsoleOutputCP(CP_UTF8);//设置中文编码
 if(_mkdir("data")!=0 && errno!=EEXIST) { puts("无法创建数据目录。"); return 1; }
 if(!db_open(&db,"data/ledger.db")) { puts(db.error); db_close(&db); return 1; }
 cli_run(&db); db_close(&db); return 0;
}
