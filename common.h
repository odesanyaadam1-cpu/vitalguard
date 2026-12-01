/* Things the sensors and the monitor must agree on. */
#ifndef COMMON_H
#define COMMON_H

#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/iomsg.h>
#include <time.h>

/* Priorities: a higher number runs first. Ordinary programs run at 10.
 * When the monitor receives a message, QNX lends it the sender's priority. */
#define PRIO_SENSOR   20
#define PRIO_MONITOR  21
#define PRIO_WATCHDOG 22

/* The monitor registers this name so the sensors can find it. */
#define MONITOR_NAME "vitalguard_monitor"

/* Our message types. They sit above the range QNX uses for itself. */
#define MSG_SPO2 (_IO_MAX + 1)
#define MSG_ECG  (_IO_MAX + 2)
#define MSG_DONE (_IO_MAX + 3)  /* "I am stopping on purpose" */

/* One reading from the SpO2 sensor. */
typedef struct {
    uint16_t type;      /* must be the first field: MSG_SPO2 */
    uint16_t spo2;      /* oxygen saturation, percent */
    uint16_t pleth_ok;  /* 1 = pulse waveform present, 0 = flat */
    uint32_t sequence;  /* reading number */
    uint64_t due_ns;    /* when this reading was due to be taken */
} spo2_msg_t;

/* One reading from the ECG. */
typedef struct {
    uint16_t type;        /* must be the first field: MSG_ECG */
    uint16_t heart_rate;  /* beats per minute */
} ecg_msg_t;

static inline uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

/* Setting VG_NO_PRIORITY leaves the priority alone, for comparison tests. */
static inline void set_priority(int priority)
{
    if (getenv("VG_NO_PRIORITY") != NULL) {
        return;
    }
    struct sched_param param = { .sched_priority = priority };
    pthread_setschedparam(pthread_self(), SCHED_RR, &param);
}

#endif
