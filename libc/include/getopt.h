#ifndef _GETOPT_H
#define _GETOPT_H
#ifdef __cplusplus
extern "C" {
#endif

struct option {
    const char *name;
    int         has_arg;   /* 0=no, 1=required, 2=optional */
    int        *flag;
    int         val;
};

#define no_argument        0
#define required_argument  1
#define optional_argument  2

extern int optind;
extern int optopt;
extern int opterr;
extern char *optarg;

int getopt(int argc, char *const argv[], const char *optstring);
int getopt_long(int argc, char *const argv[], const char *optstring,
                const struct option *longopts, int *longindex);
int getopt_long_only(int argc, char *const argv[], const char *optstring,
                     const struct option *longopts, int *longindex);
int _getopt_internal(int argc, char *const argv[], const char *optstring,
                     const struct option *longopts, int *longindex, int long_only);

#ifdef __cplusplus
}
#endif
#endif
