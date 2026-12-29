/*
 * getopt.c - classic POSIX getopt / getopt_long.
 *
 * Two behaviours matter for the programs we run (BusyBox):
 *
 * - BusyBox's GETOPT_RESET() sets optind = 0 before every getopt32() and
 *   expects getopt() to treat that as "start over" (glibc's optreset) and to
 *   skip argv[0] even when it is not an option.  If optind stays 0, the
 *   applet's `argv += optind` points at its own name: "ls" then tried to
 *   stat a file called "ls".
 * - On return, optind must index the first operand.  Option parsing stops at
 *   the first operand (no permutation, the POSIX behaviour an optstring that
 *   does not begin with '-' asks for), so `argc -= optind; argv += optind`
 *   leaves exactly the operands.
 */

#include <string.h>
#include <getopt.h>

int optind = 1;
int optopt = 0;
int opterr = 1;
char *optarg = 0;

static int optdone = 0;      /* saw "--": the option section is closed */

/* optind == 0 means "reset" (glibc/optreset).  BusyBox relies on this. */
static void opt_maybe_reset(void)
{
    if (optind <= 0) {
        optind = 1;
        optdone = 0;
        optarg = 0;
    }
}

static int opt_takes_arg(const char *os, char c)
{
    const char *p = os;
    while (*p) {
        if (*p == c) {
            p++;
            if (*p == ':') {
                p++;
                if (*p == ':')
                    return 2;   /* optional */
                return 1;       /* required */
            }
            return 0;
        }
        p++;
    }
    return -1;  /* not in optstring */
}

int getopt(int argc, char *const argv[], const char *optstring)
{
    char c;
    char *argp;
    int takes;

    (void)argc;
    opt_maybe_reset();
    if (optdone)
        return -1;

    argp = argv[optind];
    if (!argp || argp[0] != '-' || argp[1] == 0)
        return -1;                    /* optind now points at the operands */

    optind++;
    if (argp[1] == '-') {          /* "--": end of options */
        optind--;
        optdone = 1;
        return -1;
    }

    c = argp[1];
    takes = opt_takes_arg(optstring, c);
    if (takes < 0) {
        optopt = c;
        return '?';
    }
    if (takes == 1) {
        if (argp[2]) {
            optarg = &argp[2];
        } else if (argv[optind]) {
            optarg = argv[optind++];
        } else {
            optopt = c;
            return '?';
        }
    } else if (takes == 2) {
        optarg = argp[2] ? &argp[2] : 0;
    } else {
        optarg = 0;
    }
    return c;
}

int getopt_long(int argc, char *const argv[], const char *optstring,
                const struct option *longopts, int *longindex)
{
    char *argp;
    int namelen;
    const char *name, *eq = 0;
    char namebuf[128];
    const struct option *q;
    int val = -1, i = 0;

    (void)argc;
    opt_maybe_reset();
    if (optdone)
        return -1;

    argp = argv[optind];
    if (!argp || argp[0] != '-' || argp[1] != '-')
        return getopt(argc, argv, optstring);   /* short option (or operand) */

    optind++;
    name = argp + 2;
    if (!name[0]) {                  /* bare "--" */
        optind--;
        optdone = 1;
        return -1;
    }

    eq = strchr(name, '=');
    namelen = eq ? (int)(eq - name) : (int)strlen(name);
    if (namelen >= (int)sizeof(namebuf))
        namelen = (int)sizeof(namebuf) - 1;
    memcpy(namebuf, name, namelen);
    namebuf[namelen] = 0;

    for (q = longopts; q && q->name; q++, i++) {
        if (!strcmp(q->name, namebuf)) {
            val = q->val;
            if (longindex)
                *longindex = i;
            break;
        }
    }
    if (val == -1) {
        optopt = '?';
        return '?';
    }

    if (eq) {
        optarg = (char *)(eq + 1);
    } else if (q->has_arg == 1) {
        if (argv[optind])
            optarg = argv[optind++];
        else {
            optopt = '?';
            return '?';
        }
    } else {
        optarg = 0;
    }

    if (val > 0 && q->flag) {       /* flag form: store and return 0 */
        *q->flag = q->val;
        val = 0;
    }
    return val;
}

int getopt_long_only(int argc, char *const argv[], const char *optstring,
                     const struct option *longopts, int *longindex)
{
    char *argp;

    opt_maybe_reset();
    if (optdone)
        return -1;
    argp = argv[optind];
    if (argp && argp[0] == '-' && argp[1] && argp[1] != '-')
        return getopt(argc, argv, optstring);
    return getopt_long(argc, argv, optstring, longopts, longindex);
}

int _getopt_internal(int argc, char *const argv[], const char *optstring,
                     const struct option *longopts, int *longindex, int long_only)
{
    if (long_only) return getopt_long_only(argc, argv, optstring, longopts, longindex);
    return getopt_long(argc, argv, optstring, longopts, longindex);
}
