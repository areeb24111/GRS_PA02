#ifndef COMMON_H
#define COMMON_H

/*
 * common.h
 * Shared definitions and small helpers.
 *
 * This header is intentionally lightweight and uses static inline helper
 * functions so we don't need a separate common.c.
 *
 * Keep this small and portable.
 */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <inttypes.h>
#include <time.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <pthread.h>

/* Default listen backlog */
#ifndef LISTEN_BACKLOG
#define LISTEN_BACKLOG 32
#endif

/* Helper: print perror and exit */
static inline void die(const char *msg) {
    perror(msg);
    exit(EXIT_FAILURE);
}

/* Helper: get current time in microseconds */
static inline uint64_t now_us(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000ULL);
}

/* send all helper (ensures buffer fully sent) returns 0 on success, -1 on error */
static inline int send_all(int fd, const void *buf, size_t len) {
    const char *p = (const char*)buf;
    size_t left = len;
    while (left > 0) {
        ssize_t s = send(fd, p, left, 0);
        if (s < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        left -= (size_t)s;
        p += s;
    }
    return 0;
}

/* recv exactly 'len' bytes or return -1 */
static inline ssize_t recv_all(int fd, void *buf, size_t len) {
    char *p = (char*)buf;
    size_t left = len;
    while (left > 0) {
        ssize_t r = recv(fd, p, left, 0);
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) return 0; /* peer closed */
        left -= (size_t)r;
        p += r;
    }
    return (ssize_t)len;
}

#endif /* COMMON_H */

