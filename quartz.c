#define _GNU_SOURCE
#include "quartz.h"
#include "local.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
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

static ssize_t receive_log_reply(int fd, unsigned char *reply, int *received)
{
    struct iovec vector = {reply, QUARTZ_LOCAL_REPLY_SIZE};
    union {
        struct cmsghdr alignment;
        unsigned char bytes[CMSG_LEN(sizeof(int))];
    } ancillary;
    struct msghdr message = {.msg_iov = &vector, .msg_iovlen = 1,
                             .msg_control = ancillary.bytes,
                             .msg_controllen = sizeof ancillary.bytes};
    ssize_t size = recvmsg(fd, &message, MSG_CMSG_CLOEXEC | MSG_TRUNC);
    if (size < 0)
        return size;
    struct cmsghdr *header = CMSG_FIRSTHDR(&message);
    if (header && header->cmsg_level == SOL_SOCKET && header->cmsg_type == SCM_RIGHTS &&
        header->cmsg_len == CMSG_LEN(sizeof(int)))
        memcpy(received, CMSG_DATA(header), sizeof *received);
    return message.msg_flags & (MSG_CTRUNC | MSG_TRUNC) ? -1 : size;
}

/* Each request opens a fresh transport, allowing quartz-core to restart. */
static quartz_result exchange(quartz_connection *connection, const char *id,
                              unsigned char operation, uint32_t *state,
                              uint32_t *retries, int *log_fd,
                              uint32_t uid, uint32_t session, uint32_t *issued_session)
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
    struct quartz_local_session_request message = {
        .common = {QUARTZ_LOCAL_VERSION, operation, {0}}
    };
    strcpy(message.common.id, id);
    size_t request_size = sizeof message.common;
    if (operation == QUARTZ_LOCAL_START_SESSION_SERVICE || operation == QUARTZ_LOCAL_END_SESSION ||
        operation == QUARTZ_LOCAL_REGISTER_SESSION) {
        uint32_t wire_uid = htonl(uid), wire_session = htonl(session);
        memcpy(message.uid, &wire_uid, sizeof wire_uid);
        memcpy(message.session, &wire_session, sizeof wire_session);
        request_size = sizeof message;
    }
    unsigned char reply[QUARTZ_LOCAL_SESSION_REPLY_SIZE];
    int received = -1;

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
    if (send(fd, &message, request_size, MSG_NOSIGNAL) != (ssize_t)request_size)
        goto done;
    size_t capacity = issued_session ? sizeof reply : QUARTZ_LOCAL_REPLY_SIZE;
    ssize_t size = log_fd ? receive_log_reply(fd, reply, &received) :
                           recv(fd, reply, capacity, MSG_TRUNC);
    if (size < QUARTZ_LOCAL_REPLY_SIZE || size > (ssize_t)capacity ||
        size != (issued_session && reply[1] == QUARTZ_OK ? QUARTZ_LOCAL_SESSION_REPLY_SIZE : QUARTZ_LOCAL_REPLY_SIZE) ||
        reply[0] != QUARTZ_LOCAL_VERSION || reply[1] > QUARTZ_UNAVAILABLE ||
        reply[2] > QUARTZ_FAILED)
        goto done;

    result = reply[1];
    if (result == QUARTZ_OK && issued_session) {
        uint32_t wire;
        memcpy(&wire, reply + QUARTZ_LOCAL_REPLY_SIZE, sizeof wire);
        uint32_t id = ntohl(wire);
        if (id == 0 || id == UINT32_MAX)
            result = QUARTZ_UNAVAILABLE;
        else
            *issued_session = id;
    }
    if (result == QUARTZ_OK && log_fd) {
        if (received < 0)
            result = QUARTZ_UNAVAILABLE;
        else {
            *log_fd = received;
            received = -1;
        }
    }
    if (result == QUARTZ_OK && state)
        *state = reply[2];
    if (result == QUARTZ_OK && retries)
        *retries = reply[3];

done:
    if (received >= 0)
        close(received);
    close(fd);
    return result;
}

static quartz_result request(quartz_connection *connection, const char *id,
                             unsigned char operation, uint32_t *state,
                             uint32_t *retries)
{
    return exchange(connection, id, operation, state, retries, NULL, 0, 0, NULL);
}

quartz_result quartz_session_register(quartz_connection *connection, uint32_t uid,
                                      uint32_t *session)
{
    if (!session)
        return QUARTZ_INVALID;
    *session = 0;
    if (!uid || uid == UINT32_MAX)
        return QUARTZ_INVALID;
    return exchange(connection, "session", QUARTZ_LOCAL_REGISTER_SESSION,
                    NULL, NULL, NULL, uid, 0, session);
}

quartz_result quartz_session_service_start(quartz_connection *connection, uint32_t uid,
                                           uint32_t session, const char *id)
{
    if (!uid || !session || uid == UINT32_MAX || session == UINT32_MAX)
        return QUARTZ_INVALID;
    return exchange(connection, id, QUARTZ_LOCAL_START_SESSION_SERVICE,
                    NULL, NULL, NULL, uid, session, NULL);
}

quartz_result quartz_session_end(quartz_connection *connection, uint32_t uid, uint32_t session)
{
    if (!uid || !session || uid == UINT32_MAX || session == UINT32_MAX)
        return QUARTZ_INVALID;
    return exchange(connection, "session", QUARTZ_LOCAL_END_SESSION,
                    NULL, NULL, NULL, uid, session, NULL);
}

quartz_result quartz_log_open_boot(quartz_connection *connection, uint32_t boot, int *fd)
{
    if (!fd)
        return QUARTZ_INVALID;
    *fd = -1;
    if (boot != QUARTZ_LOG_CURRENT && boot != QUARTZ_LOG_PREVIOUS)
        return QUARTZ_INVALID;
    return exchange(connection, boot == QUARTZ_LOG_CURRENT ? "current" : "previous",
                    QUARTZ_LOCAL_OPEN_LOG, NULL, NULL, fd, 0, 0, NULL);
}

quartz_result quartz_service_start(quartz_connection *connection, const char *id)
{
    return request(connection, id, QUARTZ_LOCAL_START, NULL, NULL);
}

quartz_result quartz_service_ready(void)
{
    const char *text = getenv("GARNET_READY_FD");
    if (!text)
        return QUARTZ_UNAVAILABLE;
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (end == text || *end || errno || value < 3 || value > INT_MAX)
        return QUARTZ_INVALID;

    int fd = (int)value;
    if (fcntl(fd, F_SETFD, FD_CLOEXEC) < 0)
        return QUARTZ_UNAVAILABLE;
    ssize_t size;
    do {
        size = send(fd, "R", 1, MSG_NOSIGNAL);
    } while (size < 0 && errno == EINTR);
    return size == 1 ? QUARTZ_OK : QUARTZ_UNAVAILABLE;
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
