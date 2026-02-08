#include "message.h"

/* Create a message with total_size distributed across MESSAGE_FIELDS.
 * Each field is individually malloc'ed. If total_size < MESSAGE_FIELDS, each
 * field will be at least 1 byte.
 */
message_t *message_create(size_t total_size) {
    message_t *m = calloc(1, sizeof(message_t));
    if (!m) return NULL;

    /* distribute sizes evenly */
    size_t base = total_size / MESSAGE_FIELDS;
    size_t rem = total_size % MESSAGE_FIELDS;
    if (base == 0) base = 1; /* minimal size per field */

    m->field_size = base;
    m->total_size = 0;

    for (int i = 0; i < MESSAGE_FIELDS; ++i) {
        size_t sz = base + (i < (int)rem ? 1 : 0);
        m->fields[i] = malloc(sz);
        if (!m->fields[i]) {
            /* cleanup */
            for (int j = 0; j < i; ++j) free(m->fields[j]);
            free(m);
            return NULL;
        }
        memset(m->fields[i], 0, sz);
        m->total_size += sz;
    }
    return m;
}

/* Fill with predictable content so payloads are not all-zero */
void message_fill(message_t *m) {
    if (!m) return;

    for (int i = 0; i < MESSAGE_FIELDS; ++i) {
        for (size_t k = 0; k < m->field_size; ++k) {
            m->fields[i][k] = 'A' + (i % 26);
        }
    }
}


/* Free everything */
void message_free(message_t *m) {
    if (!m) return;
    for (int i = 0; i < MESSAGE_FIELDS; ++i) {
        free(m->fields[i]);
    }
    free(m);
}

/* Serialize by concatenating fields in order into outbuf */
void message_serialize(message_t *m, void *outbuf, size_t outbuf_len) {
    if (!m || !outbuf) return;
    if (outbuf_len < m->total_size) return;
    char *p = (char*)outbuf;
    for (int i = 0; i < MESSAGE_FIELDS; ++i) {
        memcpy(p, m->fields[i], m->field_size);
        p += m->field_size;
    }
}

