#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

#define RESET_MANAGER_BASE 0xFFD05000u
#define BRGMODRST_OFFSET   0x1Cu
#define FPGA_MANAGER_BASE  0xFF706000u

static int read_register(int fd, uint32_t base,
                         uint32_t offset, uint32_t *value)
{
    void *map = mmap(NULL, 4096, PROT_READ,
                     MAP_SHARED, fd, (off_t)base);

    if (map == MAP_FAILED) {
        perror("mmap");
        return -1;
    }

    volatile const uint32_t *reg =
        (volatile const uint32_t *)
        ((const char *)map + offset);

    *value = *reg;
    munmap(map, 4096);
    return 0;
}

int main(void)
{
    int fd = open("/dev/mem", O_RDONLY | O_SYNC);
    if (fd < 0) {
        perror("open /dev/mem");
        return 1;
    }

    uint32_t bridges, fpga_status;

    if (read_register(fd, RESET_MANAGER_BASE,
                      BRGMODRST_OFFSET, &bridges) != 0 ||
        read_register(fd, FPGA_MANAGER_BASE,
                      0x00u, &fpga_status) != 0) {
        close(fd);
        return 1;
    }

    printf("BRGMODRST = 0x%08X\n", bridges);
    printf("HPS-to-FPGA reset: %s\n",
           (bridges & 1u) ? "ACTIVO" : "LIBERADO");
    printf("Lightweight HPS-to-FPGA reset: %s\n",
           (bridges & 2u) ? "ACTIVO" : "LIBERADO");
    printf("FPGA-to-HPS reset: %s\n",
           (bridges & 4u) ? "ACTIVO" : "LIBERADO");

    printf("\nFPGA_MANAGER_STAT = 0x%08X\n", fpga_status);

    uint32_t mode = fpga_status & 0x7u;
    printf("FPGA mode = %u\n", mode);

    if (mode == 4u)
        puts("FPGA: USER MODE");
    else
        puts("FPGA: NO ESTA EN USER MODE");

    close(fd);
    return 0;
}
