#define _POSIX_C_SOURCE 200809L
#include "quartz.h"

#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    if (quartz_session_user_id() != getuid())
        return 1;
    if (quartz_session_shell(NULL, NULL) != QUARTZ_INVALID)
        return 1;
    char value[64];
    size_t value_size = sizeof value;
    if (setenv("QUARTZ_SESSION_MONOSPACE_FONT", "Example Mono 14", 1) < 0 ||
        quartz_session_monospace_font(value, &value_size) != QUARTZ_OK ||
        strcmp(value, "Example Mono 14") || value_size != sizeof "Example Mono 14")
        return 1;
    value_size = sizeof value;
    if (setenv("ALL_PROXY", "test://proxy", 1) < 0 || unsetenv("all_proxy") < 0 ||
        quartz_session_proxy("all_proxy", value, &value_size) != QUARTZ_OK ||
        strcmp(value, "test://proxy") ||
        quartz_session_proxy("unsupported", NULL, &value_size) != QUARTZ_INVALID)
        return 1;
    if (setenv("all_proxy", "", 1) < 0 ||
        quartz_session_proxy("all_proxy", NULL, &value_size) != QUARTZ_NOT_FOUND)
        return 1;
    struct passwd *account = getpwuid(getuid());
    if (!account || !account->pw_shell || account->pw_shell[0] != '/' || !account->pw_shell[1])
        return quartz_session_shell(NULL, &(size_t){0}) != QUARTZ_NOT_FOUND;
    size_t size = 0;
    if (quartz_session_shell(NULL, &size) != QUARTZ_OK || size != strlen(account->pw_shell) + 1)
        return 1;
    char small = 'X';
    size_t capacity = 1;
    if (quartz_session_shell(&small, &capacity) != QUARTZ_BUFFER_TOO_SMALL ||
        capacity != size || small != 'X')
        return 1;
    char *path = malloc(size);
    if (!path)
        return 1;
    int result = quartz_session_shell(path, &size) != QUARTZ_OK || strcmp(path, account->pw_shell);
    free(path);
    return result;
}
