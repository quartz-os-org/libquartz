#define _POSIX_C_SOURCE 200809L
#include "quartz.h"

#include <errno.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static quartz_result copy_setting(const char *value, char *buffer, size_t *size)
{
    if (!size)
        return QUARTZ_INVALID;
    if (!value || !*value)
        return QUARTZ_NOT_FOUND;
    size_t needed = strlen(value) + 1;
    size_t capacity = buffer ? *size : 0;
    *size = needed;
    if (buffer && capacity < needed)
        return QUARTZ_BUFFER_TOO_SMALL;
    if (buffer)
        memcpy(buffer, value, needed);
    return QUARTZ_OK;
}

uint32_t quartz_session_user_id(void)
{
    return (uint32_t)getuid();
}

quartz_result quartz_session_shell(char *buffer, size_t *size)
{
    if (!size)
        return QUARTZ_INVALID;

    /* The reference account provider uses the account database. Consumers
     * depend on libquartz, so deployments can replace that provider. */
    for (size_t capacity = 1024; capacity <= 1024 * 1024; capacity *= 2) {
        char *storage = malloc(capacity);
        if (!storage)
            return QUARTZ_UNAVAILABLE;
        struct passwd account;
        struct passwd *found = NULL;
        int error = getpwuid_r(quartz_session_user_id(), &account, storage, capacity, &found);
        if (error == ERANGE) {
            free(storage);
            continue;
        }
        quartz_result result = QUARTZ_OK;
        if (error)
            result = QUARTZ_UNAVAILABLE;
        else if (!found || !account.pw_shell || account.pw_shell[0] != '/' ||
                 !account.pw_shell[1])
            result = QUARTZ_NOT_FOUND;
        else
            result = copy_setting(account.pw_shell, buffer, size);
        free(storage);
        return result;
    }
    return QUARTZ_UNAVAILABLE;
}

quartz_result quartz_session_monospace_font(char *buffer, size_t *size)
{
    const char *font = getenv("QUARTZ_SESSION_MONOSPACE_FONT");
    return copy_setting(font && *font ? font : "Monospace 11", buffer, size);
}

quartz_result quartz_session_proxy(const char *variable, char *buffer, size_t *size)
{
    static const char *const names[][2] = {
        {"http_proxy", "HTTP_PROXY"}, {"https_proxy", "HTTPS_PROXY"},
        {"ftp_proxy", "FTP_PROXY"}, {"all_proxy", "ALL_PROXY"}, {"no_proxy", "NO_PROXY"}
    };
    if (!variable || !size)
        return QUARTZ_INVALID;
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        if (!strcmp(variable, names[i][0])) {
            const char *value = getenv(names[i][0]);
            return copy_setting(value ? value : getenv(names[i][1]), buffer, size);
        }
    }
    return QUARTZ_INVALID;
}
