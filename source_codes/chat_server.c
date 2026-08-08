#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <sys/select.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/mman.h> 
#include <errno.h>
#include <time.h>
#include "protocol.h"
#include <sys/resource.h>
#include <dirent.h>


#define PORT 8080
#define MAX_CLIENTS 100
#define MAX_USERS 100

// --- Data Structures ---
typedef struct {
    char username[MAX_NAME];
    char password[MAX_NAME];
} AuthDB;

AuthDB *session_db;
int *db_count;
pthread_mutex_t *db_mutex_ptr;

typedef struct {
    int socket;
    char username[MAX_NAME];
    int is_auth;
    char status[16]; 
} Client;

Client *clients; 
pthread_mutex_t *clients_mutex_ptr; 
int relay_pipe[2]; 

// --- Helpers ---
void sigchld_handler(int s) {
    int saved_errno = errno;
    while(waitpid(-1, NULL, WNOHANG) > 0);
    errno = saved_errno;
}

// LOGGING FUNCTION - ONLY CALLED FOR CHAT MESSAGES NOW
void save_history(const char* event_type, const char* user, const char* target, const char* data) {
    FILE *f = fopen("chat_history.txt", "a");
    if (f) {
        time_t now = time(NULL);
        char *ts = ctime(&now);
        ts[strlen(ts)-1] = '\0'; // Remove newline
        fprintf(f, "[%s] [%s] From: %s | To: %s | Msg: %s\n", 
                ts, event_type, user, target, data);
        fclose(f);
    }
}

void parent_relay(Packet *pkt) {
    pthread_mutex_lock(clients_mutex_ptr);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].socket > 0 && clients[i].is_auth) {
            if (pkt->type == MSG_PRIVATE) {
                if (strcmp(clients[i].username, pkt->receiver) == 0) {
                    send(clients[i].socket, pkt, sizeof(Packet), 0);
                }
            } else if (pkt->type == MSG_BROADCAST) {
                if (strcmp(clients[i].username, pkt->sender) != 0) {
                    send(clients[i].socket, pkt, sizeof(Packet), 0);
                }
            }
        }
    }
    pthread_mutex_unlock(clients_mutex_ptr);
}

void relay_packet(Packet *pkt, int sender_sd) {
    pthread_mutex_lock(clients_mutex_ptr);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].socket > 0 && clients[i].is_auth && clients[i].socket != sender_sd) {
            if (pkt->type == MSG_PRIVATE) {
                if (strcmp(clients[i].username, pkt->receiver) == 0) {
                    send(clients[i].socket, pkt, sizeof(Packet), 0);
                    break; 
                }
            } else {
                send(clients[i].socket, pkt, sizeof(Packet), 0);
            }
        }
    }
    pthread_mutex_unlock(clients_mutex_ptr);
}

