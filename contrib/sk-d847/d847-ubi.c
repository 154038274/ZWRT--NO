#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <mtd/ubi-user.h>

static long number(const char *path)
{
    FILE *f = fopen(path, "r");
    long n;
    if (!f || fscanf(f, "%ld", &n) != 1) exit(1);
    fclose(f);
    return n;
}

int main(void)
{
    struct ubi_attach_req attach = { .ubi_num = 0, .mtd_num = 8 };
    struct ubi_mkvol_req vol = { .vol_id = 0, .alignment = 1, .vol_type = UBI_DYNAMIC_VOLUME };
    char name[40];
    FILE *f = fopen("/sys/class/mtd/mtd8/name", "r");
    if (!f || !fgets(name, sizeof name, f) || strcmp(name, "d847-data\n") ||
        number("/sys/class/mtd/mtd8/offset") != 0x5c00000 ||
        number("/sys/class/mtd/mtd8/size") != 0x9000000) return 1;
    fclose(f);
    if (!access("/sbin/d847_join.ko", F_OK)) {
        f = fopen("/sys/class/mtd/mtd11/name", "r");
        if (!f || !fgets(name, sizeof name, f) || strcmp(name, "d847-combined\n") ||
            number("/sys/class/mtd/mtd11/size") != 0xb800000) return 1;
        fclose(f);
        attach.mtd_num = 11;
    }
    int fd = open("/dev/ubi_ctrl", O_RDWR);
    if (fd < 0 || ioctl(fd, UBI_IOCATT, &attach) < 0) {
        perror("D847 UBI attach");
        return 1;
    }
    close(fd);
    if (!access("/sys/class/ubi/ubi0_0", F_OK)) return 0;
    vol.bytes = number("/sys/class/ubi/ubi0/avail_eraseblocks") *
                number("/sys/class/ubi/ubi0/eraseblock_size");
    strcpy(vol.name, "rootfs_data");
    vol.name_len = strlen(vol.name);
    fd = open("/dev/ubi0", O_RDWR);
    if (fd < 0 || ioctl(fd, UBI_IOCMKVOL, &vol) < 0) {
        perror("D847 UBI volume");
        return 1;
    }
    return 0;
}
