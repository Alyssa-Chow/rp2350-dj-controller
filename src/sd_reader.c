#include "sd_reader.h"
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hw_config.h"

bool sd_reader_mount(sd_reader_t *reader, const char *drive_path) {
    if (!reader) {
        return false;
    }
    const char *path = (drive_path != NULL) ? drive_path : "";

    /* opt = 1 mounts immediately rather than deferring to first file access */
    FRESULT fr = f_mount(&reader->fs, path, 1);
    if (FR_OK != fr) {
        printf("SD mount failed (%d) on '%s'\n", fr, path);
        reader->mounted = false;
        return false;
    }

    reader->mounted = true;
    printf("SD card mounted on '%s'\n", path);
    return true;
}

void sd_reader_unmount(const char *drive_path) {
    const char *path = (drive_path != NULL) ? drive_path : "";
    f_mount(NULL, path, 0);
}

void sd_reader_list_dir(const char *dir_path) {
    DIR dj;
    FILINFO fno;
    const char *path = (dir_path != NULL) ? dir_path : "";

    FRESULT fr = f_opendir(&dj, path);
    if (FR_OK != fr) {
        printf("f_opendir('%s') failed (%d)\n", path, fr);
        return;
    }

    while (true) {
        fr = f_readdir(&dj, &fno);
        if (FR_OK != fr || fno.fname[0] == '\0') {
            break;
        }
        if (fno.fattrib & AM_DIR) {
            printf("  [DIR]  %s\n", fno.fname);
        } else {
            printf("  [FILE] %s (%lu bytes)\n", fno.fname, (unsigned long)fno.fsize);
        }
    }

    f_closedir(&dj);
}

bool sd_reader_read_file(const char *path,
                         uint8_t *buf,
                         size_t max_bytes,
                         size_t *bytes_read) {
    if (!path || !buf || max_bytes == 0) {
        return false;
    }

    FIL fil;
    FRESULT fr = f_open(&fil, path, FA_READ);
    if (FR_OK != fr) {
        printf("f_open('%s') failed (%d)\n", path, fr);
        return false;
    }

    UINT total = 0;
    size_t offset = 0;

    while (offset < max_bytes) {
        UINT chunk_req = (UINT)((max_bytes - offset > 4096U) ? 4096U : (max_bytes - offset));
        UINT chunk_got = 0;
        fr = f_read(&fil, buf + offset, chunk_req, &chunk_got);
        if (FR_OK != fr) {
            printf("f_read('%s') failed (%d)\n", path, fr);
            f_close(&fil);
            return false;
        }
        if (chunk_got == 0) {
            break; /* EOF */
        }
        offset += chunk_got;
        total += chunk_got;
    }

    f_close(&fil);
    if (bytes_read) {
        *bytes_read = total;
    }
    return true;
}

bool sd_reader_stream_file(const char *path,
                           uint8_t *scratch_buf,
                           size_t scratch_size,
                           sd_chunk_cb_t on_chunk,
                           void *user_ctx) {
    if (!path || !scratch_buf || scratch_size == 0 || !on_chunk) {
        return false;
    }

    FIL fil;
    FRESULT fr = f_open(&fil, path, FA_READ);
    if (FR_OK != fr) {
        printf("f_open('%s') failed (%d)\n", path, fr);
        return false;
    }

    while (true) {
        UINT got = 0;
        fr = f_read(&fil, scratch_buf, (UINT)scratch_size, &got);
        if (FR_OK != fr) {
            printf("f_read('%s') failed (%d)\n", path, fr);
            f_close(&fil);
            return false;
        }
        if (got == 0) {
            break; /* EOF */
        }
        if (!on_chunk(scratch_buf, (size_t)got, user_ctx)) {
            printf("Stream stopped by callback\n");
            break;
        }
    }

    f_close(&fil);
    return true;
}