#ifndef _STDIO_H
#define EOF (-1)
#define WEOF (-1)
#define BUFSIZ 1024
#define FILENAME_MAX 4096
#define FOPEN_MAX 16
#define TMP_MAX 238328
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#define _STDIO_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdarg.h>
#include <stddef.h>
int  putchar(int c);
int  puts(const char *s);
int  putstr(const char *s);
int  getchar(void);
int  printf(const char *fmt, ...);
int  sprintf(char *dst, const char *fmt, ...);
int  snprintf(char *dst, size_t cap, const char *fmt, ...);
void stdout_flush(void);
#define fgets_unlocked  fgets
#define fputs_unlocked  fputs
#define fputc_unlocked  fputc
#define fwrite_unlocked fwrite
#define getchar_unlocked getchar
#define fileno_unlocked fileno

int   sscanf(const char *, const char *, ...);

/* ---- FILE layer ---- */
typedef struct _FILE FILE;

extern FILE *stdin;
extern FILE *stdout;
extern FILE *stderr;
FILE *fopen(const char *, const char *);
FILE *freopen(const char *, const char *, FILE *);
int remove(const char *);
int   fclose(FILE *);
int   fileno(FILE *);
FILE *fdopen(int fd, const char *mode);
int   getc_unlocked(FILE *);
/* The single-threaded OS has no locks to skip, but BusyBox's libbb.h calls
   these through macros, so they need real prototypes: an implicit declaration
   would return int and take unspecified arguments. */
int   putc_unlocked(int, FILE *);
int   putchar_unlocked(int);
int   ferror_unlocked(FILE *);
int   ferror(FILE *);
int   dprintf(int, const char *, ...);
int   feof(FILE *);
int   fflush(FILE *);
int   fputc(int, FILE *);
int   putc(int, FILE *);
int   fputs(const char *, FILE *);
int   fgetc(FILE *);
ssize_t getline(char **, size_t *, FILE *);
int   getc(FILE *);
int   ungetc(int, FILE *);
int   fprintf(FILE *, const char *, ...);
int   vfprintf(FILE *, const char *, __gnuc_va_list);
size_t fwrite(const void *, size_t, size_t, FILE *);
size_t fread(void *, size_t, size_t, FILE *);
char *fgets(char *, int, FILE *);
int   vsprintf(char *, const char *, __gnuc_va_list);
int   vsnprintf(char *, size_t, const char *, __gnuc_va_list);
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
int   fseek(FILE *, long, int);
long  ftell(FILE *);
int   fseeko(FILE *, long, int);
long  ftello(FILE *);

typedef long fpos_t;
int fgetpos(FILE *, fpos_t *);
int fsetpos(FILE *, const fpos_t *);
int fscanf(FILE *, const char *, ...);
int vfscanf(FILE *, const char *, __gnuc_va_list);
int scanf(const char *, ...);
int vscanf(const char *, __gnuc_va_list);
int vsscanf(const char *, const char *, __gnuc_va_list);
void perror(const char *);
char *gets(char *);
int rename(const char *, const char *);
void rewind(FILE *);
void setbuf(FILE *, char *);
int setvbuf(FILE *, char *, int, size_t);
FILE *tmpfile(void);
char *tmpnam(char *);
int clearerr(FILE *f);   /* miniOS libc returns 0 */
int   vprintf(const char *fmt, __gnuc_va_list ap);
int   vasprintf(char **strp, const char *fmt, __gnuc_va_list ap);

#ifdef __cplusplus
}
#endif
#endif
