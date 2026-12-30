#ifndef QUDS_OS_ATA_FAT32_H
#define QUDS_OS_ATA_FAT32_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Fat32DirInfo {
    char    name[16];     /* Formatted 8.3 e.g. "NOTES.TXT" */
    int64_t size_bytes;
} Fat32DirInfo;

bool        ata_fat32_init(void);
bool        ata_fat32_mounted(void);
const char *ata_disk_model(void);
const char *fat32_volume_label(void);
int64_t     ata_disk_size_mb(void);

int64_t fat32_read_file(const char *path, char *out_buf, int64_t max_len);
int64_t fat32_write_file(const char *path, const char *data, int64_t len);
int64_t fat32_list_root(Fat32DirInfo *out_items, int64_t max_items);

#ifdef __cplusplus
}
#endif

#endif /* QUDS_OS_ATA_FAT32_H */
