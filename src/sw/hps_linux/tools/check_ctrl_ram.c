#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

#define CTRL_RAM_BASE 0xFF200000u
#define PCM_SIZE_OFFSET 0x40u

int main(void)
{
    int fd = open("/dev/mem", O_RDONLY | O_SYNC);

    if (fd < 0) {
        perror("open /dev/mem");
        return 1;
    }

    void *map = mmap(NULL, 4096, PROT_READ,
                     MAP_SHARED, fd, (off_t)CTRL_RAM_BASE);

    if (map == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    printf("mmap correcto\n");
    printf("Leyendo CTRL_RAM: 0xFF200040\n");
    fflush(stdout);

    volatile const uint32_t *reg =
        (volatile const uint32_t *)
        ((const char *)map + PCM_SIZE_OFFSET);

    uint32_t value = *reg;

    printf("PCM_SIZE = %u (0x%08X)\n", value, value);

    munmap(map, 4096);
    close(fd);

    if (value == 16384u) {
        puts("OK: comunicacion HPS-Nios V confirmada");
        return 0;
    }

    puts("ERROR: valor inesperado en CTRL_RAM");
    return 1;
}
