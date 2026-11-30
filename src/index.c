#include <stdio.h>
#include <stdlib.h> 
#include <unistd.h> 
#include <string.h> 
#include <sys/types.h> 
#include <sys/socket.h> 
#include <arpa/inet.h>
#include "pdu.h"

#define MAX_ENTRIES 100

struct entry {
    int in_use;
    int use_count;
    char peer[NAME_LEN];
    char content[NAME_LEN];
    struct sockaddr_in addr;
};

struct entry table[MAX_ENTRIES];

void send_reply(int sockfd, char type, struct sockaddr_in *addr, socklen_t len)
{
    struct pdu reply;
    memset(&reply, 0, sizeof(reply));
    reply.type = type;
    if(sendto(sockfd, &reply, sizeof(reply), 0, 
    (struct sockaddr *)addr, len) < 0) 
    {
        perror("sendto failed");
    }
}

void register_handle(int sockfd, struct pdu *in, struct sockaddr_in *addr, socklen_t len)
{
    struct content_msg msg;
    memcpy(&msg, in->data, sizeof(msg));
    msg.content[NAME_LEN - 1] = '\0';
    msg.peer[NAME_LEN - 1] = '\0';
    printf("Peer: %s \nContent: %s \n", msg.peer, msg.content);
    int i;
    int free_slot = -1;

    for(i = 0; i < MAX_ENTRIES; i++)
    {
        if(table[i].in_use)
        {
            if(strcmp(msg.peer, table[i].peer) == 0 && strcmp(msg.content, table[i].content) == 0)
            {
               send_reply(sockfd, 'E', addr, len);
            return; 
            }
            
        }
        else if(free_slot == -1)
        {
            free_slot = i; 
        }
    }
    if(free_slot == -1)
    {
        send_reply(sockfd, 'E', addr, len);
        return;
    }
    else
    {
        table[free_slot].in_use = 1;
        strcpy(table[free_slot].peer, msg.peer);
        strcpy(table[free_slot].content, msg.content);
        table[free_slot].use_count = 0;
        table[free_slot].addr = msg.addr;
        send_reply(sockfd, 'A', addr, len);
    }
}

void search_handle(int sockfd, struct pdu *in, struct sockaddr_in *addr, socklen_t len)
{
    struct content_msg msg;
    memcpy(&msg, in->data, sizeof(msg));
    msg.content[NAME_LEN - 1] = '\0';
    msg.peer[NAME_LEN - 1] = '\0';
    printf("Peer: %s \nContent: %s \n", msg.peer, msg.content);
    int best = -1;
    int i;

    for(i = 0; i < MAX_ENTRIES; i++)
    {
        if(table[i].in_use && strcmp(msg.content, table[i].content) == 0)
        {
            if(best == -1 || table[i].use_count < table[best].use_count)
            {
                best = i;
            }
        }
    }

    if(best == -1)
    {
        send_reply(sockfd, 'E', addr, len);
        return;
    }
    else
    {
        table[best].use_count++;
        printf("Chose peer: %s\n", table[best].peer);
    }

    struct pdu reply;
    memset(&reply, 0, sizeof(reply));
    reply.type = 'S';
    msg.addr = table[best].addr;
    memcpy(reply.data, &msg, sizeof(msg));
    if(sendto(sockfd, &reply, sizeof(reply), 0, 
    (struct sockaddr *)addr, len) < 0) 
    {
        perror("sendto failed");
    }
    
}

void deregister_handle(int sockfd, struct pdu *in, struct sockaddr_in *addr, socklen_t len)
{
    struct content_msg msg;
    memcpy(&msg, in->data, sizeof(msg));
    msg.content[NAME_LEN - 1] = '\0';
    msg.peer[NAME_LEN - 1] = '\0';
    printf("Peer: %s \nContent: %s \n", msg.peer, msg.content);
    int i;

    for(i = 0; i < MAX_ENTRIES; i++)
    {
        if(table[i].in_use)
        {
            if(strcmp(msg.peer, table[i].peer) == 0 && strcmp(msg.content, table[i].content) == 0)
            {
                table[i].in_use = 0;
                send_reply(sockfd, 'A', addr, len);
                return;
            }
            
        }
    } 
    send_reply(sockfd, 'E', addr, len);
}

void list_handle(int sockfd, struct sockaddr_in *addr, socklen_t len)
{
    struct pdu reply;
    memset(&reply, 0, sizeof(reply));
    reply.type = 'O';
    int count = 0;
    
    for(int i = 0; i < MAX_ENTRIES; i++)
    {
        if(!table[i].in_use)
        {
         continue;
        }

        int found = 0;

        for(int j = 0; j < count; j++)
        {
            if(strcmp(reply.data + j * NAME_LEN, table[i].content) == 0)
            {
                found = 1; 
                break;
            }
           
        }

        if(!found && count < DATA_LEN / NAME_LEN)
        {
            strncpy(reply.data + count * NAME_LEN, table[i].content, NAME_LEN);
            count++;
        }
    } 

    if(sendto(sockfd, &reply, sizeof(reply), 0, 
    (struct sockaddr *)addr, len) < 0) 
    {
        perror("sendto failed");
    }
}

int main(int argc, char *argv[])
{
    int sockfd;
    int port = 15000;
    struct pdu data;
    struct sockaddr_in servaddr;
    
    if (argc > 1) port = atoi(argv[1]);

    if( (sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
    {
        perror("Index server socket creation failed");
        exit(EXIT_FAILURE);
    }

    memset(&servaddr, 0, sizeof(servaddr));

    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = INADDR_ANY;
    servaddr.sin_port = htons(port);

    if(bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr)) < 0)
    {
        perror("Index server bind failed");
        exit(EXIT_FAILURE);
    }

    while(1)
    {
        struct sockaddr_in clientaddr;
        socklen_t clientlen = sizeof(clientaddr);

        memset(&data, 0, sizeof(data));

        ssize_t n = recvfrom(sockfd, &data, sizeof(data), 0,
                     (struct sockaddr *)&clientaddr, &clientlen);
        if(n < 0)
        {
            perror("recvfrom failed.");
            continue;
        }
        
        printf("Data type: %c, bytes: %d\n", data.type, (int)n);

        switch(data.type){
            case 'R':
                printf("Registration request\n");
                register_handle(sockfd, &data, &clientaddr, clientlen);
                break;
            case 'S':
                printf("Search request\n");
                search_handle(sockfd, &data, &clientaddr, clientlen);
                break;
            case 'T':
                printf("Deregistration request\n");
                deregister_handle(sockfd, &data, &clientaddr, clientlen);
                break;
            case 'O':
                printf("Content list request\n");
                list_handle(sockfd, &clientaddr, clientlen);
                break;
            default:
                printf("Unknown request\n");
                send_reply(sockfd, 'E', &clientaddr, clientlen);
                break;

        }

        fflush(stdout);
    }

}
