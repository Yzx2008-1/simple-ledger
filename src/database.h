#ifndef DATABASE_H
#define DATABASE_H
#include "record.h"
#include "sqlite3.h"
typedef struct { sqlite3 *handle; char error[256]; } Database;
typedef int (*RecordVisitor)(const Record *,void *);
int db_open(Database *db,const char *path);
void db_close(Database *db);
int db_list(Database *db,const Filter *f,RecordVisitor visitor,void *context);
int db_get(Database *db,int64_t id,Record *r);
int db_save(Database *db,const Record *r,int update);
int db_delete(Database *db,int64_t id);
#endif
