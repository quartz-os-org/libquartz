#define _GNU_SOURCE
#include "quartz.h"
#include "local.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

struct quartz_connection {
    char path[sizeof ((struct sockaddr_un *)0)->sun_path];
};

quartz_result quartz_open(quartz_connection **out)
{
    if (!out)
        return QUARTZ_INVALID;
    *out = NULL;
    const char *path = getenv("QUARTZ_CONTROL_SOCKET");
    if (!path)
        path = QUARTZ_DEFAULT_SOCKET;
    if (path[0] != '/' || strlen(path) >= sizeof ((quartz_connection *)0)->path)
        return QUARTZ_INVALID;
    quartz_connection *connection = malloc(sizeof *connection);
    if (!connection)
        return QUARTZ_UNAVAILABLE;
    strcpy(connection->path, path);
    *out = connection;
    return QUARTZ_OK;
}

void quartz_close(quartz_connection *connection)
{
    free(connection);
}

/* Each request opens a fresh transport, allowing quartz-core to restart. */
static quartz_result request(quartz_connection *connection, const char *id,
                             unsigned char operation, uint32_t *state,
                             uint32_t *retries)
{
    if (!connection || !id || !*id || strlen(id) >= QUARTZ_LOCAL_ID_SIZE)
        return QUARTZ_INVALID;
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    strcpy(address.sun_path, connection->path);
    int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return QUARTZ_UNAVAILABLE;
    const struct timeval timeout = {.tv_sec = 2};
    quartz_result result = QUARTZ_UNAVAILABLE;
    struct quartz_local_request message = {QUARTZ_LOCAL_VERSION, operation, {0}};
    strcpy(message.id, id);
    unsigned char reply[QUARTZ_LOCAL_REPLY_SIZE];

    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) < 0 ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout) < 0)
        goto done;
    if (connect(fd, (struct sockaddr *)&address, sizeof address) < 0) {
        if (errno == EACCES || errno == EPERM)
            result = QUARTZ_DENIED;
        goto done;
    }
    if (operation >= QUARTZ_LOCAL_POLICY_CHECK) {
        struct ucred peer;
        socklen_t size = sizeof peer;
        if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &size) < 0 ||
            size != sizeof peer || peer.uid != 0)
            goto done;
    }
    if (send(fd, &message, sizeof message, MSG_NOSIGNAL) != sizeof message ||
        recv(fd, reply, sizeof reply, MSG_TRUNC) != sizeof reply ||
        reply[0] != QUARTZ_LOCAL_VERSION || reply[1] > QUARTZ_UNAVAILABLE ||
        reply[2] > QUARTZ_FAILED)
        goto done;

    result = reply[1];
    if (result == QUARTZ_OK && state)
        *state = reply[2];
    if (result == QUARTZ_OK && retries)
        *retries = reply[3];

done:
    close(fd);
    return result;
}

quartz_result quartz_service_start(quartz_connection *connection, const char *id)
{
    return request(connection, id, QUARTZ_LOCAL_START, NULL, NULL);
}

static const char *policy_id(uint32_t action)
{
    switch (action) {
    case QUARTZ_POLICY_MANAGE_ACCOUNTS: return QUARTZ_LOCAL_POLICY_ACCOUNTS;
    case QUARTZ_POLICY_MANAGE_PARENTAL_CONTROLS: return QUARTZ_LOCAL_POLICY_PARENTAL;
    case QUARTZ_POLICY_CHANGE_HOSTNAME: return QUARTZ_LOCAL_POLICY_HOSTNAME;
    default: return NULL;
    }
}

quartz_result quartz_policy_check(quartz_connection *connection, uint32_t action)
{
    return request(connection, policy_id(action), QUARTZ_LOCAL_POLICY_CHECK, NULL, NULL);
}

quartz_result quartz_policy_approve(quartz_connection *connection, uint32_t action,
                                    uint32_t process_id)
{
    const char *id = policy_id(action);
    if (!id || !process_id)
        return QUARTZ_INVALID;
    char encoded[QUARTZ_LOCAL_ID_SIZE];
    if (snprintf(encoded, sizeof encoded, "%" PRIu32 ":%s", process_id, id) >=
        (int)sizeof encoded)
        return QUARTZ_INVALID;
    return request(connection, encoded, QUARTZ_LOCAL_POLICY_APPROVE, NULL, NULL);
}

quartz_result quartz_system_set_hostname(quartz_connection *connection, const char *hostname)
{
    return request(connection, hostname, QUARTZ_LOCAL_SET_HOSTNAME, NULL, NULL);
}

quartz_result quartz_service_stop(quartz_connection *connection, const char *id)
{
    return request(connection, id, QUARTZ_LOCAL_STOP, NULL, NULL);
}

quartz_result quartz_service_status(quartz_connection *connection, const char *id,
                                    uint32_t *state, uint32_t *retries)
{
    if (!state || !retries)
        return QUARTZ_INVALID;
    return request(connection, id, QUARTZ_LOCAL_STATUS, state, retries);
}
