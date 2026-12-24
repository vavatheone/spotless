/* Spotless salt dumper: reads WebKit cache salt and writes it to a file. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SALT_PATH "/mnt/sandbox/PPSA05688_000/download0/webkit/diskcache/Version 16/salt"
#define OUT_PATH  "/data/spotless-adskip-v13/salt.bin"

int main(void) {
    int fd = open(SALT_PATH, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) {
        fprintf(stderr, "cannot open salt: %m\n");
        return 1;
    }
    unsigned char salt[8];
    ssize_t n = read(fd, salt, sizeof(salt));
    close(fd);
    if (n != 8) {
        fprintf(stderr, "short salt read: %zd\n", n);
        return 1;
    }
    int out = open(OUT_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        fprintf(stderr, "cannot open output: %m\n");
        return 1;
    }
    ssize_t w = write(out, salt, 8);
    close(out);
    if (w != 8) {
        fprintf(stderr, "short salt write: %zd\n", w);
        return 1;
    }
    printf("salt dumped (%d bytes)\n", (int)w);
    return 0;
}
