/* Simulated SpO2 sensor. Usage: sensor probe|emergency|unfixed */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <unistd.h>

#include "common.h"

#define READINGS 20

int main(int argc, char *argv[])
{
    const char *scenario = (argc > 1) ? argv[1] : "probe";

    set_priority(PRIO_SENSOR);

    int coid = name_open(MONITOR_NAME, 0);
    if (coid == -1) {
        perror("name_open (is the monitor running?)");
        return EXIT_FAILURE;
    }

    /* "bench" is the timing test: many low readings, 10 ms apart. */
    int bench = strcmp(scenario, "bench") == 0;
    uint32_t readings = bench ? 1000 : READINGS;
    uint64_t period_ns = bench ? 10000000u : 1000000000u;

    usleep(500000);  /* start half a second after the ECG */
    uint64_t due = now_ns() - period_ns;  /* so the first is due now */

    for (uint32_t i = 1; i <= readings; i++) {
        /* Sleep until an exact time, so lateness can be measured. */
        due += period_ns;
        if (due + period_ns < now_ns()) {
            due = now_ns();  /* far behind: do not count old delay twice */
        }
        struct timespec wake = { .tv_sec = (time_t)(due / 1000000000u),
                                 .tv_nsec = (long)(due % 1000000000u) };
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &wake, NULL);

        spo2_msg_t msg = { .type = MSG_SPO2, .spo2 = 98, .pleth_ok = 1,
                           .sequence = i, .due_ns = due };

        if (bench) {
            msg.spo2 = 84;
        } else if (strcmp(scenario, "probe") == 0 && i >= 8 && i <= 11) {
            msg.spo2 = 0;      /* probe slips off, then is put back */
            msg.pleth_ok = 0;
        } else if (strcmp(scenario, "unfixed") == 0 && i >= 8) {
            msg.spo2 = 0;      /* signal lost and never comes back */
            msg.pleth_ok = 0;
        } else if (strcmp(scenario, "emergency") == 0 && i >= 8) {
            int value = 98 - (int)(i - 7) * 3;  /* steady fall */
            msg.spo2 = (uint16_t)(value < 75 ? 75 : value);
        }

        if (MsgSend(coid, &msg, sizeof msg, NULL, 0) == -1) {
            perror("MsgSend");
            name_close(coid);
            return EXIT_FAILURE;
        }
    }

    uint16_t done = MSG_DONE;
    MsgSend(coid, &done, sizeof done, NULL, 0);
    name_close(coid);
    return EXIT_SUCCESS;
}
