#include "record.h"
#include <assert.h>
#include <string.h>
int main(void) {
 int64_t n; char s[64];
 assert(date_valid("2000-02-29")); assert(!date_valid("1900-02-29")); assert(!date_valid("2026-04-31")); assert(!date_valid("0000-01-01"));
 assert(money_parse("92233720368547758.07",&n)&&n==INT64_MAX);
 assert(!money_parse("92233720368547758.08",&n)); assert(!money_parse("1.001",&n)); assert(!money_parse("0",&n)); assert(!money_parse("-1",&n)); assert(!money_parse("1e2",&n));
 assert(money_parse("12.3",&n)&&n==1230); money_format(n,s,sizeof s); assert(!strcmp(s,"12.30")); return 0;
}
