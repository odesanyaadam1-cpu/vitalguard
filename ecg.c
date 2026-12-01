/* Simulated ECG: a separate program that sends heart rate every second. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <unistd.h>

#include "common.h"

#define READINGS 21

int main(int argc, char *argv[])
{
    const char *scenario = (argc > 1) ? argv[1] : "probe";

    set_priority(PRIO_SENSOR);

    int coid = name_open(MONITOR_NAME, 0);
    if (coid == -1) {
        perror("name_open (is the monitor running?)");
        return EXIT_FAILURE;
    }

    for (int i = 1; i <= READINGS; i++) {
        ecg_msg_t msg = { .type = MSG_ECG, .heart_rate = 75 };

        /* Pretend faults, used to test recovery. */
        if (i == 8 && strcmp(scenario, "crash") == 0) {
            abort();   /* the program dies */
        }
        if (i == 8 && strcmp(scenario, "freeze") == 0) {
            sleep(7);  /* still alive, but silent */
        }

        /* A real emergency also disturbs the heart rate. */
        if (strcmp(scenario, "emergency") == 0 && i >= 8) {
            int rate = 75 + (i - 7) * 10;
            msg.heart_rate = (uint16_t)(rate > 140 ? 140 : rate);
        }

        if (MsgSend(coid, &msg, sizeof msg, NULL, 0) == -1) {
            perror("MsgSend");
            name_close(coid);
            return EXIT_FAILURE;
        }
        sleep(1);
    }

    uint16_t done = MSG_DONE;
    MsgSend(coid, &done, sizeof done, NULL, 0);
    name_close(coid);
    return EXIT_SUCCESS;
}
