/*
 * client.c
 * Parameterizable multi-threaded client that:
 * - creates N threads
 * - each thread connects to server and continuously recv() messages for <duration> seconds
 * - collects per-thread bytes/messages and per-message receive times to compute
 *   application-level throughput and average message receive latency.
 *
 * Usage:
 *   ./client <server_ip> <port> <threads> <duration_seconds> <message_size_bytes>
 *
 * Output:
 *   Prints CSV friendly summary line to stdout:
 *   threads,message_size_bytes,duration_s,total_bytes,total_messages,throughput_gbps,avg_msg_recv_us
 *
 * Note:
 * - message_size_bytes must match what server is sending (or be less than it if you want)
 * - We measure time taken for each recv() operation as a proxy for per-message latency.
 */

#include "common.h"

struct thread_result {
    uint64_t bytes;
    uint64_t messages;
    uint64_t total_recv_time_us; /* sum of durations for each recv */
};

struct thread_arg {
    const char *server_ip;
    int port;
    size_t message_size;
    uint64_t stop_time_us;
    struct thread_result *res;
};

/* Each thread connects and continually receives full messages until stop_time */
static void *client_thread_fn(void *arg) {
    struct thread_arg *ta = (struct thread_arg*)arg;
    struct thread_result local = {0,0,0};

    /* Connect */
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        ta->res->bytes = 0;
        ta->res->messages = 0;
        ta->res->total_recv_time_us = 0;
        return NULL;
    }
    struct sockaddr_in serv;
    memset(&serv,0,sizeof(serv));
    serv.sin_family = AF_INET;
    serv.sin_port = htons((uint16_t)ta->port);
    if (inet_pton(AF_INET, ta->server_ip, &serv.sin_addr) != 1) {
        perror("inet_pton");
        close(sock);
        return NULL;
    }

    if (connect(sock, (struct sockaddr*)&serv, sizeof(serv)) != 0) {
        perror("connect");
        close(sock);
        return NULL;
    }

    /* Allocate receive buffer sized to message_size */
    size_t msize = ta->message_size;
    char *buf = malloc(msize);
    if (!buf) {
        close(sock);
        return NULL;
    }

    while (now_us() < ta->stop_time_us) {
        uint64_t t0 = now_us();
        ssize_t r = recv_all(sock, buf, msize);
        uint64_t t1 = now_us();
        if (r <= 0) {
            /* connection closed or error */
            break;
        }
        local.bytes += (uint64_t)r;
        local.messages += 1;
        local.total_recv_time_us += (t1 - t0);
    }

    free(buf);
    close(sock);

    ta->res->bytes = local.bytes;
    ta->res->messages = local.messages;
    ta->res->total_recv_time_us = local.total_recv_time_us;
    return NULL;
}

int main(int argc, char **argv) {
    if (argc < 6) {
        fprintf(stderr, "Usage: %s <server_ip> <port> <threads> <duration_s> <message_size_bytes>\n", argv[0]);
        return 1;
    }

    const char *server_ip = argv[1];
    int port = atoi(argv[2]);
    int threads = atoi(argv[3]);
    int duration = atoi(argv[4]);
    size_t message_size = (size_t)atoll(argv[5]);

    pthread_t *ths = calloc(threads, sizeof(pthread_t));
    struct thread_arg *args = calloc(threads, sizeof(struct thread_arg));
    struct thread_result *results = calloc(threads, sizeof(struct thread_result));
    if (!ths || !args || !results) die("alloc");

    uint64_t stop_time_us = now_us() + (uint64_t)duration * 1000000ULL;

    for (int i = 0; i < threads; ++i) {
        args[i].server_ip = server_ip;
        args[i].port = port;
        args[i].message_size = message_size;
        args[i].stop_time_us = stop_time_us;
        args[i].res = &results[i];
        if (pthread_create(&ths[i], NULL, client_thread_fn, &args[i]) != 0) {
            perror("pthread_create");
            /* continue with fewer threads */
            results[i].bytes = 0;
            results[i].messages = 0;
            results[i].total_recv_time_us = 0;
        }
    }

    /* join */
    for (int i = 0; i < threads; ++i) {
        pthread_join(ths[i], NULL);
    }

    /* Aggregate */
    uint64_t total_bytes = 0, total_messages = 0, total_recv_time_us = 0;
    for (int i = 0; i < threads; ++i) {
        total_bytes += results[i].bytes;
        total_messages += results[i].messages;
        total_recv_time_us += results[i].total_recv_time_us;
    }

    double throughput_gbps = ((double)total_bytes * 8.0) / ((double)duration * 1e9);
    double avg_msg_recv_us = total_messages ? ((double)total_recv_time_us / (double)total_messages) : 0.0;

    /* CSV-friendly output */
    printf("%d,%zu,%d,%" PRIu64 ",%" PRIu64 ",%.6f,%.3f\n",
           threads, message_size, duration,
           total_bytes, total_messages, throughput_gbps, avg_msg_recv_us);

    /* Header for clarity when reading raw output (comment out if undesired) */
    /* printf("threads,message_size_bytes,duration_s,total_bytes,total_messages,throughput_gbps,avg_msg_recv_us\n"); */

    free(ths);
    free(args);
    free(results);
    return 0;
}

