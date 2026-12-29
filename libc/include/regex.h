#ifndef _REGEX_H
#define _REGEX_H
#ifdef __cplusplus
extern "C" {
#endif
typedef unsigned long regoff_t;
typedef struct {
    regoff_t rm_so;
    regoff_t rm_eo;
} regmatch_t;

typedef struct {
    int reg_used;
    regoff_t reg_syntax;
    regoff_t re_nsub;
} regex_t;

/* Flag values follow glibc/asm-generic.  This header once defined
   REG_EXTENDED, REG_ICASE, REG_NEWLINE, REG_NOTBOL and REG_NOTEOL twice with
   different numbers, so which one a caller got depended on how far into the
   file its own code was. */
#define REG_BASIC    0
#define REG_EXTENDED 1
#define REG_ICASE    2
#define REG_NOSUB    4
#define REG_NEWLINE  8
#define REG_NOTBOL   16
#define REG_NOTEOL   32
#define REG_STARTEND 64
#define REG_NOMATCH  1

int regcomp(regex_t *, const char *, int);
int regexec(const regex_t *, const char *, size_t, regoff_t *, int);
int regerror(int, const regex_t *, char *, size_t);
int regfree(regex_t *);

#ifdef __cplusplus
}
#endif
#endif
