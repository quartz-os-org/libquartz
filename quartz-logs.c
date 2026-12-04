#include "quartz.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--previous"))) {
        fputs("Usage: quartz-logs [--previous]\n", stderr);
        return 2;
    }
    quartz_connection *connection = NULL;
    quartz_result result = quartz_open(&connection);
    int fd = -1;
    if (result == QUARTZ_OK)
        result = quartz_log_open_boot(connection, argc == 2 ? QUARTZ_LOG_PREVIOUS : QUARTZ_LOG_CURRENT, &fd);
    quartz_close(connection);
    if (result != QUARTZ_OK) {
        const char *error = result == QUARTZ_DENIED ? "administrator access required" :
                            result == QUARTZ_NOT_FOUND ? "boot log not found" : "log service unavailable";
        fprintf(stderr, "quartz-logs: %s\n", error);
        return 1;
    }

    char buffer[4096];
    ssize_t count;
    do {
        count = read(fd, buffer, sizeof buffer);
        if (count > 0 && fwrite(buffer, 1, (size_t)count, stdout) != (size_t)count) {
            close(fd);
            return 1;
        }
    } while (count > 0 || (count < 0 && errno == EINTR));
    close(fd);
    return count == 0 && fflush(stdout) == 0 ? 0 : 1;
}