// --- CENTRAL LOGIC ---
int process_packet(int sd, int idx, Packet *pkt, int is_fork) {
    if (pkt->type == LOGIN) {
        pthread_mutex_lock(db_mutex_ptr);
        int found = -1;
        for(int i = 0; i < *db_count; i++) {
            if(strcmp(session_db[i].username, pkt->sender) == 0) { 
                found = i; 
                break; 
            }
        }

        Packet res; 
        memset(&res, 0, sizeof(Packet));
        res.type = LIST_RES; 
        strcpy(res.sender, "SERVER");

        if (found != -1) {
            if (strcmp(session_db[found].password, pkt->password) != 0) {
                printf("\n[AUTH_FAILURE] Denied user '%s'\n", pkt->sender);
                strcpy(res.sender, "SERVER_AUTH");
                strcpy(res.payload, "ERR_PASS");
                send(sd, &res, sizeof(Packet), 0);
                pthread_mutex_unlock(db_mutex_ptr);
                return 0; 
            }
            printf("[AUTH_SUCCESS] User '%s' re-authenticated.\n", pkt->sender);
            strcpy(res.payload, "WELCOME_BACK");
        } else {
            strcpy(session_db[*db_count].username, pkt->sender);
            strcpy(session_db[*db_count].password, pkt->password);
            (*db_count)++;
            printf("[AUTH_SUCCESS] New User '%s' registered.\n", pkt->sender);
            strcpy(res.payload, "WELCOME_NEW");
        }
        pthread_mutex_unlock(db_mutex_ptr);
        
        pthread_mutex_lock(clients_mutex_ptr);
        strcpy(clients[idx].username, pkt->sender);
        clients[idx].is_auth = 1; 
        strcpy(clients[idx].status, "online"); 
        pthread_mutex_unlock(clients_mutex_ptr);
        
        send(sd, &res, sizeof(Packet), 0);
    } 
    else if (pkt->type == MSG_BROADCAST) {
        printf("[LOG] BROADCAST from %s: %s\n", pkt->sender, pkt->payload);
        save_history("BROADCAST", pkt->sender, "ALL", pkt->payload);
        if (is_fork) {
            write(relay_pipe[1], pkt, sizeof(Packet));
        } else {
            relay_packet(pkt, sd);
        }
    } 
    else if (pkt->type == MSG_PRIVATE) {
        printf("[LOG] PRIVATE from %s to %s: %s\n", pkt->sender, pkt->receiver, pkt->payload);
        save_history("PRIVATE", pkt->sender, pkt->receiver, pkt->payload);
        if (is_fork) {
            write(relay_pipe[1], pkt, sizeof(Packet));
        } else {
            relay_packet(pkt, sd);
        }
    }
    else if (pkt->type == STATUS_CHG) {
        pthread_mutex_lock(clients_mutex_ptr);
        strcpy(clients[idx].status, pkt->status);
        pthread_mutex_unlock(clients_mutex_ptr);
        printf("[LOG] User %s changed status to: %s\n", pkt->sender, pkt->status);
    }
    else if (pkt->type == LIST_REQ) {
        printf("[LOG] LIST_REQ from %s\n", pkt->sender);
        Packet res; 
        memset(&res, 0, sizeof(Packet));
        res.type = LIST_RES; 
        strcpy(res.sender, "SERVER");
        strcpy(res.payload, "Online: ");
        
        pthread_mutex_lock(clients_mutex_ptr);
        for(int i = 0; i < MAX_CLIENTS; i++) {
            if(clients[i].socket > 0 && clients[i].is_auth) {
                strcat(res.payload, clients[i].username); 
                strcat(res.payload, "(");
                strcat(res.payload, clients[i].status);
                strcat(res.payload, ") ");
            }
        }
        pthread_mutex_unlock(clients_mutex_ptr);
        send(sd, &res, sizeof(Packet), 0);
    }else if (pkt->type == HISTORY_REQ) {
        printf("[LOG] USER HISTORY_REQ from %s\n", pkt->sender);
        FILE *f = fopen("chat_history.txt", "r");
        if (!f) {
            Packet res; memset(&res, 0, sizeof(Packet));
            res.type = LIST_RES; strcpy(res.sender, "SERVER");
            strcpy(res.payload, "No history available.");
            send(sd, &res, sizeof(Packet), 0);
        } else {
            char line[MAX_BUF + 128];
            Packet res;
            while (fgets(line, sizeof(line), f)) {
                if (strstr(line, pkt->sender)) {
                    memset(&res, 0, sizeof(Packet));
                    res.type = LIST_RES;
                    strcpy(res.sender, "HISTORY");
                    strncpy(res.payload, line, MAX_BUF - 1);
                    send(sd, &res, sizeof(Packet), 0);
                    usleep(1000); 
                }
            }
            fclose(f);
        }
    }
    return 1;
}

