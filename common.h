/* Things the sensors and the monitor must agree on. */
#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <sys/iomsg.h>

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
} spo2_msg_t;

/* One reading from the ECG. */
typedef struct {
    uint16_t type;        /* must be the first field: MSG_ECG */
    uint16_t heart_rate;  /* beats per minute */
} ecg_msg_t;

#endif
