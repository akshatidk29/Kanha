#include "stdio.h"
#include "ulib.h"
#include "string.h"

int main(int argc, char *argv[]) {

    int fromFile = argc >= 2 && strcmp(argv[1], "-") != 0;
    int fd = fromFile ? open(argv[1], O_RDONLY) : 0;
    if (fd < 0) {
        printf(COLOR_BRIGHT_RED "cat: cannot open %s\n" COLOR_RESET, argv[1]);
        return 1;
    }

    char buffer[256];
    int bytesRead;

    while ((bytesRead = read(fd, buffer, sizeof(buffer))) > 0) {
        if (write(1, buffer, (size_t)bytesRead) != bytesRead) {
            bytesRead = -1;
            break;
        }
    }

    if (fromFile)
        close(fd);
    return bytesRead < 0;
}

