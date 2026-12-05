#ifndef RECORD_H
#define RECORD_H
#include <stdint.h>
#include <stddef.h>
typedef struct { int64_t id; char date[11], member[129], category[129], note[1025]; int type; int64_t cents; } Record;
typedef struct { char start[11], end[11], member[129], category[129], keyword[1025]; int type; } Filter;
int date_valid(const char *s);
int money_parse(const char *s, int64_t *out);
void money_format(int64_t cents, char *out, size_t size);
int record_valid(const Record *r);
int filter_valid(const Filter *f);
#endif
