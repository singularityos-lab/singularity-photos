#define _GNU_SOURCE

#include "compat.h"
#include <math.h>
#include <zlib.h>

uint64_t photos_inflate(const uint8_t *data, uint64_t length, int32_t window)
{
    z_stream stream = {0};
    if (inflateInit2(&stream, window) != Z_OK)
        return 0;
    uint64_t out = sinty_octets_new(0);
    uint8_t *buffer = malloc(1 << 18);
    int state = Z_OK;
    stream.next_in = (Bytef *) data;
    stream.avail_in = (uInt) length;
    while (state != Z_STREAM_END) {
        stream.next_out = buffer;
        stream.avail_out = 1 << 18;
        uInt before = stream.avail_in;
        state = inflate(&stream, Z_NO_FLUSH);
        uInt made = (1 << 18) - stream.avail_out;
        if (state != Z_OK && state != Z_STREAM_END && state != Z_BUF_ERROR)
            break;
        sinty_octets_append(out, buffer, made);
        if (state == Z_BUF_ERROR || (made == 0 && before == stream.avail_in && state != Z_STREAM_END))
            break;
    }
    inflateEnd(&stream);
    free(buffer);
    if (state != Z_STREAM_END) {
        sinty_octets_free(out);
        return 0;
    }
    return out;
}

uint64_t photos_deflate(const uint8_t *data, uint64_t length, int32_t window, int32_t level)
{
    z_stream stream = {0};
    if (deflateInit2(&stream, level, Z_DEFLATED, window, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        return 0;
    uint64_t out = sinty_octets_new(deflateBound(&stream, length));
    stream.next_in = (Bytef *) data;
    stream.avail_in = (uInt) length;
    stream.next_out = sinty_octets_data(out);
    stream.avail_out = (uInt) sinty_octets_length(out);
    int state = deflate(&stream, Z_FINISH);
    uint64_t made = stream.total_out;
    deflateEnd(&stream);
    if (state != Z_STREAM_END) {
        sinty_octets_free(out);
        return 0;
    }
    sinty_octets_resize(out, made);
    return out;
}

uint32_t photos_crc32(const uint8_t *data, uint64_t length)
{
    return (uint32_t) crc32(0, data, (uInt) length);
}

double photos_float_of_bits(uint32_t bits)
{
    float value;
    memcpy(&value, &bits, 4);
    return value;
}

double photos_double_of_bits(uint64_t bits)
{
    double value;
    memcpy(&value, &bits, 8);
    return value;
}

uint32_t photos_bits_of_float(double value)
{
    float single = (float) value;
    uint32_t bits;
    memcpy(&bits, &single, 4);
    return bits;
}

uint64_t photos_bits_of_double(double value)
{
    uint64_t bits;
    memcpy(&bits, &value, 8);
    return bits;
}

typedef struct note {
    char *key;
    uint64_t value;
    struct note *next;
} note;

static note *notes[64];
static pthread_mutex_t notes_lock = PTHREAD_MUTEX_INITIALIZER;

static note **slot_of(const char *key)
{
    uint32_t hash = 2166136261u;
    for (const char *p = key; *p != '\0'; p++)
        hash = (hash ^ (uint8_t) *p) * 16777619u;
    note **slot = &notes[hash % 64];
    while (*slot != NULL && strcmp((*slot)->key, key) != 0)
        slot = &(*slot)->next;
    return slot;
}

static uint64_t copy_run(uint64_t run)
{
    uint64_t copy = sinty_octets_new(0);
    sinty_octets_append(copy, sinty_octets_data(run), sinty_octets_length(run));
    return copy;
}

uint64_t photos_notes_get(const uint8_t *key)
{
    pthread_mutex_lock(&notes_lock);
    note *found = *slot_of((const char *) key);
    uint64_t copy = found != NULL ? copy_run(found->value) : 0;
    pthread_mutex_unlock(&notes_lock);
    return copy;
}

void photos_notes_put(const uint8_t *key, uint64_t value)
{
    pthread_mutex_lock(&notes_lock);
    note **slot = slot_of((const char *) key);
    if (*slot == NULL) {
        note *fresh = calloc(1, sizeof(note));
        fresh->key = strdup((const char *) key);
        *slot = fresh;
    } else {
        sinty_octets_free((*slot)->value);
    }
    (*slot)->value = copy_run(value);
    pthread_mutex_unlock(&notes_lock);
}

void photos_notes_drop(const uint8_t *prefix)
{
    size_t length = strlen((const char *) prefix);
    pthread_mutex_lock(&notes_lock);
    for (int i = 0; i < 64; i++) {
        note **slot = &notes[i];
        while (*slot != NULL) {
            note *found = *slot;
            if (strncmp(found->key, (const char *) prefix, length) != 0) {
                slot = &found->next;
                continue;
            }
            *slot = found->next;
            sinty_octets_free(found->value);
            free(found->key);
            free(found);
        }
    }
    pthread_mutex_unlock(&notes_lock);
}
