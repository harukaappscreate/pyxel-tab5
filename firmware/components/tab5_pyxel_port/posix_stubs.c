// POSIX functions referenced by Rust std / the `directories` crate that
// ESP-IDF's newlib does not provide. Pyxel only reaches them for desktop paths
// (screenshot/save locations) and Path::canonicalize.
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <pwd.h>
#include <unistd.h>

long sysconf(int name)
{
    (void)name;
    errno = EINVAL;
    return -1;
}

uid_t getuid(void)
{
    return 0;
}

int getpwuid_r(uid_t uid, struct passwd *pwd, char *buf, size_t buflen, struct passwd **result)
{
    (void)uid; (void)pwd; (void)buf; (void)buflen;
    *result = NULL;
    return ENOENT;
}

char *realpath(const char *path, char *resolved)
{
    if (!path) { errno = EINVAL; return NULL; }
    if (path[0] != '/') { errno = ENOENT; return NULL; }
    size_t n = strlen(path);
    if (n >= PATH_MAX) { errno = ENAMETOOLONG; return NULL; }
    if (!resolved) { resolved = malloc(PATH_MAX); if (!resolved) { errno = ENOMEM; return NULL; } }
    memcpy(resolved, path, n + 1);
    return resolved;
}

int lstat(const char *path, struct stat *st)
{
    return stat(path, st);
}
