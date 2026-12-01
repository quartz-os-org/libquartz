#define _POSIX_C_SOURCE 200809L
#include "quartz.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>

static char *registry_path(const char *name)
{
    const char *home = getenv("HOME");
    const char *xdg = getenv("XDG_STATE_HOME");
    const char *root = xdg && xdg[0] == '/' ? xdg : home;
    const char *middle = root == xdg ? "" : "/.local/state";
    if (!root || root[0] != '/')
        return NULL;
    size_t size = strlen(root) + strlen(middle) + sizeof "/quartz/" + strlen(name);
    char *path = malloc(size);
    if (path)
        snprintf(path, size, "%s%s/quartz/%s", root, middle, name);
    return path;
}

static int field(FILE *stream, char *value, size_t size)
{
    for (size_t i = 0; i < size; ++i) {
        int byte = fgetc(stream);
        if (byte == EOF)
            return i == 0 && feof(stream) ? 0 : -1;
        value[i] = (char)byte;
        if (!byte)
            return i > 0 ? 1 : -1;
    }
    return -1;
}

quartz_result quartz_gem_foreach(quartz_gem_visitor visitor, void *data)
{
    if (!visitor)
        return QUARTZ_INVALID;
    char *path = registry_path("gem-registrations");
    if (!path)
        return QUARTZ_UNAVAILABLE;

    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    int saved = errno;
    free(path);
    if (fd < 0)
        return saved == ENOENT ? QUARTZ_OK : QUARTZ_UNAVAILABLE;
    struct stat info;
    if (fstat(fd, &info) < 0 || !S_ISREG(info.st_mode)) {
        close(fd);
        return QUARTZ_UNAVAILABLE;
    }
    FILE *stream = fdopen(fd, "rb");
    if (!stream) {
        close(fd);
        return QUARTZ_UNAVAILABLE;
    }

    const char expected[] = "quartz-gems-v1\n";
    char header[sizeof expected - 1];
    quartz_result result = QUARTZ_UNAVAILABLE;
    if (fread(header, 1, sizeof header, stream) == sizeof header &&
        !memcmp(header, expected, sizeof header)) {
        char id[256], version[256], name[256], bundle[4096];
        int status;
        while ((status = field(stream, id, sizeof id)) > 0) {
            if (field(stream, version, sizeof version) < 1 ||
                field(stream, name, sizeof name) < 1 ||
                field(stream, bundle, sizeof bundle) < 1 || bundle[0] != '/') {
                status = -1;
                break;
            }
            const quartz_gem_registration registration = {id, version, name, bundle};
            visitor(&registration, data);
        }
        if (status == 0)
            result = QUARTZ_OK;
    }
    return fclose(stream) == 0 ? result : QUARTZ_UNAVAILABLE;
}

quartz_result quartz_gem_watch_open(int *descriptor)
{
    if (!descriptor)
        return QUARTZ_INVALID;
    *descriptor = -1;
    char *path = registry_path("");
    if (!path)
        return QUARTZ_UNAVAILABLE;
    int fd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
    if (fd < 0 || inotify_add_watch(fd, path, IN_MOVED_TO | IN_DELETE |
                                   IN_DELETE_SELF | IN_MOVE_SELF) < 0) {
        if (fd >= 0)
            close(fd);
        free(path);
        return QUARTZ_UNAVAILABLE;
    }
    free(path);
    *descriptor = fd;
    return QUARTZ_OK;
}
