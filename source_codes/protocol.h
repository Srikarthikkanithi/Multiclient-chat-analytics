#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <time.h>

#define MAX_BUF 1024
#define MAX_NAME 32

typedef enum {
    REG, LOGIN, MSG_PRIVATE, MSG_BROADCAST, LIST_REQ, LIST_RES, STATUS_CHG, EXIT, QUERY,HISTORY_REQ
} MsgType;

typedef struct {
    MsgType type;
    char sender[MAX_NAME];
    char receiver[MAX_NAME];
    char password[MAX_NAME];
    char status[16]; 
    int port;
    uint32_t payload_len;
    char payload[MAX_BUF];
    struct timespec timestamp;
} Packet;

#endif