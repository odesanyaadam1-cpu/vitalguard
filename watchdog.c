/* Watchdog: starts the sensors and restarts any that crashes. */
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common.h"

#define SENSORS      2
#define MAX_RESTARTS 3

extern char **environ;

typedef struct {
    const char *path;
    pid_t       pid;
    int         restarts;
} child_t;

static int start(child_t *c, const char *scenario)
{
    char *args[] = { (char *)c->path, (char *)scenario, NULL };
    int err = posix_spawn(&c->pid, c->path, NULL, NULL, args, environ);
    if (err != 0) {
        fprintf(stderr, "watchdog: could not start %s (error %d)\n",
                c->path, err);
        c->pid = -1;
        return 0;
    }
    return 1;
}

int main(int argc, char *argv[])
{
    const char *scenario = (argc > 1) ? argv[1] : "probe";
    child_t child[SENSORS] = { { .path = "./ecg" }, { .path = "./sensor" } };
    int running = 0;

    setvbuf(stdout, NULL, _IOLBF, 0);
    set_priority(PRIO_WATCHDOG);
    for (int i = 0; i < SENSORS; i++) {
        running += start(&child[i], scenario);
    }

    while (running > 0) {
        int status;
        pid_t pid = waitpid(-1, &status, 0);  /* sleep until one stops */
        if (pid == -1) {
            perror("waitpid");
            return EXIT_FAILURE;
        }

        for (int i = 0; i < SENSORS; i++) {
            if (child[i].pid != pid) {
                continue;
            }
            running--;
            int finished = WIFEXITED(status) && WEXITSTATUS(status) == 0;
            if (!finished && child[i].restarts < MAX_RESTARTS) {
                child[i].restarts++;
                printf("watchdog: %s crashed, restarting\n", child[i].path);
                sleep(2);  /* short pause before trying again */
                /* "normal" has no pretend faults, so it stays up. */
                running += start(&child[i], "normal");
            }
        }
    }
    return EXIT_SUCCESS;
}