void run_select_mode(int sfd) {
    fd_set master_fds, read_fds;
    int max_fd = sfd;
    FD_ZERO(&master_fds); 
    FD_SET(sfd, &master_fds);
    printf("[MODE_SELECT] Active.\n");

    while(1) {
        read_fds = master_fds;
        if (select(max_fd + 1, &read_fds, NULL, NULL, NULL) < 0) continue;
        for (int i = 0; i <= max_fd; i++) {
            if (FD_ISSET(i, &read_fds)) {
                if (i == sfd) {
                    int ns = accept(sfd, NULL, NULL);
                    pthread_mutex_lock(clients_mutex_ptr);
                    int slot = -1;
                    for(int j=0; j<MAX_CLIENTS; j++) if(clients[j].socket == 0) { clients[j].socket = ns; slot = j; break; }
                    pthread_mutex_unlock(clients_mutex_ptr);
                    if (slot != -1) { 
                        FD_SET(ns, &master_fds); if (ns > max_fd) max_fd = ns; 
                    } else close(ns);
                } else {
                    Packet pkt; 
                    int idx = -1;
                    for(int j=0; j<MAX_CLIENTS; j++) if(clients[j].socket == i) { idx = j; break; }
                    if (recv(i, &pkt, sizeof(Packet), 0) <= 0) {
                        printf("[LOG] Client disconnected from slot %d\n", idx);
                        close(i); FD_CLR(i, &master_fds);
                        if(idx != -1) { clients[idx].socket = 0; clients[idx].is_auth = 0; }
                    } else {
                        if (process_packet(i, idx, &pkt, 0) == 0) {
                            close(i); FD_CLR(i, &master_fds);
                            clients[idx].socket = 0; clients[idx].is_auth = 0;
                        }
                    }
                }
            }
        }
    }
}

void* handle_client_thread(void* arg) {
    int idx = *(int*)arg; 
    int sd = clients[idx].socket; 
    Packet pkt;
    while(recv(sd, &pkt, sizeof(Packet), 0) > 0) {
        if (process_packet(sd, idx, &pkt, 0) == 0) break;
    }
    close(sd);
    pthread_mutex_lock(clients_mutex_ptr);
    clients[idx].socket = 0; clients[idx].is_auth = 0;
    pthread_mutex_unlock(clients_mutex_ptr);
    free(arg); 
    return NULL;
}

int get_active_auth_count() {
    int count = 0;
    pthread_mutex_lock(clients_mutex_ptr);
    for(int i = 0; i < MAX_CLIENTS; i++) {
        if(clients[i].socket > 0 && clients[i].is_auth) count++;
    }
    pthread_mutex_unlock(clients_mutex_ptr);
    return count;
}



