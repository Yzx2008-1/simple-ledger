#include "record.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
int date_valid(const char *s) {
    int y=0,m=0,d=0; static const int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    if(strlen(s)!=10 || s[4]!='-' || s[7]!='-') return 0;
    for(int i=0;i<10;i++) if(i!=4 && i!=7 && (s[i]<'0'||s[i]>'9')) return 0;
    for(int i=0;i<4;i++) y=y*10+s[i]-'0';
    m=(s[5]-'0')*10+s[6]-'0'; d=(s[8]-'0')*10+s[9]-'0';
    return y>0 && m>=1 && m<=12 && d>=1 && d<=days[m]+(m==2 && y%4==0 && (y%100!=0||y%400==0));
}
int money_parse(const char *s,int64_t *out) {
    int64_t n=0; int digits=0, fractional=-1;
    /* Accumulate cents directly; checking before multiplication avoids signed overflow. */
    for(;*s;s++) {
        if(*s=='.' && fractional<0 && digits) { fractional=0; continue; }
        if(*s<'0'||*s>'9'||fractional==2) return 0;
        if(n>(INT64_MAX-(*s-'0'))/10) return 0;
        n=n*10+*s-'0'; digits++;
        if(fractional>=0) fractional++;
    }
    if(!digits || fractional==0) return 0;
    int padding=fractional<0?2:2-fractional;
    while(padding--) { if(n>INT64_MAX/10) return 0; n*=10; }
    if(n<=0) return 0;
    *out=n; return 1;
}
void money_format(int64_t cents,char *out,size_t size) {
    uint64_t n=cents<0?(uint64_t)(-(cents+1))+1:(uint64_t)cents;
    snprintf(out,size,"%s%" PRIu64 ".%02" PRIu64,cents<0?"-":"",n/100,n%100);
}
int record_valid(const Record *r) { return date_valid(r->date)&&r->member[0]&&r->category[0]&&(r->type==0||r->type==1)&&r->cents>0; }
int filter_valid(const Filter *f) { return (!f->start[0]||date_valid(f->start))&&(!f->end[0]||date_valid(f->end))&&(!f->start[0]||!f->end[0]||strcmp(f->start,f->end)<=0)&&f->type>=-1&&f->type<=1; }
