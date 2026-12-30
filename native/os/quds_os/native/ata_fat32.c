/* QudsOS — Freestanding x86_64 ATA PIO Disk Driver + Standard FAT32 Filesystem
 * 100% freestanding C11, ZERO libc. Supports real persistent Read/Write/Create
 * on Primary Master IDE/ATA disks formatted with standard FAT32 (MBR or VBR).
 */

#include "ata_fat32.h"

/* =========================================================================
 * x86_64 Port I/O (8-bit and 16-bit)
 * ========================================================================= */
static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}
static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}
static inline void outw(uint16_t port, uint16_t val) {
    __asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}
static inline uint16_t inw(uint16_t port) {
    uint16_t ret;
    __asm__ volatile ("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

/* Primary ATA Bus I/O Ports */
#define ATA_DATA       0x1F0
#define ATA_ERR        0x1F1
#define ATA_SECCNT     0x1F2
#define ATA_LBA_LO     0x1F3
#define ATA_LBA_MID    0x1F4
#define ATA_LBA_HI     0x1F5
#define ATA_DRIVE_HD   0x1F6
#define ATA_STATUS     0x1F7
#define ATA_CMD        0x1F7
#define ATA_ALT_STATUS 0x3F6

#define ATA_SR_BSY     0x80
#define ATA_SR_DRDY    0x40
#define ATA_SR_ERR     0x01
#define ATA_SR_DRQ     0x08

static bool     g_ata_present = false;
static uint32_t g_ata_sectors = 0;
static char     g_ata_model[44] = "No ATA Disk";

static bool     g_fat_mounted = false;
static uint32_t g_part_lba = 0;
static uint32_t g_sec_per_clus = 1;
static uint32_t g_fat_lba = 0;
static uint32_t g_num_fats = 2;
static uint32_t g_fat_sz = 0;
static uint32_t g_data_lba = 0;
static uint32_t g_root_clus = 2;
static uint32_t g_total_clus = 0;
static char     g_vol_label[16] = "QUDSOS_DISK";

static uint8_t  g_sec_buf[512];
static uint8_t  g_dir_buf[512];
static uint8_t  g_fat_buf[512];

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

/* =========================================================================
 * ATA PIO 28-bit LBA Driver
 * ========================================================================= */
static void ata_delay_400ns(void) {
    (void)inb(ATA_ALT_STATUS);
    (void)inb(ATA_ALT_STATUS);
    (void)inb(ATA_ALT_STATUS);
    (void)inb(ATA_ALT_STATUS);
}

static bool ata_wait_not_bsy(void) {
    for (int i = 0; i < 500000; i++) {
        uint8_t st = inb(ATA_STATUS);
        if ((st & ATA_SR_BSY) == 0) return true;
    }
    return false;
}

static bool ata_wait_drq(void) {
    for (int i = 0; i < 500000; i++) {
        uint8_t st = inb(ATA_STATUS);
        if (st & ATA_SR_ERR) return false;
        if ((st & ATA_SR_BSY) == 0 && (st & ATA_SR_DRQ) != 0) return true;
    }
    return false;
}

static bool ata_identify_primary(void) {
    /* Disable ATA interrupts (nIEN = 1) since we use clean synchronous PIO */
    outb(ATA_ALT_STATUS, 0x02);
    outb(ATA_DRIVE_HD, 0xA0); /* Primary Master */
    ata_delay_400ns();
    outb(ATA_SECCNT, 0);
    outb(ATA_LBA_LO, 0);
    outb(ATA_LBA_MID, 0);
    outb(ATA_LBA_HI, 0);
    outb(ATA_CMD, 0xEC); /* IDENTIFY */
    ata_delay_400ns();

    uint8_t st = inb(ATA_STATUS);
    if (st == 0x00 || st == 0xFF) return false;
    if (!ata_wait_not_bsy()) return false;

    /* Reject ATAPI CD-ROM drives (signature 0x14/0xEB) */
    if (inb(ATA_LBA_MID) != 0 || inb(ATA_LBA_HI) != 0) return false;
    if (!ata_wait_drq()) return false;

    uint16_t id[256];
    for (int i = 0; i < 256; i++) id[i] = inw(ATA_DATA);

    /* Extract byte-swapped 40-char ASCII model string (words 27..46) */
    int pos = 0;
    for (int w = 27; w <= 46; w++) {
        g_ata_model[pos++] = (char)((id[w] >> 8) & 0xFF);
        g_ata_model[pos++] = (char)(id[w] & 0xFF);
    }
    while (pos > 0 && (g_ata_model[pos - 1] == ' ' || g_ata_model[pos - 1] == '\0')) pos--;
    g_ata_model[pos] = '\0';
    if (pos == 0) {
        g_ata_model[0] = 'A'; g_ata_model[1] = 'T'; g_ata_model[2] = 'A'; g_ata_model[3] = '\0';
    }

    g_ata_sectors = (uint32_t)id[60] | ((uint32_t)id[61] << 16);
    g_ata_present = (g_ata_sectors > 0);
    return g_ata_present;
}

static bool ata_read_sector(uint32_t lba, uint8_t *buf) {
    if (!g_ata_present) return false;
    if (!ata_wait_not_bsy()) return false;
    outb(ATA_DRIVE_HD, (uint8_t)(0xE0 | ((lba >> 24) & 0x0F)));
    ata_delay_400ns();
    outb(ATA_SECCNT, 1);
    outb(ATA_LBA_LO,  (uint8_t)(lba & 0xFF));
    outb(ATA_LBA_MID, (uint8_t)((lba >> 8) & 0xFF));
    outb(ATA_LBA_HI,  (uint8_t)((lba >> 16) & 0xFF));
    outb(ATA_CMD, 0x20); /* READ SECTORS (28-bit LBA) */
    ata_delay_400ns();
    if (!ata_wait_drq()) return false;
    for (int i = 0; i < 256; i++) {
        uint16_t w = inw(ATA_DATA);
        buf[i * 2]     = (uint8_t)(w & 0xFF);
        buf[i * 2 + 1] = (uint8_t)((w >> 8) & 0xFF);
    }
    return true;
}

static bool ata_write_sector(uint32_t lba, const uint8_t *buf) {
    if (!g_ata_present) return false;
    if (!ata_wait_not_bsy()) return false;
    outb(ATA_DRIVE_HD, (uint8_t)(0xE0 | ((lba >> 24) & 0x0F)));
    ata_delay_400ns();
    outb(ATA_SECCNT, 1);
    outb(ATA_LBA_LO,  (uint8_t)(lba & 0xFF));
    outb(ATA_LBA_MID, (uint8_t)((lba >> 8) & 0xFF));
    outb(ATA_LBA_HI,  (uint8_t)((lba >> 16) & 0xFF));
    outb(ATA_CMD, 0x30); /* WRITE SECTORS (28-bit LBA) */
    ata_delay_400ns();
    if (!ata_wait_drq()) return false;
    for (int i = 0; i < 256; i++) {
        uint16_t w = (uint16_t)buf[i * 2] | ((uint16_t)buf[i * 2 + 1] << 8);
        outw(ATA_DATA, w);
    }
    /* Flush hardware disk write cache */
    outb(ATA_CMD, 0xE7);
    (void)ata_wait_not_bsy();
    return true;
}

/* =========================================================================
 * Standard FAT32 Filesystem Implementation
 * ========================================================================= */
static uint32_t clus_to_lba(uint32_t clus) {
    return g_data_lba + (clus - 2u) * g_sec_per_clus;
}

static uint32_t fat32_get_fat(uint32_t clus) {
    uint32_t fat_off = clus * 4u;
    uint32_t sec = g_fat_lba + (fat_off / 512u);
    uint32_t ent_off = fat_off % 512u;
    if (!ata_read_sector(sec, g_fat_buf)) return 0x0FFFFFFFu;
    return rd32(&g_fat_buf[ent_off]) & 0x0FFFFFFFu;
}

static bool fat32_set_fat(uint32_t clus, uint32_t val) {
    uint32_t fat_off = clus * 4u;
    uint32_t rel_sec = fat_off / 512u;
    uint32_t ent_off = fat_off % 512u;
    for (uint32_t f = 0; f < g_num_fats; f++) {
        uint32_t sec = g_fat_lba + f * g_fat_sz + rel_sec;
        if (!ata_read_sector(sec, g_fat_buf)) return false;
        uint32_t old_hi = rd32(&g_fat_buf[ent_off]) & 0xF0000000u;
        wr32(&g_fat_buf[ent_off], old_hi | (val & 0x0FFFFFFFu));
        if (!ata_write_sector(sec, g_fat_buf)) return false;
    }
    return true;
}

static uint32_t fat32_alloc_cluster(void) {
    uint32_t max_c = g_total_clus + 2u;
    if (max_c > 65536u) max_c = 65536u;
    for (uint32_t c = 3u; c < max_c; c++) {
        if (fat32_get_fat(c) == 0u) {
            if (!fat32_set_fat(c, 0x0FFFFFFFu)) return 0;
            /* Zero newly allocated cluster sectors */
            for (int i = 0; i < 512; i++) g_sec_buf[i] = 0;
            uint32_t lba = clus_to_lba(c);
            for (uint32_t s = 0; s < g_sec_per_clus; s++) {
                ata_write_sector(lba + s, g_sec_buf);
            }
            return c;
        }
    }
    return 0;
}

static void fat32_free_chain(uint32_t start_clus) {
    uint32_t c = start_clus;
    int guard = 0;
    while (c >= 2u && c < 0x0FFFFFF8u && guard < 1024) {
        uint32_t next = fat32_get_fat(c);
        fat32_set_fat(c, 0u);
        c = next;
        guard++;
    }
}

static char up_ascii(char ch) {
    if (ch >= 'a' && ch <= 'z') return (char)(ch - 'a' + 'A');
    return ch;
}

/* Convert "/home/notes.txt" or "NOTES.TXT" into FAT32 11-byte 8.3 name ("NOTES   TXT") */
static void fat32_path_to_83(const char *path, char out11[11]) {
    for (int i = 0; i < 11; i++) out11[i] = ' ';
    if (!path) return;
    /* Take basename after last '/' */
    const char *base = path;
    for (const char *p = path; *p; p++) {
        if (*p == '/') base = p + 1;
    }
    int ni = 0;
    const char *p = base;
    while (*p && *p != '.' && ni < 8) {
        out11[ni++] = up_ascii(*p++);
    }
    while (*p && *p != '.') p++;
    if (*p == '.') {
        p++;
        int ei = 0;
        while (*p && ei < 3) {
            out11[8 + ei] = up_ascii(*p++);
            ei++;
        }
    }
}

static bool name83_eq(const uint8_t *ent, const char target[11]) {
    for (int i = 0; i < 11; i++) {
        if ((char)ent[i] != target[i]) return false;
    }
    return true;
}

static void name83_to_str(const uint8_t *ent, char out[16]) {
    int p = 0;
    for (int i = 0; i < 8; i++) {
        if (ent[i] != ' ') out[p++] = (char)ent[i];
    }
    bool has_ext = false;
    for (int i = 8; i < 11; i++) if (ent[i] != ' ') has_ext = true;
    if (has_ext) {
        out[p++] = '.';
        for (int i = 8; i < 11; i++) {
            if (ent[i] != ' ') out[p++] = (char)ent[i];
        }
    }
    out[p] = '\0';
}

static bool fat32_is_vbr(const uint8_t *sec) {
    if (sec[510] != 0x55 || sec[511] != 0xAA) return false;
    if (rd16(&sec[11]) != 512) return false;
    if (sec[13] == 0) return false;
    if (rd32(&sec[36]) == 0) return false;
    /* Check "FAT32" filesystem type string at offset 82 */
    return sec[82] == 'F' && sec[83] == 'A' && sec[84] == 'T' && sec[85] == '3' && sec[86] == '2';
}

bool ata_fat32_init(void) {
    g_fat_mounted = false;
    if (!ata_identify_primary()) return false;
    if (!ata_read_sector(0, g_sec_buf)) return false;

    uint32_t vbr_lba = 0;
    if (fat32_is_vbr(g_sec_buf)) {
        vbr_lba = 0;
    } else if (g_sec_buf[510] == 0x55 && g_sec_buf[511] == 0xAA) {
        /* MBR partition table: check partition entries 0..3 */
        for (int p = 0; p < 4; p++) {
            const uint8_t *pe = &g_sec_buf[446 + p * 16];
            uint32_t start_lba = rd32(&pe[8]);
            if (start_lba > 0 && ata_read_sector(start_lba, g_dir_buf) && fat32_is_vbr(g_dir_buf)) {
                vbr_lba = start_lba;
                for (int i = 0; i < 512; i++) g_sec_buf[i] = g_dir_buf[i];
                break;
            }
        }
        if (!fat32_is_vbr(g_sec_buf)) return false;
    } else {
        return false;
    }

    g_part_lba     = vbr_lba;
    g_sec_per_clus = g_sec_buf[13];
    uint16_t rsvd  = rd16(&g_sec_buf[14]);
    g_num_fats     = g_sec_buf[16];
    g_fat_sz       = rd32(&g_sec_buf[36]);
    g_root_clus    = rd32(&g_sec_buf[44]);
    uint32_t tot_s = rd32(&g_sec_buf[32]);
    g_fat_lba      = g_part_lba + (uint32_t)rsvd;
    g_data_lba     = g_fat_lba + g_num_fats * g_fat_sz;
    if (tot_s > (uint32_t)rsvd + g_num_fats * g_fat_sz) {
        g_total_clus = (tot_s - (uint32_t)rsvd - g_num_fats * g_fat_sz) / g_sec_per_clus;
    } else {
        g_total_clus = 1024;
    }

    /* Extract 11-byte Volume Label (offset 71) */
    int lp = 0;
    for (int i = 0; i < 11; i++) g_vol_label[lp++] = (char)g_sec_buf[71 + i];
    while (lp > 0 && g_vol_label[lp - 1] == ' ') lp--;
    g_vol_label[lp] = '\0';
    if (lp == 0) {
        const char *fb = "FAT32_DISK";
        for (int i = 0; fb[i]; i++) g_vol_label[i] = fb[i];
        g_vol_label[10] = '\0';
    }

    g_fat_mounted = true;
    return true;
}

bool        ata_fat32_mounted(void)  { return g_fat_mounted; }
const char *ata_disk_model(void)     { return g_ata_model; }
const char *fat32_volume_label(void) { return g_vol_label; }
int64_t     ata_disk_size_mb(void)   { return (int64_t)(g_ata_sectors / 2048u); }

int64_t fat32_read_file(const char *path, char *out_buf, int64_t max_len) {
    if (!g_fat_mounted || !path || !out_buf || max_len <= 0) return -1;
    char target[11];
    fat32_path_to_83(path, target);

    uint32_t dir_clus = g_root_clus;
    uint32_t file_clus = 0;
    uint32_t file_size = 0;
    bool found = false;

    for (int cg = 0; cg < 64 && dir_clus >= 2u && dir_clus < 0x0FFFFFF8u && !found; cg++) {
        uint32_t base_lba = clus_to_lba(dir_clus);
        for (uint32_t s = 0; s < g_sec_per_clus && !found; s++) {
            if (!ata_read_sector(base_lba + s, g_dir_buf)) return -1;
            for (int off = 0; off < 512; off += 32) {
                uint8_t *ent = &g_dir_buf[off];
                if (ent[0] == 0x00) { cg = 999; break; }
                if (ent[0] == 0xE5 || (ent[11] & 0x08) || (ent[11] & 0x10)) continue;
                if (name83_eq(ent, target)) {
                    file_clus = ((uint32_t)rd16(&ent[20]) << 16) | (uint32_t)rd16(&ent[26]);
                    file_size = rd32(&ent[28]);
                    found = true;
                    break;
                }
            }
        }
        if (!found) dir_clus = fat32_get_fat(dir_clus);
    }

    if (!found) return -1;
    int64_t to_read = (int64_t)file_size;
    if (to_read >= max_len) to_read = max_len - 1;

    int64_t copied = 0;
    uint32_t cur = file_clus;
    for (int cg = 0; cg < 256 && copied < to_read && cur >= 2u && cur < 0x0FFFFFF8u; cg++) {
        uint32_t base_lba = clus_to_lba(cur);
        for (uint32_t s = 0; s < g_sec_per_clus && copied < to_read; s++) {
            if (!ata_read_sector(base_lba + s, g_sec_buf)) break;
            for (int b = 0; b < 512 && copied < to_read; b++) {
                out_buf[copied++] = (char)g_sec_buf[b];
            }
        }
        cur = fat32_get_fat(cur);
    }
    out_buf[copied] = '\0';
    return copied;
}

int64_t fat32_write_file(const char *path, const char *data, int64_t len) {
    if (!g_fat_mounted || !path || len < 0) return -1;
    char target[11];
    fat32_path_to_83(path, target);

    uint32_t dir_clus = g_root_clus;
    uint32_t match_lba = 0, free_lba = 0;
    int match_off = -1, free_off = -1;
    uint32_t old_first_clus = 0;

    for (int cg = 0; cg < 64 && dir_clus >= 2u && dir_clus < 0x0FFFFFF8u && match_off < 0; cg++) {
        uint32_t base_lba = clus_to_lba(dir_clus);
        for (uint32_t s = 0; s < g_sec_per_clus && match_off < 0; s++) {
            uint32_t lba = base_lba + s;
            if (!ata_read_sector(lba, g_dir_buf)) return -1;
            for (int off = 0; off < 512; off += 32) {
                uint8_t *ent = &g_dir_buf[off];
                if (ent[0] == 0x00 || ent[0] == 0xE5) {
                    if (free_off < 0) { free_lba = lba; free_off = off; }
                    if (ent[0] == 0x00) { cg = 999; break; }
                    continue;
                }
                if ((ent[11] & 0x08) || (ent[11] & 0x10)) continue;
                if (name83_eq(ent, target)) {
                    match_lba = lba;
                    match_off = off;
                    old_first_clus = ((uint32_t)rd16(&ent[20]) << 16) | (uint32_t)rd16(&ent[26]);
                    break;
                }
            }
        }
        if (match_off < 0) dir_clus = fat32_get_fat(dir_clus);
    }

    uint32_t ent_lba = match_off >= 0 ? match_lba : free_lba;
    int      ent_off = match_off >= 0 ? match_off : free_off;
    if (ent_off < 0) return -1;

    /* Free previous cluster chain if overwriting an existing file */
    if (old_first_clus >= 2u) fat32_free_chain(old_first_clus);

    /* Allocate new cluster chain and write payload directly to ATA sectors */
    uint32_t clus_bytes = g_sec_per_clus * 512u;
    uint32_t needed_clus = (len == 0) ? 1u : (uint32_t)(((uint64_t)len + clus_bytes - 1u) / clus_bytes);
    uint32_t first_clus = 0, prev_clus = 0;
    int64_t written = 0;

    for (uint32_t ci = 0; ci < needed_clus; ci++) {
        uint32_t c = fat32_alloc_cluster();
        if (c == 0) return -1;
        if (first_clus == 0) first_clus = c;
        if (prev_clus != 0) fat32_set_fat(prev_clus, c);
        prev_clus = c;

        uint32_t base_lba = clus_to_lba(c);
        for (uint32_t s = 0; s < g_sec_per_clus; s++) {
            for (int b = 0; b < 512; b++) {
                if (written < len) g_sec_buf[b] = (uint8_t)data[written++];
                else g_sec_buf[b] = 0;
            }
            if (!ata_write_sector(base_lba + s, g_sec_buf)) return -1;
        }
    }

    /* Update 32-byte FAT32 directory entry on disk */
    if (!ata_read_sector(ent_lba, g_dir_buf)) return -1;
    uint8_t *ent = &g_dir_buf[ent_off];
    for (int i = 0; i < 32; i++) ent[i] = 0;
    for (int i = 0; i < 11; i++) ent[i] = (uint8_t)target[i];
    ent[11] = 0x20; /* ARCHIVE attribute */
    wr16(&ent[20], (uint16_t)((first_clus >> 16) & 0xFFFF));
    wr16(&ent[26], (uint16_t)(first_clus & 0xFFFF));
    wr32(&ent[28], (uint32_t)len);
    if (!ata_write_sector(ent_lba, g_dir_buf)) return -1;

    return len;
}

int64_t fat32_list_root(Fat32DirInfo *out_items, int64_t max_items) {
    if (!g_fat_mounted || !out_items || max_items <= 0) return 0;
    int64_t count = 0;
    uint32_t dir_clus = g_root_clus;

    for (int cg = 0; cg < 32 && dir_clus >= 2u && dir_clus < 0x0FFFFFF8u && count < max_items; cg++) {
        uint32_t base_lba = clus_to_lba(dir_clus);
        for (uint32_t s = 0; s < g_sec_per_clus && count < max_items; s++) {
            if (!ata_read_sector(base_lba + s, g_dir_buf)) return count;
            for (int off = 0; off < 512 && count < max_items; off += 32) {
                uint8_t *ent = &g_dir_buf[off];
                if (ent[0] == 0x00) return count;
                if (ent[0] == 0xE5 || (ent[11] & 0x08) || (ent[11] & 0x10)) continue;
                if (ent[11] == 0x0F) continue; /* LFN entry */
                name83_to_str(ent, out_items[count].name);
                out_items[count].size_bytes = (int64_t)rd32(&ent[28]);
                count++;
            }
        }
        dir_clus = fat32_get_fat(dir_clus);
    }
    return count;
}
