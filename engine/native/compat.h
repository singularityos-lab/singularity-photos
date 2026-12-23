#ifndef PHOTOS_COMPAT_H
#define PHOTOS_COMPAT_H

#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint64_t sinty_octets_new(uint64_t length);
void sinty_octets_free(uint64_t handle);
uint64_t sinty_octets_length(uint64_t handle);
uint8_t *sinty_octets_data(uint64_t handle);
int32_t sinty_octets_append(uint64_t handle, const uint8_t *data, uint64_t length);
int32_t sinty_octets_resize(uint64_t handle, uint64_t length);
uint64_t sinty_floats_new(uint64_t length);
float *sinty_floats_mutable_data(uint64_t handle);

static inline uint64_t photos_text(const char *text)
{
    uint64_t run = sinty_octets_new(0);
    if (text != NULL)
        sinty_octets_append(run, (const uint8_t *) text, strlen(text));
    return run;
}

static inline void photos_say(uint64_t run, const char *text)
{
    sinty_octets_resize(run, 0);
    if (text != NULL)
        sinty_octets_append(run, (const uint8_t *) text, strlen(text));
}

static inline void *photos_copy(const void *data, size_t length)
{
    void *copy = malloc(length > 0 ? length : 1);
    if (copy != NULL && length > 0)
        memcpy(copy, data, length);
    return copy;
}

static inline int photos_symbol(void *module, const char *name, void **slot)
{
    *slot = dlsym(module, name);
    return *slot != NULL;
}

static inline int photos_write_file(const char *path, const void *data, size_t length)
{
    FILE *file = fopen(path, "wb");
    if (file == NULL)
        return 0;
    size_t written = fwrite(data, 1, length, file);
    return (fclose(file) == 0) & (written == length);
}

static inline int photos_read_file(const char *path, char **data, size_t *length)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return 0;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    *data = malloc(size > 0 ? (size_t) size + 1 : 1);
    *length = size > 0 && *data != NULL ? fread(*data, 1, (size_t) size, file) : 0;
    fclose(file);
    return *data != NULL && size >= 0;
}

static inline void photos_fill(uint64_t run, uint8_t *data, int length)
{
    sinty_octets_resize(run, 0);
    if (data != NULL && length > 0)
        sinty_octets_append(run, data, (uint64_t) length);
    free(data);
}

static inline uint64_t photos_octets_from(uint8_t *data, int length)
{
    uint64_t run = sinty_octets_new(0);
    photos_fill(run, data, length);
    return run;
}

static inline uint64_t photos_floats_from(float *data, int count)
{
    uint64_t run = sinty_floats_new(count > 0 ? (uint64_t) count : 0);
    if (run != 0 && data != NULL && count > 0)
        memcpy(sinty_floats_mutable_data(run), data, (size_t) count * sizeof(float));
    free(data);
    return run;
}

#endif
