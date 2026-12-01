#ifndef LIBQUARTZ_QUARTZ_H
#define LIBQUARTZ_QUARTZ_H

#include <stdint.h>

typedef struct quartz_connection quartz_connection;
typedef int32_t quartz_result;

enum {
    QUARTZ_OK = 0,
    QUARTZ_INVALID = 1,
    QUARTZ_DENIED = 2,
    QUARTZ_NOT_FOUND = 3,
    QUARTZ_UNAVAILABLE = 4
};

enum {
    QUARTZ_STOPPED, QUARTZ_STARTING, QUARTZ_READY, QUARTZ_STOPPING, QUARTZ_FAILED
};

/* Prototype service ABI. Calls on a connection must be serialized. */
quartz_result quartz_open(quartz_connection **out);
void quartz_close(quartz_connection *connection);
quartz_result quartz_service_start(quartz_connection *connection, const char *id);
quartz_result quartz_service_stop(quartz_connection *connection, const char *id);
quartz_result quartz_service_status(quartz_connection *connection, const char *id,
                                    uint32_t *state, uint32_t *retries);

#endif
