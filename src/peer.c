#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/select.h>
#include "pdu.h"

#define MAX_LOCAL 20

struct local_entry 
{
    int in_use;
    int sock;
    char peer[NAME_LEN];
    char content[NAME_LEN];
};

struct local_entry local[MAX_LOCAL];


void list_content(int sockfd)
{
    struct pdu data;
    memset(&data, 0, sizeof(data));
    data.type = 'O';

    if (write(sockfd, &data, sizeof(data)) < 0)
    {
        perror("write failed");
        exit(EXIT_FAILURE);
    }


    if (read(sockfd, &data, sizeof(data)) < 0)
    {
        perror("read failed");
        exit(EXIT_FAILURE);
    }

    if (data.type != 'O')
    {
        fprintf(stderr, "Unexpected reply\n");
        exit(EXIT_FAILURE);
    }

    int count = 0;
    for (int i = 0; i < DATA_LEN / NAME_LEN; i++)
    {
        char *name = data.data + i * NAME_LEN;
        if(name[0] != '\0')
        {
            printf("%.10s\n", name);
            count++;
        }
    }

    if(count == 0) printf("Nothing registered\n");
}

void register_content(int udp_sock, char *peer_name, char *content)
{
    FILE *fp = fopen(content, "rb");
    if (fp == NULL)
    {
        printf("No such file: %s\n", content);
        return;
    }
    fclose(fp);

    int tcp_sock;
    struct sockaddr_in reg_addr;

    int has_space = 0;
    for (int i = 0; i < MAX_LOCAL; i++)
    {
        if (!local[i].in_use)
            has_space = 1;
    }
    if (!has_space)
    {
        printf("Cannot register any more files\n");
        return;
    }

    tcp_sock = socket(AF_INET, SOCK_STREAM, 0);
    if(tcp_sock < 0)
    {
        perror("TCP socket failed");
        return;
    }

    memset(&reg_addr, 0, sizeof(reg_addr));
    reg_addr.sin_family = AF_INET;
    reg_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    reg_addr.sin_port = htons(0);

    if (bind(tcp_sock, (struct sockaddr *)&reg_addr, sizeof(reg_addr)) < 0)
    {
        perror("TCP bind failed");
        close(tcp_sock);
        return;
    }

    if (listen(tcp_sock, 5) < 0)
    {
        perror("listen failed");
        close(tcp_sock);
        return;
    }

    struct sockaddr_in my_addr;
    socklen_t alen = sizeof(my_addr);
    if (getsockname(udp_sock, (struct sockaddr *)&my_addr, &alen) < 0)
    {
        perror("getsockname UDP failed");
        close(tcp_sock);
        return;
    }

    alen = sizeof(reg_addr);
    if (getsockname(tcp_sock, (struct sockaddr *)&reg_addr, &alen) < 0)
    {
        perror("getsockname TCP failed");
        close(tcp_sock);
        return;
    }

    reg_addr.sin_addr = my_addr.sin_addr;

    printf("%s (%s) at %s: %d\n", content, peer_name, inet_ntoa(reg_addr.sin_addr), ntohs(reg_addr.sin_port));

    struct content_msg msg;
    memset(&msg, 0, sizeof(msg));
    strncpy(msg.peer, peer_name, NAME_LEN - 1);
    strncpy(msg.content, content, NAME_LEN - 1);
    msg.addr = reg_addr;

    struct pdu data;
    memset(&data, 0, sizeof(data));
    data.type = 'R';
    memcpy(data.data, &msg, sizeof(msg));

    if (write(udp_sock, &data, sizeof(data)) < 0 ||
        read(udp_sock, &data, sizeof(data)) < 0)
    {
        perror("registration failed");
        close(tcp_sock);
        return;
    }

    if (data.type == 'A')
    {
        printf("Registered %s\n", content);
        for(int i = 0; i < MAX_LOCAL; i++)
        {
            if(!local[i].in_use)
            {
                local[i].in_use = 1;
                local[i].sock = tcp_sock;
                strcpy(local[i].peer, msg.peer);
                strcpy(local[i].content, msg.content);
                break;
            }
        }
    }
    else
    {
        printf("Rejected: change your name with N <name>, then register again\n");
        close(tcp_sock);
    }
}

