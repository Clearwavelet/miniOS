/* passwd/group stubs for miniOS libc: a single root user. */
#include <pwd.h>
#include <grp.h>

static struct passwd root_pw = {
    "root", "x", 0, 0, "miniOS root", "/root", "/bin/sh"
};
static char *root_members[] = { "root", 0 };
static struct group root_gr = {
    "root", "x", 0, root_members
};

struct passwd *getpwuid(int uid)
{
    return (uid == 0) ? &root_pw : 0;
}

struct passwd *getpwnam(const char *name)
{
    if (!name)
        return 0;
    if (name[0] == 'r' && name[1] == 'o' && name[2] == 'o' && name[3] == 0)
        return &root_pw;
    return 0;
}

struct group *getgrgid(int gid)
{
    return (gid == 0) ? &root_gr : 0;
}

struct group *getgrnam(const char *name)
{
    if (!name)
        return 0;
    if (name[0] == 'r' && name[1] == 'o' && name[2] == 'o' && name[3] == 0)
        return &root_gr;
    return 0;
}
/* --- mntent stubs: ramfs has no mount table --- */
#include <mntent.h>

FILE *setmntent(const char *filename, const char *mode)
{
    (void)filename; (void)mode;
    return fopen("/dev/null", "r");
}

struct mntent *getmntent(FILE *fp)
{
    (void)fp;
    return 0;
}

int endmntent(FILE *fp)
{
    if (fp) fclose(fp);
    return 1;
}

char *hasmntopt(struct mntent *mnt, const char *opt)
{
    (void)mnt; (void)opt;
    return 0;
}
