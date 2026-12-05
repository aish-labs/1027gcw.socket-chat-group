#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <pthread.h>

#pragma comment(lib, "Ws2_32.lib")

#define close(fd) closesocket(fd)

// Automatic Winsock initialization and cleanup
static void init_winsock() __attribute__((constructor));
static void cleanup_winsock() __attribute__((destructor));

static void init_winsock() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        fprintf(stderr, "WSAStartup failed\n");
        exit(EXIT_FAILURE);
    }
}

static void cleanup_winsock() {
    WSACleanup();
}

#define SERVER_PORT 8080
#define MAX_CLIENTS 2

static SOCKET client_fds[MAX_CLIENTS];
static size_t client_count = 0;
static pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;

static int add_client(SOCKET client_fd) {
    int ret = -1;
    pthread_mutex_lock(&clients_mutex);
    if (client_count < MAX_CLIENTS) {
        client_fds[client_count++] = client_fd;
        ret = 0;
    }
    pthread_mutex_unlock(&clients_mutex);
    return ret;
}

static void remove_client(SOCKET client_fd) {
    pthread_mutex_lock(&clients_mutex);
    for (size_t i = 0; i < client_count; i++) {
        if (client_fds[i] == client_fd) {
            client_fds[i] = client_fds[--client_count];
            break;
        }
    }
    pthread_mutex_unlock(&clients_mutex);
}

static void broadcast(SOCKET sender_fd, const char *data, int len) {
    pthread_mutex_lock(&clients_mutex);
    for (size_t i = 0; i < client_count; i++) {
        SOCKET current_fd = client_fds[i];
        if (current_fd == sender_fd) continue;
        send(current_fd, data, len, 0);
    }
    pthread_mutex_unlock(&clients_mutex);
}

void *handle_client(void *args) {
    SOCKET client_fd = *(SOCKET *)args;
    free(args);

    char buffer[1024];

    while (1) {
        // 5. Receive data from the client
        int n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0) break;
        buffer[n] = '\0';
        printf("Received from client: %s\n", buffer);

        // 6. Send data to other clients
        broadcast(client_fd, buffer, n);
    }

    remove_client(client_fd);
    close(client_fd);
    return NULL;
}

int main() {
    SOCKET server_fd;
    struct sockaddr_in address;
    int addrlen = sizeof(address);

    // 1. Create socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == INVALID_SOCKET) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    // 2. Bind socket to an IP/Port
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(SERVER_PORT);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) == SOCKET_ERROR) {
        perror("Bind failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    // 3. Listen for incoming connections
    if (listen(server_fd, SOMAXCONN) == SOCKET_ERROR) {
        perror("Listening failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    printf("Server is listening on port %d...\n", SERVER_PORT);

    // 4. Accept connection loop
    while (1) {
        struct sockaddr_in client_addr;
        addrlen = sizeof(client_addr);
        SOCKET client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &addrlen);
        if (client_fd == INVALID_SOCKET) {
            perror("Accepting connection failed");
            close(server_fd);
            exit(EXIT_FAILURE);
        }

        if (add_client(client_fd) != 0) {
            fprintf(stderr, "Too many clients, rejecting connection\n");
            close(client_fd);
            continue;
        }

        SOCKET *arg = malloc(sizeof *arg);
        if (!arg) {
            perror("malloc() failed");
            remove_client(client_fd);
            close(client_fd);
            continue;
        }
        *arg = client_fd;

        pthread_t tid;
        if (pthread_create(&tid, NULL, handle_client, arg) != 0) {
            perror("pthread_create() failed");
            free(arg);
            remove_client(client_fd);
            close(client_fd);
            continue;
        }
        pthread_detach(tid);
    }

    close(server_fd);
}