void* monitor_performance(void* arg) {
    char *combined_info = (char*)arg;
    char filename[128];
    snprintf(filename, sizeof(filename), "server_metrics_%s.csv", combined_info);

    int is_stress = (strstr(combined_info, "stress") != NULL);
    int is_fork = (strstr(combined_info, "fork") != NULL);

    struct rusage usage;
    struct timespec ts;
    double last_cpu_time = 0, last_real_time = 0;

    // Give the server a second to initialize before first reading
    sleep(1);

    while(1) {
        // --- 1. CPU CALCULATION ---
        getrusage(RUSAGE_SELF, &usage);
        double cpu_time = usage.ru_utime.tv_sec + usage.ru_utime.tv_usec / 1000000.0 +
                          usage.ru_stime.tv_sec + usage.ru_stime.tv_usec / 1000000.0;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        double real_time = ts.tv_sec + ts.tv_nsec / 1000000000.0;

        double cpu_usage_pct = 0.0;
        if (last_real_time > 0) {
            double delta_real = real_time - last_real_time;
            double delta_cpu = cpu_time - last_cpu_time;
            if (delta_real > 0) cpu_usage_pct = (delta_cpu / delta_real) * 100.0;
        }
        last_cpu_time = cpu_time;
        last_real_time = real_time;

        // --- 2. MEMORY CALCULATION (RSS & PSS) ---
        long total_pss = 0, total_rss = 0;
        char path[512];
        char line[256];

        if (is_fork) {
            // Scan /proc to find all children and sum their memory
            pid_t my_pid = getpid();
            DIR* dir = opendir("/proc");
            struct dirent* entry;

            if (dir) {
                while ((entry = readdir(dir)) != NULL) {
                    // Check if folder name is a numeric PID
                    if (entry->d_type == DT_DIR && atoi(entry->d_name) > 0) {
                        snprintf(path, sizeof(path), "/proc/%s/status", entry->d_name);
                        FILE* f = fopen(path, "r");
                        if (f) {
                            pid_t ppid = 0;
                            while (fgets(line, sizeof(line), f)) {
                                if (strncmp(line, "PPid:", 5) == 0) sscanf(line + 5, "%d", &ppid);
                            }
                            fclose(f);

                            // If this process is the parent or a direct child
                            if (atoi(entry->d_name) == my_pid || ppid == my_pid) {
                                // Get PSS and RSS from smaps_rollup
                                snprintf(path, sizeof(path), "/proc/%s/smaps_rollup", entry->d_name);
                                FILE* smaps = fopen(path, "r");
                                if (smaps) {
                                    while (fgets(line, sizeof(line), smaps)) {
                                        if (strncmp(line, "Rss:", 4) == 0) {
                                            long val; sscanf(line + 4, "%ld", &val);
                                            total_rss += val;
                                        }
                                        if (strncmp(line, "Pss:", 4) == 0) {
                                            long val; sscanf(line + 4, "%ld", &val);
                                            total_pss += val;
                                        }
                                    }
                                    fclose(smaps);
                                }
                            }
                        }
                    }
                }
                closedir(dir);
            }
        } else {
            // Select/Thread mode: Just read the current process rollup
            FILE* smaps = fopen("/proc/self/smaps_rollup", "r");
            if (smaps) {
                while (fgets(line, sizeof(line), smaps)) {
                    if (strncmp(line, "Rss:", 4) == 0) sscanf(line + 4, "%ld", &total_rss);
                    if (strncmp(line, "Pss:", 4) == 0) sscanf(line + 4, "%ld", &total_pss);
                }
                fclose(smaps);
            }
        }

        // --- 3. LOGGING TO CSV ---
        int active_clients = get_active_auth_count();
        FILE* fp = fopen(filename, "a");
        if (fp) {
            if (is_stress) {
                // Stress Format: Clients, CPU%, PSS, RSS
                fprintf(fp, "%d, %.4f, %ld, %ld\n", active_clients, cpu_usage_pct, total_pss, total_rss);
            } else {
                // Load Format: Timestamp, Clients, CPU%, PSS, RSS
                fprintf(fp, "%ld, %d, %.4f, %ld, %ld\n", (long)time(NULL), active_clients, cpu_usage_pct, total_pss, total_rss);
            }
            fclose(fp);
        }

        // Sampling rate: 0.5s for stress, 2s for load
        is_stress ? usleep(500000) : sleep(2);
    }
    return NULL;
}
int main(int argc, char *argv[]) {
    if (argc < 2) { 
        printf("Usage: %s <mode: select|fork|thread> [test_type]\n", argv[0]); 
        return 1; 
    }

    // Capture mode and test type for benchmarking
    char *mode = argv[1];
    char *test_type = (argc > 2) ? argv[2] : "load";

    clients = mmap(NULL, sizeof(Client) * MAX_CLIENTS, PROT_READ|PROT_WRITE, MAP_SHARED|MAP_ANONYMOUS, -1, 0);
    session_db = mmap(NULL, sizeof(AuthDB) * MAX_USERS, PROT_READ|PROT_WRITE, MAP_SHARED|MAP_ANONYMOUS, -1, 0);
    db_count = mmap(NULL, sizeof(int), PROT_READ|PROT_WRITE, MAP_SHARED|MAP_ANONYMOUS, -1, 0);
    *db_count = 0;

    clients_mutex_ptr = mmap(NULL, sizeof(pthread_mutex_t), PROT_READ|PROT_WRITE, MAP_SHARED|MAP_ANONYMOUS, -1, 0);
    db_mutex_ptr = mmap(NULL, sizeof(pthread_mutex_t), PROT_READ|PROT_WRITE, MAP_SHARED|MAP_ANONYMOUS, -1, 0);
    
    pthread_mutexattr_t mattr; 
    pthread_mutexattr_init(&mattr);
    pthread_mutexattr_setpshared(&mattr, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(clients_mutex_ptr, &mattr);
    pthread_mutex_init(db_mutex_ptr, &mattr);

    pipe(relay_pipe);
    signal(SIGCHLD, sigchld_handler);

    int sfd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_port = htons(PORT), .sin_addr.s_addr = INADDR_ANY };
    int opt = 1; 
    setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    bind(sfd, (struct sockaddr *)&addr, sizeof(addr)); 
    listen(sfd, 10);
    setbuf(stdout, NULL);

    // Initialize Benchmarking Thread
    char *combined_info = malloc(64);
    sprintf(combined_info, "%s_%s", test_type, mode); 
    pthread_t mon_tid; 
    pthread_create(&mon_tid, NULL, monitor_performance, (void*)combined_info);

    printf("[SERVER_START] Running in %s mode for %s test...\n", mode, test_type);

    if (strcmp(mode, "select") == 0) {
        run_select_mode(sfd);
    } 
    else if (strcmp(mode, "fork") == 0) {
        while(1) {
            fd_set fds; 
            FD_ZERO(&fds); 
            FD_SET(sfd, &fds); 
            FD_SET(relay_pipe[0], &fds);
            int max_fd = (sfd > relay_pipe[0]) ? sfd : relay_pipe[0];

            if (select(max_fd + 1, &fds, NULL, NULL, NULL) < 0) continue;

            if (FD_ISSET(relay_pipe[0], &fds)) {
                Packet pkt;
                if (read(relay_pipe[0], &pkt, sizeof(Packet)) > 0) {
                    parent_relay(&pkt);
                }
            }

            if (FD_ISSET(sfd, &fds)) {
                int ns = accept(sfd, NULL, NULL);
                pthread_mutex_lock(clients_mutex_ptr);
                int slot = -1;
                for(int i=0; i<MAX_CLIENTS; i++) if(clients[i].socket == 0) { clients[i].socket = ns; slot = i; break; }
                pthread_mutex_unlock(clients_mutex_ptr);

                if (slot != -1) {
                    if (fork() == 0) { 
                        close(sfd); 
                        close(relay_pipe[0]);
                        Packet pkt;
                        while(recv(ns, &pkt, sizeof(Packet), 0) > 0) {
                            if (process_packet(ns, slot, &pkt, 1) == 0) break;
                        }
                        pthread_mutex_lock(clients_mutex_ptr);
                        clients[slot].socket = 0; clients[slot].is_auth = 0;
                        pthread_mutex_unlock(clients_mutex_ptr);
                        close(ns); 
                        exit(0);
                    } 
                } else close(ns);
            }
        }
    } else { // thread mode
        while(1) {
            int ns = accept(sfd, NULL, NULL);
            pthread_mutex_lock(clients_mutex_ptr);
            int slot = -1;
            for(int i=0; i<MAX_CLIENTS; i++) if(clients[i].socket == 0) { clients[i].socket = ns; slot = i; break; }
            pthread_mutex_unlock(clients_mutex_ptr);
            if (slot != -1) { 
                pthread_t t; 
                int *a = malloc(sizeof(int)); 
                *a = slot; 
                pthread_create(&t, NULL, handle_client_thread, a); 
                pthread_detach(t); 
            } else close(ns);
        }
    }
    return 0;
}