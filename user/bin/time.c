#include "stdio.h"
#include "ulib.h"
#include "string.h"
#include "timer.h"

int main(int argc, char **argv) {
    
    if (argc < 2) {
        printf(COLOR_CYAN "Usage: time <command> [arguments]" COLOR_RESET "\n");
        return 1;
    }

    const char *path = argv[1];
    char fullPath[128];
    if (path[0] != '/' && !(path[0] == '.' && path[1] == '/')) {
        if (strlen(path) > sizeof(fullPath) - sizeof("/bin/")) {
            printf("time: command name is too long\n");
            return 1;
        }
        strcpy(fullPath, "/bin/");
        strcat(fullPath, path);
        path = fullPath;
    }

    uint32_t frequency;
    uint64_t start = timerTicks(&frequency);
    int child = fork();
    if (child < 0) {
        printf("time: fork failed\n");
        return 1;
    }
    if (child == 0) {
        exec(path, argv + 1);
        printf("time: cannot execute %s\n", argv[1]);
        return 127;
    }

    int status;
    if (waitpid(child, &status, 0) != child) {
        printf("time: wait failed\n");
        return 1;
    }

    uint64_t elapsed = timerElapsed(start);
    if (elapsed > UINT32_MAX) {
        printf("time: elapsed time exceeds %u ticks, exit status %d\n", UINT32_MAX, status);
    } else {
        printf("time: %u guest ticks (%u Hz nominal), exit status %d\n",
               (uint32_t)elapsed, frequency, status);
    }
    return status;
}
