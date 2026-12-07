#include "stdio.h"
#include "ulib.h"
#include "string.h"

int main(int argc, char **argv) {
    if (argc < 3) {
        printf(COLOR_CYAN "Usage: writefile <filename> <content>" COLOR_RESET "\n");
        return 1;
    }

    int fd = open(argv[1], O_CREAT | O_WRONLY | O_TRUNC);
    if (fd < 0) {
        printf(COLOR_BRIGHT_RED "writefile: cannot open %s" COLOR_RESET "\n", argv[1]);
        return 1;
    }

    for (int i = 2; i < argc; i++) {
        size_t len = strlen(argv[i]);
        const char *separator = i < argc - 1 ? " " : "\n";
        if (write(fd, argv[i], len) != (int)len || write(fd, separator, 1) != 1) {
            close(fd);
            printf(COLOR_BRIGHT_RED "writefile: cannot write %s" COLOR_RESET "\n", argv[1]);
            return 1;
        }
    }

    return close(fd) != 0;
}

