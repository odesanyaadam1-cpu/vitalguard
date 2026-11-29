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

    int coid = name_open(MONITOR_NAME, 0);
    if (coid == -1) {
        perror("name_open (is the monitor running?)");
        return EXIT_FAILURE;
    }

    usleep(500000);  /* start half a second after the ECG */

    for (uint32_t i = 1; i <= READINGS; i++) {
        spo2_msg_t msg = { .type = MSG_SPO2, .spo2 = 98, .pleth_ok = 1,
                           .sequence = i };

        if (strcmp(scenario, "probe") == 0 && i >= 8 && i <= 11) {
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
        sleep(1);
    }

    uint16_t done = MSG_DONE;
    MsgSend(coid, &done, sizeof done, NULL, 0);
    name_close(coid);
    return EXIT_SUCCESS;
}
