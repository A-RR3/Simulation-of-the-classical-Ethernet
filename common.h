#ifndef COMMON_H
#define COMMON_H

#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET socket_handle_t;
typedef int socklen_t;
#define close_socket closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int socket_handle_t;
#define close_socket close
#endif

#define MAX_STATIONS 10
#define MAX_LINE_LEN 256
#define SLOT_TIME_MS 100
#define POST_SENSE_TX_DELAY_MS 20
#define PART_GAP_MS 40
#define TRANSFER_GAP_MS 40
#define STARTUP_SYNC_MS 500
#define START_ALIGN_WINDOW_MS 1000
#define QUIET_EXIT_POLL_MS 100
#define QUIET_EXIT_TOTAL_MS 2000
#define MAX_COLLISIONS 16
#define MAX_PAYLOAD_LEN 64

typedef enum {
    MSG_REGISTER = 1,
    MSG_REGISTER_ACK = 2,
    MSG_SENSE = 3,
    MSG_SENSE_REPLY = 4,
    MSG_FRAME_PART = 5,
    MSG_COLLISION = 6,
    MSG_DELIVER = 7
} MessageType;

typedef struct {
    int msg_type;
    int station_id;
    int frame_id;
    int source_station;
    int dest_station;
    int part_no;
    int collision_count;
    int listen_port;
    int bus_busy;
    char payload[MAX_PAYLOAD_LEN];
} BusMessage;

typedef struct {
    int frame_id;
    int dest_station;
} FrameSpec;

static inline void fatal(const char *message) {
    perror(message);
    exit(EXIT_FAILURE);
}

static inline void fatal_socket(const char *message) {
#ifdef _WIN32
    fprintf(stderr, "%s failed: Winsock error %d\n", message, WSAGetLastError());
#else
    perror(message);
#endif
    exit(EXIT_FAILURE);
}

static inline void network_init(void) {
#ifdef _WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        fatal_socket("WSAStartup");
    }
#endif
}

static inline void network_cleanup(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

static inline bool socket_is_invalid(socket_handle_t fd) {
#ifdef _WIN32
    return fd == INVALID_SOCKET;
#else
    return fd < 0;
#endif
}

static inline bool socket_error_would_block(void) {
#ifdef _WIN32
    int error_code = WSAGetLastError();
    return error_code == WSAEWOULDBLOCK;
#else
    return errno == EWOULDBLOCK || errno == EAGAIN;
#endif
}

static inline bool socket_error_interrupted(void) {
#ifdef _WIN32
    return WSAGetLastError() == WSAEINTR;
#else
    return errno == EINTR;
#endif
}

static inline void millisleep(int milliseconds) {
#ifdef _WIN32
    Sleep((DWORD)milliseconds);
#else
    struct timeval tv;
    tv.tv_sec = milliseconds / 1000;
    tv.tv_usec = (milliseconds % 1000) * 1000;
    select(0, NULL, NULL, NULL, &tv);
#endif
}

static inline long long current_time_millis(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return ((long long)ts.tv_sec * 1000LL) + (ts.tv_nsec / 1000000LL);
}

static inline int wait_for_socket(socket_handle_t fd, int timeout_ms) {
    fd_set readfds;
    struct timeval tv;

    FD_ZERO(&readfds);
    FD_SET(fd, &readfds);

    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    return select(fd + 1, &readfds, NULL, NULL, &tv);
}

static inline int send_message(socket_handle_t sockfd, const struct sockaddr_in *addr, const BusMessage *msg) {
    return sendto(sockfd, (const char *)msg, sizeof(*msg), 0, (const struct sockaddr *)addr, sizeof(*addr));
}

static inline int recv_message(socket_handle_t sockfd, BusMessage *msg, struct sockaddr_in *addr) {
    socklen_t addrlen = sizeof(*addr);
    return recvfrom(sockfd, (char *)msg, sizeof(*msg), 0, (struct sockaddr *)addr, &addrlen);
}

static inline void current_timestamp(char *buffer, size_t buffer_size) {
    time_t now = time(NULL);
    struct tm tm_info;
#ifdef _WIN32
    localtime_s(&tm_info, &now);
#else
    localtime_r(&now, &tm_info);
#endif
    strftime(buffer, buffer_size, "%Y-%m-%d %H:%M:%S", &tm_info);
}

static inline void log_event(FILE *log_file, const char *prefix, const char *message) {
    char timestamp[32];
    current_timestamp(timestamp, sizeof(timestamp));
    fprintf(log_file, "[%s] %s%s\n", timestamp, prefix, message);
    fflush(log_file);
}

#endif
