#ifndef _CTYPE_H
#define _CTYPE_H
#ifdef __cplusplus
extern "C" {
#endif

#define _ISupper  (1 << 0)
#define _ISlower  (1 << 1)
#define _ISalpha  (1 << 2)
#define _ISdigit  (1 << 3)
#define _ISxdigit (1 << 4)
#define _ISspace  (1 << 5)
#define _ISprint  (1 << 6)
#define _ISgraph  (1 << 7)
#define _ISblank  (1 << 8)
#define _IScntrl  (1 << 9)
#define _ISpunct  (1 << 10)
#define _ISalnum  (1 << 11)
#define _U _ISupper
#define _L _ISlower
#define _A _ISalpha
#define _D _ISdigit
#define _X _ISxdigit
#define _S _ISspace
#define _R _ISprint
#define _C _IScntrl
#define _P _ISpunct
#define _B _ISblank
#define _CTYPE_U _U
#define _CTYPE_L _L
#define _CTYPE_A _A
#define _CTYPE_D _D
#define _CTYPE_X _X
#define _CTYPE_S _S
#define _CTYPE_R _R
#define _CTYPE_C _C
#define _CTYPE_P _P
#define _CTYPE_B _B
int __istype(int, unsigned long);
unsigned char __maskrune(char, unsigned long);

static inline int __ctype_table(int c)
{
    if (c < 0 || c > 127)
        return 0;
    int t = 0;
    if (c >= 'A' && c <= 'Z') t |= _ISupper | _ISalpha | _ISalnum | _ISprint | _ISgraph;
    if (c >= 'a' && c <= 'z') t |= _ISlower | _ISalpha | _ISalnum | _ISprint | _ISgraph;
    if (c >= '0' && c <= '9') t |= _ISdigit | _ISxdigit | _ISalnum | _ISprint | _ISgraph;
    if (c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r')
        t |= _ISspace | _ISblank | _ISprint | _IScntrl;
    if (c >= '!' && c <= '~')
        t |= _ISprint | _ISgraph;
    if ((c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'))
        t |= _ISxdigit;
    if (c >= 0 && c <= 127) {
        if ((c < '0') || (c > '9' && c < 'A') || (c > 'Z' && c < 'a') || c > 'z')
            if (c != ' ' && !(c >= '\t' && c <= '\r'))
                t |= _ISpunct;
    }
    return t;
}

static inline int isalpha(int c)  { return __ctype_table(c) & _ISalpha; }
static inline int isupper(int c)  { return __ctype_table(c) & _ISupper; }
static inline int islower(int c)  { return __ctype_table(c) & _ISlower; }
static inline int isdigit(int c)  { return __ctype_table(c) & _ISdigit; }
static inline int isalnum(int c)  { return __ctype_table(c) & _ISalnum; }
static inline int isxdigit(int c) { return __ctype_table(c) & _ISxdigit; }
static inline int isspace(int c)  { return __ctype_table(c) & _ISspace; }
static inline int isprint(int c)  { return __ctype_table(c) & _ISprint; }
static inline int isgraph(int c)  { return __ctype_table(c) & _ISgraph; }
static inline int iscntrl(int c)  { return __ctype_table(c) & _IScntrl; }
static inline int isblank(int c)  { return __ctype_table(c) & _ISblank; }
static inline int ispunct(int c)  { return __ctype_table(c) & _ISpunct; }
static inline int isascii(int c)  { return c >= 0 && c < 128; }

static inline int tolower(int c)
{ return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static inline int toupper(int c)
{ return (c >= 'a' && c <= 'z') ? c - 32 : c; }

#ifdef __cplusplus
}
#endif
#endif
