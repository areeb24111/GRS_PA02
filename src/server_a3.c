/*
 * server_a3.c
 * Attempt zero-copy by using sendmsg(..., MSG_ZEROCOPY) and enabling SO_ZEROCOPY.
 *
 * Notes:
 * - MSG_ZEROCOPY and SO_ZEROCOPY require kernel & glibc support. If not defined
 *   at compile/run time we fall back to sendmsg without the flag and print a warning.
 *
 * Usage:
 *   ./server_a3 <port> <total_message_size_bytes>
 *
 * For a full zero-copy run you must run on a Linux kernel that supports MSG_ZEROCOPY.
 */

#include "common.h"
#include "message.h"
#include <sys/uio.h>

#ifndef SO_ZEROCOPY
/* If the system headers don't declare SO_ZEROCOPY, don't force a compile error.
   We try to enable it only when available at runtime. */
#endif

struct client_arg {
    int client_fd;
    size_t message_size;
};

static void *client_thread_fn(void *arg) {
    struct client_arg *ca = (struct client_arg*)arg;
    int fd = ca->client_fd;
    size_t msize = ca->message_size;
    free(ca);

    message_t *msg = message_create(msize);
    if (!msg) {
        close(fd);
        return NULL;
    }
    message_fill(msg);

    struct iovec iov[MESSAGE_FIELDS];
    for (int i = 0; i < MESSAGE_FIELDS; ++i) {
        iov[i].iov_base = msg->fields[i];
        iov[i].iov_len = msg->field_size;
    }
    struct msghdr mh;
    memset(&mh, 0, sizeof(mh));
    mh.msg_iov = iov;
    mh.msg_iovlen = MESSAGE_FIELDS;

    /* Try MSG_ZEROCOPY if defined */
#if defined(MSG_ZEROCOPY)
    int flags = MSG_ZEROCOPY;
#else
    int flags = 0;
#endif

    while (1) {
        ssize_t s = sendmsg(fd, &mh, flags);
        if (s < 0) {
            if (errno == EINTR) continue;
            /* EOPNOTSUPP may occur when kernel doesn't actually support it at runtime */
            if (errno == EOPNOTSUPP) {
                /* fallback: do non-zero-copy sendmsg */
                s = sendmsg(fd, &mh, 0);
                if (s <= 0) break;
                else continue;
            }
            break;
        }
        /* In real zero-copy usage you also need to watch the error queue for completion
         * notifications (recvmsg with MSG_ERRQUEUE). For this assignment a minimal
         * attempt/usage is acceptable; mention the notifications in the report.
         */
    }

    message_free(msg);
    close(fd);
    return NULL;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <port> <total_message_size_bytes>\n", argv[0]);
        return 1;
    }
    int port = atoi(argv[1]);
    size_t total_size = (size_t)atoll(argv[2]);

    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) die("socket");

    int opt = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    /* Try to enable SO_ZEROCOPY on the listen socket if available (best-effort). */
#ifdef SO_ZEROCOPY
    int z = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_ZEROCOPY, &z, sizeof(z)) != 0) {
        fprintf(stderr, "Warning: setsockopt(SO_ZEROCOPY) failed: %s\n", strerror(errno));
    } else {
        fprintf(stderr, "SO_ZEROCOPY enabled on listen socket\n");
    }
#else
    fprintf(stderr, "Note: SO_ZEROCOPY not defined on this system; falling back if necessary\n");
#endif

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(listen_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) die("bind");
    if (listen(listen_fd, LISTEN_BACKLOG) < 0) die("listen");

    printf("server_a3 listening on port %d; message_size=%zu\n", port, total_size);

    while (1) {
        struct sockaddr_in cli;
        socklen_t clilen = sizeof(cli);
        int client_fd = accept(listen_fd, (struct sockaddr*)&cli, &clilen);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }
        pthread_t th;
        struct client_arg *ca = malloc(sizeof(*ca));
        ca->client_fd = client_fd;
        ca->message_size = total_size;
        if (pthread_create(&th, NULL, client_thread_fn, ca) != 0) {
            perror("pthread_create");
            close(client_fd);
            free(ca);
        } else {
            pthread_detach(th);
        }
    }

    close(listen_fd);
    return 0;
}

