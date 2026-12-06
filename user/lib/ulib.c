#include "ulib.h"

static inline int syscall0(int syscallNum) {
    int ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(syscallNum) : "memory");
    return ret;
}

static inline int syscall1(int syscallNum, int arg1) {
    int ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(syscallNum), "b"(arg1) : "memory");
    return ret;
}

static inline int syscall2(int syscallNum, int arg1, int arg2) {
    int ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(syscallNum), "b"(arg1), "c"(arg2) : "memory");
    return ret;
}

static inline int syscall3(int syscallNum, int arg1, int arg2, int arg3) {
    int ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(syscallNum), "b"(arg1), "c"(arg2), "d"(arg3) : "memory");
    return ret;
}


void exit(int status) {
    syscall1(SYS_EXIT, status);
    while (1);
}

int write(int fd, const void *buf, size_t count) {
    return syscall3(SYS_WRITE, fd, (int)buf, (int)count);
}

int read(int fd, void *buf, size_t count) {
    return syscall3(SYS_READ, fd, (int)buf, (int)count);
}

int open(const char *path, int flags) {
    return syscall2(SYS_OPEN, (int)path, flags);
}

int close(int fd) {
    return syscall1(SYS_CLOSE, fd);
}

int pipe(int ends[2]) {
    return syscall1(SYS_PIPE, (int)ends);
}

int dup2(int oldFd, int newFd) {
    return syscall2(SYS_DUP2, oldFd, newFd);
}

int mkdir(const char *path) {
    return syscall1(SYS_MKDIR, (int)path);
}

void yield(void) {
    syscall0(SYS_YIELD);
}

void sleep(uint32_t ms) {
    syscall1(SYS_SLEEP, (int)ms);
}

int spawn(const char *path) {
    return syscall1(SYS_SPAWN, (int)path);
}

int fork(void) {
    return syscall0(SYS_FORK);
}

int exec(const char *path, char *const argv[]) {
    return syscall2(SYS_EXEC, (int)path, (int)argv);
}

int waitpid(int pid, int *status, int options) {
    return syscall3(SYS_WAITPID, pid, (int)status, options);
}

int wait(int *status) {
    return waitpid(-1, status, 0);
}

int readDir(const char *path, char *buf, size_t maxLen) {
    return syscall3(SYS_READDIR, (int)path, (int)buf, (int)maxLen);
}

int getCwd(char *buf){
    return syscall1(SYS_GETCWD, (int)buf);
}
int chDir(const char *path){
    return syscall1(SYS_CHDIR, (int)path);
}

void *anonReserve(uint32_t pages) {
    return (void *)(uintptr_t)syscall1(SYS_ANON_RESERVE, (int)pages);
}

uint32_t anonResident(void) {
    return (uint32_t)syscall0(SYS_ANON_RESIDENT);
}

void anonRelease(void) {
    syscall0(SYS_ANON_RELEASE);
}
