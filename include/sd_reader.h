#ifndef SD_READER_H
#define SD_READER_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "ff.h"

typedef struct {
    FATFS fs;
    bool mounted;
} sd_reader_t;

bool sd_reader_mount(sd_reader_t *reader, const char *drive_path);
void sd_reader_unmount(const char *drive_path);
void sd_reader_list_dir(const char *dir_path);

/* Opens a file (e.g. "0:/track.wav" or "track.wav") and reads up to max_bytes */
bool sd_reader_read_file(const char *path,
                         uint8_t *buf,
                         size_t max_bytes,
                         size_t *bytes_read);

/* Streams a file in chunks via a caller callback (great for WAV buffers) */
typedef bool (*sd_chunk_cb_t)(const uint8_t *data, size_t len, void *user_ctx);
bool sd_reader_stream_file(const char *path,
                           uint8_t *scratch_buf,
                           size_t scratch_size,
                           sd_chunk_cb_t on_chunk,
                           void *user_ctx);

#endif /* SD_READER_H */