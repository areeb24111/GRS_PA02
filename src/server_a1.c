/*
 * server_a1.c
 * Baseline two-copy TCP server using send() on a flattened buffer.
 *
 * Server behavior:
 * - listens on provided port
 * - accepts connections, spawns one thread per client
 * - each client thread creates a message (8 separately malloc'ed fields),
 *   serializes it into a contiguous buffer, and repeatedly sends that buffer.
 *
 * Usage:
 *   ./server_a1 <port> <total_message_size_bytes>
 *
 * Notes:
 * - The serialization step forces data consolidation into one contiguous
 *   buffer (user-space copy), which demonstrates the baseline multiple-copy path.
 */

#include "common.h"
#include "message.h"

struct client_arg {
    int client_fd;
    size_t message_size;
};

static void *client_thread_fn(void *arg) {
    struct client_arg *ca = (struct client_arg*)arg;
    int fd = ca->client_fd;
    size_t msize = ca->message_size;
    free(ca);

    /* Create message once per client thread to satisfy "heap-allocated fields" requirement. */
    message_t *msg = message_create(msize);
    if (!msg) {
        close(fd);
        return NULL;
    }
    message_fill(msg);

    /* Prepare contiguous buffer (this is where copying happens) */
    char *buf = malloc(msg->total_size);
    if (!buf) {
        message_free(msg);
        close(fd);
        return NULL;
    }
    message_serialize(msg, buf, msg->total_size);

    /* Repeatedly send the buffer forever until connection closes or error */
    while (1) {
        if (send_all(fd, buf, msg->total_size) != 0) {
            /* error or client closed */
            break;
        }
        /* Optional: small pause to prevent hogging network in tiny-message experiments:
           usleep(0); */
    }

    free(buf);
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

    printf("server_a1 listening on port %d; message_size=%zu\n", port, total_size);

    while (1) {
        struct sockaddr_in cli;
        socklen_t clilen = sizeof(cli);
        int client_fd = accept(listen_fd, (struct sockaddr*)&cli, &clilen);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }
        /* Spawn thread */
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

