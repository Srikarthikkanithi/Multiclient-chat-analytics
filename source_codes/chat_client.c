#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <time.h>
#include "protocol.h"

void register_discovery(char *u, char *p, int port) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in d; memset(&d, 0, sizeof(d));
    d.sin_family = AF_INET; d.sin_port = htons(5000);
    inet_pton(AF_INET, "127.0.0.1", &d.sin_addr);
    if(connect(s, (struct sockaddr *)&d, sizeof(d)) == 0) {
        Packet pkt; memset(&pkt, 0, sizeof(Packet));
        pkt.type = REG; pkt.port = port;
        strcpy(pkt.sender, u); strcpy(pkt.password, p);
        send(s, &pkt, sizeof(Packet), 0);
    }
    close(s);
}

int main(int argc, char *argv[]) {
    // Arguments: ./client <num_clients> <test_type> <mode>
    // e.g., ./client 10 load select
    int current_stress_count = (argc > 1) ? atoi(argv[1]) : 10;
    char *test_type = (argc > 2) ? argv[2] : "load";
    char *current_mode = (argc > 3) ? argv[3] : "select"; // Changed variable name to current_mode to match fprintf

    char u[MAX_NAME], p[MAX_NAME], input[MAX_BUF];
    srand(time(NULL) + getpid());
    int my_port = 9000 + (rand() % 1000);

    printf("Username: "); scanf("%s", u);
    printf("Password: "); scanf("%s", p);
    getchar();

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in serv; memset(&serv, 0, sizeof(serv));
    serv.sin_family = AF_INET; serv.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &serv.sin_addr);
    if (connect(sock, (struct sockaddr *)&serv, sizeof(serv)) < 0) return 1;

    Packet lp; memset(&lp, 0, sizeof(lp));
    lp.type = LOGIN; strcpy(lp.sender, u); strcpy(lp.password, p);
    send(sock, &lp, sizeof(Packet), 0);

    fd_set fds;
    int registered = 0;

    while(1) {
        printf("> "); fflush(stdout);
        FD_ZERO(&fds); FD_SET(0, &fds); FD_SET(sock, &fds);
        select(sock + 1, &fds, NULL, NULL, NULL);

        if(FD_ISSET(sock, &fds)) {
            Packet rp;
            if(recv(sock, &rp, sizeof(Packet), 0) <= 0) break;
            struct timespec end;
            clock_gettime(CLOCK_REALTIME, &end);
            
            double latency = (end.tv_sec - rp.timestamp.tv_sec) * 1000.0 + 
                            (end.tv_nsec - rp.timestamp.tv_nsec) / 1000000.0;

            // Generate Filename: client_latency_load_select.csv
            char lat_filename[128];
            sprintf(lat_filename, "client_latency_%s_%s.csv", test_type, current_mode);
            
            FILE *lf = fopen(lat_filename, "a");
            if(lf) {
                // Log: Mode, ClientCount, Latency
                fprintf(lf, "%s, %d, %f\n", current_mode, current_stress_count, latency);
                fclose(lf);
            }

            if(strcmp(rp.sender, "SERVER_AUTH") == 0) {
                printf("\r[ERROR] Incorrect password.\n"); break;
            }

            printf("\r"); // Clear line
            if(!registered && strcmp(rp.payload, "WELCOME_NEW") == 0) {
                register_discovery(u, p, my_port);
                registered = 1;
                printf("[SYSTEM] Registered with Discovery.\n");
            } else if(!registered && strcmp(rp.payload, "WELCOME_BACK") == 0) {
                registered = 1;
                printf("[SYSTEM] Welcome back!\n");
            } else if (rp.type == MSG_BROADCAST)
                printf("[BROADCAST from %s]: %s\n", rp.sender, rp.payload);
            else if (rp.type == MSG_PRIVATE)
                printf("[PRIVATE from %s]: %s\n", rp.sender, rp.payload);
            else if (rp.type == LIST_RES) {
                if (strcmp(rp.sender, "HISTORY") == 0)
                    printf("%s\n", rp.payload);
                else
                    printf("[SYSTEM]: %s\n", rp.payload);
            }
        }

        if(FD_ISSET(0, &fds)) {
            if (fgets(input, MAX_BUF, stdin) == NULL) break;
            input[strcspn(input, "\n")] = 0;
            if(strlen(input) == 0) continue;

            Packet pkt; memset(&pkt, 0, sizeof(Packet));
            strcpy(pkt.sender, u);

            if(strncmp(input, "/p ", 3) == 0) {
                pkt.type = MSG_PRIVATE;
                char *target = strtok(input + 3, " ");
                char *msg = strtok(NULL, "");
                if (target && msg) { strcpy(pkt.receiver, target); strcpy(pkt.payload, msg); }
                else { printf("Usage: /p <user> <msg>\n"); continue; }
            } 
            else if(strncmp(input, "/b ", 3) == 0) {
                pkt.type = MSG_BROADCAST; strcpy(pkt.payload, input + 3);
            } 
            else if(strcmp(input, "/list") == 0) {
                pkt.type = LIST_REQ;
            } 
            else if(strncmp(input, "/status ", 8) == 0) {
                pkt.type = STATUS_CHG;
                strcpy(pkt.status, input + 8);
            }
            else if(strcmp(input, "/history") == 0) {
                pkt.type = HISTORY_REQ;
            }
            else if(strcmp(input, "/exit") == 0) {
                pkt.type = EXIT; send(sock, &pkt, sizeof(Packet), 0); break;
            }
            clock_gettime(CLOCK_REALTIME, &pkt.timestamp);
            send(sock, &pkt, sizeof(Packet), 0);
        }
    }
    close(sock);
    return 0;
}