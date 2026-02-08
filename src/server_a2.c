/*
 * server_a2.c
 * One-copy optimized server using sendmsg() with iovec to avoid
 * consolidating individual fields into a contiguous kernel copy.
 *
 * Usage:
 *   ./server_a2 <port> <total_message_size_bytes>
 *
 * Behavior:
 * - For each client, create one message with 8 individually-allocated fields.
 * - Use an iovec array pointing directly to each field and call sendmsg()
 *   repeatedly; this avoids the explicit user-space serialization copy.
 */

#include "common.h"
#include "message.h"
#include <sys/uio.h>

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

    /* Repeatedly call sendmsg (no consolidation copy in user-space) */
    while (1) {
        ssize_t s = sendmsg(fd, &mh, 0);
        if (s < 0) {
            if (errno == EINTR) continue;
            break;
        }
        /* else continue */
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

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(listen_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) die("bind");
    if (listen(listen_fd, LISTEN_BACKLOG) < 0) die("listen");

    printf("server_a2 listening on port %d; message_size=%zu\n", port, total_size);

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

