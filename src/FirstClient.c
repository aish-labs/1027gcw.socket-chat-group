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

static SOCKET client_fd = INVALID_SOCKET;

static void *receive_thread(void *args) {
    (void)args;
    char buffer[1024];

    while (1) {
        int n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0) {
            printf("\nDisconnected from server.\n");
            close(client_fd);
            cleanup_winsock();
            exit(EXIT_SUCCESS);
        }
        buffer[n] = '\0';
        printf("\n[Other client]: %s\n> ", buffer);
        fflush(stdout);
    }
    return NULL;
}

int main() {
    struct sockaddr_in server_address;
    char input[1024];

    // 1. Create the socket
    client_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (client_fd == INVALID_SOCKET) {
        fprintf(stderr, "Socket creation failed: %d\n", WSAGetLastError());
        exit(EXIT_FAILURE);
    }

    // 2. Configure server address
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(SERVER_PORT);
    server_address.sin_addr.s_addr = inet_addr("127.0.0.1");

    // 3. Connect to the server
    if (connect(client_fd, (struct sockaddr *)&server_address, sizeof(server_address)) == SOCKET_ERROR) {
        fprintf(stderr, "Connection failed: %d\n", WSAGetLastError());
        close(client_fd);
        exit(EXIT_FAILURE);
    }
    printf("Connected to the server. Type a message and press Enter (\"Exit Server\" to exit).\n");

    // 4. Start the receiver thread
    pthread_t tid;
    if (pthread_create(&tid, NULL, receive_thread, NULL) != 0) {
        fprintf(stderr, "pthread_create() failed\n");
        close(client_fd);
        exit(EXIT_FAILURE);
    }
    pthread_detach(tid);

    // 5. Read from keyboard and send
    while (1) {
        printf("> ");
        fflush(stdout);

        if (fgets(input, sizeof(input), stdin) == NULL) break;
        input[strcspn(input, "\r\n")] = '\0';

        if (input[0] == '\0') continue;
        if (strcmp(input, "Exit Server") == 0) break;

        if (send(client_fd, input, (int)strlen(input), 0) == SOCKET_ERROR) {
            fprintf(stderr, "Send failed: %d\n", WSAGetLastError());
            break;
        }
    }

    close(client_fd);
}
