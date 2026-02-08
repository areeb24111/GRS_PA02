#ifndef MESSAGE_H
#define MESSAGE_H

#include "common.h"

/*
 * message.h
 * Defines the message structure required by the assignment:
 * - A struct with 8 separately heap-allocated string fields.
 *
 * The library exposes helpers to create/fill/free a message,
 * and to serialize it into a contiguous buffer (used by the baseline A1).
 */

#define MESSAGE_FIELDS 8

typedef struct message {
    char *fields[MESSAGE_FIELDS];   /* heap allocated strings */
    size_t field_size;             /* size of each field in bytes */
    size_t total_size;             /* total payload size = sum of fields */
} message_t;

/* Create a message with total_size bytes divided (approximately) across fields */
message_t *message_create(size_t total_size);

/* Fill message fields with deterministic content (for reproducibility) */
void message_fill(message_t *m);

/* Free message memory */
void message_free(message_t *m);

/* Serialize into provided buffer (must be at least m->total_size).
 * This performs copies and is intentionally used by server_a1 (baseline).
 */
void message_serialize(message_t *m, void *outbuf, size_t outbuf_len);

#endif /* MESSAGE_H */

