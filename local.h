#ifndef LIBQUARTZ_LOCAL_H
#define LIBQUARTZ_LOCAL_H

enum {
    QUARTZ_LOCAL_VERSION = 1,
    QUARTZ_LOCAL_START = 1,
    QUARTZ_LOCAL_STOP,
    QUARTZ_LOCAL_STATUS,
    QUARTZ_LOCAL_SHUTDOWN,
    QUARTZ_LOCAL_POLICY_CHECK,
    QUARTZ_LOCAL_POLICY_APPROVE,
    QUARTZ_LOCAL_SET_HOSTNAME
};

#define QUARTZ_LOCAL_POLICY_ACCOUNTS "accounts.manage"
#define QUARTZ_LOCAL_POLICY_PARENTAL "parental.manage"
#define QUARTZ_LOCAL_POLICY_HOSTNAME "hostname.set"

enum { QUARTZ_LOCAL_ID_SIZE = 32, QUARTZ_LOCAL_REPLY_SIZE = 4 };

struct quartz_local_request {
    unsigned char version;
    unsigned char operation;
    char id[QUARTZ_LOCAL_ID_SIZE];
};

#define QUARTZ_DEFAULT_SOCKET "/run/quartz/control.sock"

#endif