void deregister_content(int udp_sock, int slot)
{
    struct content_msg msg;
    memset(&msg, 0, sizeof(msg));
    strncpy(msg.peer, local[slot].peer, NAME_LEN - 1);
    strncpy(msg.content, local[slot].content, NAME_LEN - 1);

    struct pdu data;
    memset(&data, 0, sizeof(data));
    data.type = 'T';
    memcpy(data.data, &msg, sizeof(msg));

    if (write(udp_sock, &data, sizeof(data)) < 0 ||
        read(udp_sock, &data, sizeof(data)) < 0)
    {
        perror("deregistration failed");
        return;
    }

    if (data.type == 'A')
    {
        printf("Deregistered %s\n", local[slot].content);
        close(local[slot].sock);
        local[slot].in_use = 0;
    }
    else
    {
        printf("Server did not deregister %s\n", local[slot].content);
    }
}

void deregister_all(int udp_sock)
{
    for(int i = 0; i < MAX_LOCAL; i++)
    {
        if(local[i].in_use == 1)
        {
            deregister_content(udp_sock, i);
        }
    }
}

int write_all(int fd, const void *buf, size_t len)
{
    size_t done = 0;

    while (done < len)
    {
        ssize_t n = write(fd, (const char*)buf + done, len - done);
        if(n <= 0)
        {
            return -1;
        }
        done += n;
    }
    return 0;
}

int read_all(int fd, void *buf, size_t len)
{
    size_t done = 0;

    while (done < len)
    {
        ssize_t n = read(fd, (char*)buf + done, len - done);
        if(n <= 0)
        {
            return -1;
        }
        done += n;
    }
    return 0;
}

void content_server(int slot)
{
    int conn = accept(local[slot].sock, NULL, NULL);
    if(conn < 0)
    {
        perror("accept failed");
        return;
    }
    
    pid_t pid = fork();
    if (pid < 0)
    {
		perror("failed to fork");
		close(conn);
		return;
	}
	if (pid > 0)
	{
		close(conn);
		return;
	}

    struct pdu data;
    struct content_msg msg;
    FILE *fp = NULL;

    if(read_all(conn, &data, sizeof(data)) == 0 && data.type == 'D')
    {
        memcpy(&msg, data.data, sizeof(msg));
        msg.content[NAME_LEN - 1] = '\0';
        if(strcmp(local[slot].content, msg.content) == 0)
        {
            fp = fopen(local[slot].content, "rb");
        }
    }

    char type;
    if(fp == NULL)
    {
        type = 'E';
        write_all(conn, &type, 1);
    }
    else
    {
        type = 'C';
        write_all(conn, &type, 1);
        
        char buf[1024];
        size_t n;

        while((n = fread(buf, 1, sizeof(buf), fp)) > 0)
        {
            if(write_all(conn, buf, n) < 0)
            {
                break;
            }
        }
        fclose(fp);
    }

    close(conn);
    _exit(0);
}



void download_content(int udp_sock, char *peer_name, char *content)
{
    for(int i = 0; i < MAX_LOCAL; i++)
    {
        if(local[i].in_use && strcmp(local[i].content, content) == 0)
        {
            printf("%s is already registered here\n", content);
            return;
        }
    }

    struct content_msg msg;
    memset(&msg, 0, sizeof(msg));
    strncpy(msg.peer, peer_name, NAME_LEN - 1);
    strncpy(msg.content, content, NAME_LEN - 1);

    struct pdu data;
    memset(&data, 0, sizeof(data));
    data.type = 'S';
    memcpy(data.data, &msg, sizeof(msg));

    if (write(udp_sock, &data, sizeof(data)) < 0 ||
        read(udp_sock, &data, sizeof(data)) < 0)
    {
        perror("search failed");
        return;
    }

    if(data.type != 'S')
    {
        printf("%s not found\n", content);
        return;
    }

    memcpy(&msg, data.data, sizeof(msg));

    printf("Server is at %s:%d\n",
        inet_ntoa(msg.addr.sin_addr), ntohs(msg.addr.sin_port));

    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0)
    {
        perror("TCP socket failed");
        return;
    }

    if (connect(s, (struct sockaddr *)&msg.addr, sizeof(msg.addr)) < 0)
    {
        perror("TCP connect failed");
        close(s);
        return;
    }

    memset(&data, 0, sizeof(data));
    data.type = 'D';
    memcpy(data.data, &msg, sizeof(msg));

    if (write_all(s, &data, sizeof(data)) < 0)
    {
        perror("download request failed");
        close(s);
        return;
    }

    char type;
    if(read_all(s, &type, 1) < 0 || type != 'C')
    {
        printf("Server could not send %s\n", content);
        close(s);
        return;
    }

    FILE *fp = fopen(content, "wb");
    if(fp == NULL)
    {
        perror("cannot create file");
        close(s);
        return;
    }

    char buf[1024];
    ssize_t n;
    int ok = 1;

    while((n = read(s, buf, sizeof(buf))) > 0)
    {
        if (fwrite(buf, 1, n, fp) != (size_t)n)
        {
            ok = 0;
            break;
        }
    }

    if(fclose(fp) != 0)
    {
        ok = 0;
    }
    close(s);

    if(n < 0 || !ok)
    {
        remove(content);
        printf("Download of %s failed\n", content);
        return;
    }

    printf("Downloaded %s\n", content);  
    register_content(udp_sock, peer_name, content); 
}


