#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "protocol.h"

#define PORT 5000

typedef struct {
    char name[MAX_NAME];
    char ip[16];
    int port;
} UserEntry;

UserEntry directory[100];
int user_count = 0;

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1, addrlen = sizeof(address);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    bind(server_fd, (struct sockaddr *)&address, sizeof(address));
    listen(server_fd, 5);

    printf("[DISCOVERY] Server online on port %d\n", PORT);

    while(1) {
        new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen);
        Packet pkt;
        if (recv(new_socket, &pkt, sizeof(Packet), 0) > 0) {
            if (pkt.type == REG) {
                // Registration Logic
                strcpy(directory[user_count].name, pkt.sender);
                strcpy(directory[user_count].ip, inet_ntoa(address.sin_addr));
                directory[user_count].port = pkt.port;
                user_count++;

                printf("\n[NEW REGISTRATION]\n User: %s | IP: %s | Port: %d\n", 
                       pkt.sender, directory[user_count-1].ip, pkt.port);
            } 
            else if (pkt.type == QUERY) {
                // DNS-like Mapping Logic
                Packet res; memset(&res, 0, sizeof(Packet));
                res.type = QUERY;
                int found = 0;
                for(int i = 0; i < user_count; i++) {
                    if(strcmp(directory[i].name, pkt.receiver) == 0) {
                        sprintf(res.payload, "FOUND %s %d", directory[i].ip, directory[i].port);
                        found = 1; break;
                    }
                }
                if(!found) strcpy(res.payload, "NOT_FOUND");
                send(new_socket, &res, sizeof(Packet), 0);
            }
        }
        close(new_socket);
    }
    return 0;
}