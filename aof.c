#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "aof.h"
#include "command.h"

static FILE *file = NULL;

int aof_open(const char *path) {
    file = fopen(path, "ab");

    return file == NULL ? -1 : 0;
}

void aof_append(const struct command *cmd) {
    if (file == NULL) {
        return;
    }
    
    fprintf(file, "*%d\r\n", cmd->argc);

    for (int i = 0; i < cmd->argc; i++) {
        fprintf(file, "$%zu\r\n", cmd->len[i]);
        fwrite(cmd->argv[i], 1, cmd->len[i], file);
        fwrite("\r\n", 1, 2, file);
    }

    fflush(file);
}

void aof_sync(void) {
    if (file != NULL) {
        fsync(fileno(file));
    }
}

int aof_load(const char *path) {
    FILE *in = fopen(path, "rb");
    if (in == NULL) {
        return errno == ENOENT ? 0 : -1;   
    }

    char buf[4096];
    size_t used = 0;
    long valid = 0;   
    size_t n;

    while ((n = fread(buf + used, 1, sizeof buf - used, in)) > 0) {
        used += n;
        size_t done = 0;
        while (done < used) {
            struct command cmd;
            ssize_t parsed = parse_command(buf + done, used - done, &cmd);

            if (parsed == 0) {
                break;
            }
            if (parsed < 0) {
                fclose(in);

                return -1;
            }

            run_command(-1, &cmd);   

            done += parsed;
            valid += parsed;
        }

        memmove(buf, buf + done, used - done);

        used -= done;
    }
    
    fclose(in);

    if (used > 0 && truncate(path, valid) != 0) {
        return -1;
    }

    return 0;
}