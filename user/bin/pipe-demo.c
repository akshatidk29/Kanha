#include "stdio.h"
#include "string.h"
#include "ulib.h"

#define PAYLOAD_SIZE 768u

static char payloadByte(uint32_t index) {
    return 'a' + index % 26;
}

static int sendPayload(int expectClose) {
    char payload[PAYLOAD_SIZE];
    for (uint32_t i = 0; i < sizeof(payload); i++)
        payload[i] = payloadByte(i);

    sleep(30);
    int count = write(1, payload, sizeof(payload));
    if (!expectClose)
        return count == sizeof(payload) ? 0 : 1;
    if (count <= 0 || count >= (int)sizeof(payload) || write(1, payload, 1) != -1)
        return 1;

    const char message[] = "pipe-demo: writer saw closed reader\n";
    write(2, message, sizeof(message) - 1);
    return 0;
}

static int receivePayload(int early) {
    char buffer[64];
    uint32_t total = 0;
    int count;
    while ((count = read(0, buffer, sizeof(buffer))) > 0) {
        for (int i = 0; i < count; i++) {
            if (buffer[i] != payloadByte(total + i))
                return 1;
        }
        total += count;
        if (early) {
            puts("pipe-demo: reader closed early");
            return 0;
        }
        if (total == sizeof(buffer))
            sleep(40);
    }
    if (count < 0 || total != PAYLOAD_SIZE)
        return 1;
    printf("pipe-demo: received %u ordered bytes and EOF\n", total);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2) {
        if (strcmp(argv[1], "send") == 0)
            return sendPayload(0);
        if (strcmp(argv[1], "expect-close") == 0)
            return sendPayload(1);
        if (strcmp(argv[1], "receive") == 0)
            return receivePayload(0);
        if (strcmp(argv[1], "early") == 0)
            return receivePayload(1);
        if (strcmp(argv[1], "hold") == 0) {
            int writer = dup2(1, 15);
            if (writer < 0 || close(1) != 0 || write(writer, "K", 1) != 1)
                return 1;
            sleep(80);
            return close(writer) != 0;
        }
        if (strcmp(argv[1], "one") == 0) {
            char value;
            if (read(0, &value, 1) != 1 || value != 'K' || read(0, &value, 1) != 0)
                return 1;
            puts("pipe-demo: one byte followed by EOF");
            return 0;
        }
        if (strcmp(argv[1], "empty") == 0) {
            sleep(30);
            return 0;
        }
        if (strcmp(argv[1], "eof") == 0) {
            char byte;
            if (read(0, &byte, 1) != 0)
                return 1;
            puts("pipe-demo: EOF without data");
            return 0;
        }
    }
    puts("Usage: pipe-demo send|receive|expect-close|early|empty|eof|hold|one");
    return 1;
}
