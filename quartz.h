#ifndef LIBQUARTZ_QUARTZ_H
#define LIBQUARTZ_QUARTZ_H

#include <stdint.h>
#include <stddef.h>

typedef struct quartz_connection quartz_connection;
typedef int32_t quartz_result;

enum {
    QUARTZ_OK = 0,
    QUARTZ_INVALID = 1,
    QUARTZ_DENIED = 2,
    QUARTZ_NOT_FOUND = 3,
    QUARTZ_UNAVAILABLE = 4,
    QUARTZ_BUFFER_TOO_SMALL = 5
};

enum {
    QUARTZ_STOPPED, QUARTZ_STARTING, QUARTZ_READY, QUARTZ_STOPPING, QUARTZ_FAILED
};

/* Prototype service ABI. Calls on a connection must be serialized. */
quartz_result quartz_open(quartz_connection **out);
void quartz_close(quartz_connection *connection);
quartz_result quartz_service_start(quartz_connection *connection, const char *id);
/* Signal readiness once from an explicitly supervised service. */
quartz_result quartz_service_ready(void);
/* Privileged controller operations on a nonzero UID and session. */
quartz_result quartz_session_register(quartz_connection *connection, uint32_t uid,
                                      uint32_t *session);
quartz_result quartz_session_service_start(quartz_connection *connection, uint32_t uid,
                                           uint32_t session, const char *id);
quartz_result quartz_session_end(quartz_connection *connection, uint32_t uid, uint32_t session);
quartz_result quartz_service_stop(quartz_connection *connection, const char *id);
quartz_result quartz_service_status(quartz_connection *connection, const char *id,
                                    uint32_t *state, uint32_t *retries);

enum { QUARTZ_LOG_CURRENT, QUARTZ_LOG_PREVIOUS };

/* Open a boot log for reading from byte zero. The caller owns the descriptor.
 * The descriptor may see records appended to the same boot log. On failure,
 * *fd is -1. The service authorizes access. */
quartz_result quartz_log_open_boot(quartz_connection *connection, uint32_t boot, int *fd);

/* Query the current user's configured interactive shell. A NULL buffer queries
 * its required size, including the terminator. Otherwise *size is the capacity. */
quartz_result quartz_session_shell(char *buffer, size_t *size);

/* Real account ID of the calling process. This identifies the caller for
 * display and account selection. System services authorize independently. */
uint32_t quartz_session_user_id(void);

enum {
    QUARTZ_POLICY_MANAGE_ACCOUNTS = 1,
    QUARTZ_POLICY_MANAGE_PARENTAL_CONTROLS = 2,
    QUARTZ_POLICY_CHANGE_HOSTNAME = 3
};

/* Query base policy for the calling process. A successful query conveys
 * no grant and cannot be presented to authorize a later write. */
quartz_result quartz_policy_check(quartz_connection *connection, uint32_t action);

/* A privileged approval agent may approve one process to change the
 * running hostname. Approval expires after 60 seconds and is consumed
 * when the service attempts the protected write. */
quartz_result quartz_policy_approve(quartz_connection *connection, uint32_t action,
                                    uint32_t process_id);

/* Set a hostname of at most 31 characters until the system reboots. */
quartz_result quartz_system_set_hostname(quartz_connection *connection, const char *hostname);

/* Session settings use the same size convention as quartz_session_shell. */
quartz_result quartz_session_monospace_font(char *buffer, size_t *size);
quartz_result quartz_session_proxy(const char *variable, char *buffer, size_t *size);

/* Records are borrowed for the duration of the visitor call. */
typedef struct {
    const char *id;
    const char *version;
    const char *name;
    const char *bundle_path;
} quartz_gem_registration;

typedef void (*quartz_gem_visitor)(const quartz_gem_registration *registration, void *data);

quartz_result quartz_gem_foreach(quartz_gem_visitor visitor, void *data);

/* On success the caller owns a nonblocking descriptor. When it is readable,
 * drain it with read and enumerate a fresh snapshot with quartz_gem_foreach. */
quartz_result quartz_gem_watch_open(int *descriptor);

#endif
