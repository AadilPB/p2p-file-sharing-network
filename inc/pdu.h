#ifndef PDU_H
#define PDU_H

#include <netinet/in.h> 

#define NAME_LEN 10
#define DATA_LEN 100

struct pdu {
    char type;
    char data[DATA_LEN];
};

struct content_msg {
    char peer[NAME_LEN];
    char content[NAME_LEN];
    struct sockaddr_in addr;
};

#endif