int main(int argc, char *argv[])
{
    int sockfd;
    int running = 1;
    struct sockaddr_in servaddr;

    if (argc != 3)
    {
        fprintf(stderr, "Usage: %s <server_ip> <port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    char *ipaddr = argv[1];
    int port = atoi(argv[2]);

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if(sockfd < 0)
    {
        perror("socket creation failed");
        exit(EXIT_FAILURE);
    }

    memset(&servaddr, 0, sizeof(servaddr));

    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(port);
    if (inet_pton(AF_INET, ipaddr, &servaddr.sin_addr) != 1)
    {
        fprintf(stderr, "Invalid IP address\n");
        exit(EXIT_FAILURE);
    }

    if(connect(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr)) < 0)
    {
        perror("socket connect failed");
        exit(EXIT_FAILURE);
    }

    char peer_name[NAME_LEN];
    char name[100];
    char line[100];
    
    setvbuf(stdin, NULL, _IONBF, 0);
    signal(SIGPIPE, SIG_IGN);
    signal(SIGCHLD, SIG_IGN);
 
    
    printf("Peer name:");
    fflush(stdout);
    if (fgets(line, sizeof(line), stdin) == NULL)
        exit(EXIT_FAILURE);
    
    if(sscanf(line, "%9s", peer_name) != 1)
    {
        fprintf(stderr, "Please enter a peer name\n");
        exit(EXIT_FAILURE);
    }    

    printf(">");
    fflush(stdout);

    while(running)
    {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(0, &rfds);
        for(int i = 0; i < MAX_LOCAL; i++)
        {
            if(local[i].in_use)
            {
                FD_SET(local[i].sock, &rfds);
            }
        }

        if(select(FD_SETSIZE, &rfds, NULL, NULL, NULL) < 0)
        {
            perror("select failed");
            break;
        }

        for(int i = 0; i < MAX_LOCAL; i++)
        {
            if(local[i].in_use && FD_ISSET(local[i].sock, &rfds))
            {
                content_server(i);
            }
        }

        if(FD_ISSET(0, &rfds))
        {
            if (fgets(line, sizeof(line), stdin) == NULL)
                break;

            switch(line[0])
            {
                case 'O':
                    list_content(sockfd);
                    break;
                case 'R':
                    if (sscanf(line + 1, "%99s", name) != 1 || strlen(name) >= NAME_LEN)
                        printf("Usage: R <filename, max 9 characters>\n");
                    else
                        register_content(sockfd, peer_name, name);
                    break;
                case 'T':
                    if (sscanf(line + 1, "%99s", name) != 1 || strlen(name) >= NAME_LEN)
                    {
                        printf("Usage: T <filename, max 9 characters>\n");
                    }  
                    else
                    {
                        int slot = -1;
                        for(int i = 0; i < MAX_LOCAL; i++)
                        {
                            if(local[i].in_use && strcmp(local[i].content, name) == 0)
                            {
                                slot = i;
                            }
                        }
                        if(slot == -1)
                        {
                            printf("Content not registered locally\n");
                        }
                        else
                            deregister_content(sockfd, slot);
                    }
                    break;
                case 'D':
                    if (sscanf(line + 1, "%99s", name) != 1 || strlen(name) >= NAME_LEN)
                        printf("Usage: D <filename, max 9 characters>\n");
                    else
                        download_content(sockfd, peer_name, name);
                    break;
                case 'N':
                    if (sscanf(line + 1, "%99s", name) != 1 || strlen(name) >= NAME_LEN)
                        printf("Usage: N <name, max 9 characters>\n");
                    else
                    {
                        strcpy(peer_name, name);
                        printf("Peer name is now %s\n", peer_name);
                    }
                    break;
                
                case 'Q':
                    running = 0;
                    break;
                default:
                    printf("Available commands: \nO: list_content \nR <file>: register\nT <file>: deregister\nD <file>: download\nN <name>: change peer name\nQ: Quit\n");
                    break;
            }  

            if(running)
            {
                printf(">");
                fflush(stdout);
            }
        }

    }

    deregister_all(sockfd);
    close(sockfd);
    return 0;
}

