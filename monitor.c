/* Monitor: decides between "check the probe" and a real emergency. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <time.h>

#include "common.h"

/* Demo thresholds only. They are not clinically validated. */
#define SPO2_LOW         90  /* percent */
#define HR_LOW           50  /* beats per minute */
#define HR_HIGH         120
#define ECG_STALE_SEC     3  /* older ECG data is not trusted */
#define PROBE_LIMIT       5  /* flat readings allowed before escalating */
#define SILENT_SEC        3  /* longer silence than this is a fault */

#define PULSE_TICK _PULSE_CODE_MINAVAIL  /* our once-a-second timer */

/* A message can be one of ours, a short system "pulse", or a system message. */
typedef union {
    uint16_t      type;
    struct _pulse pulse;
    spo2_msg_t    spo2;
    ecg_msg_t     ecg;
} incoming_t;

/* What the monitor remembers between messages. */
/* "monitor quiet" prints only a timing summary, for the timing test. */
static int      quiet;
static uint64_t timed, total_ns, worst_ns;

static int heart_rate;
static int flat_count;  /* flat SpO2 readings in a row */

typedef struct {
    const char *name;
    int         active;  /* 1 = we expect readings from it */
    int         fault;   /* 1 = crashed or silent */
    int         scoid;   /* which connection it is using */
    time_t      last;    /* when it last spoke */
} sensor_t;

static sensor_t spo2 = { .name = "SpO2" };
static sensor_t ecg  = { .name = "ECG" };

static time_t now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);  /* never jumps backwards */
    return ts.tv_sec;
}

static void heard_from(sensor_t *s, int scoid)
{
    if (s->fault) {
        printf("monitor: %s restored\n", s->name);
    }
    s->active = 1;
    s->fault = 0;
    s->scoid = scoid;
    s->last = now_seconds();
}

static void raise_fault(sensor_t *s, const char *why)
{
    s->fault = 1;
    printf("monitor: *** SENSOR FAULT: %s %s ***\n", s->name, why);
}

static void check_silence(sensor_t *s)
{
    if (s->active && !s->fault && now_seconds() - s->last > SILENT_SEC) {
        raise_fault(s, "has gone silent");
    }
}

static void judge_spo2(const spo2_msg_t *m)
{
    int ecg_fresh = ecg.active && !ecg.fault &&
                    now_seconds() - ecg.last <= ECG_STALE_SEC;
    int hr_normal = heart_rate >= HR_LOW && heart_rate <= HR_HIGH;
    const char *verdict;

    if (m->pleth_ok) {
        flat_count = 0;
        verdict = (m->spo2 < SPO2_LOW) ? "*** EMERGENCY: LOW SpO2 ***" : "ok";
    } else {
        flat_count++;
        if (!ecg_fresh || !hr_normal) {
            verdict = "*** EMERGENCY: signal lost, ECG not reassuring ***";
        } else if (flat_count > PROBE_LIMIT) {
            verdict = "*** EMERGENCY: signal still lost, CHECK PATIENT ***";
        } else {
            verdict = "check probe (ECG normal)";
        }
    }

    /* The decision is made: how long after the reading was due? */
    uint64_t taken = now_ns() - m->due_ns;
    timed++;
    total_ns += taken;
    if (taken > worst_ns) worst_ns = taken;
    if (quiet) {
        return;
    }

    /* Never show an old heart rate as if it were current. */
    char hr_text[8] = "---";
    if (ecg_fresh) {
        snprintf(hr_text, sizeof hr_text, "%d", heart_rate);
    }

    printf("#%-2u SpO2 %3u%%  wave %-4s HR %3s  %s\n",
           (unsigned)m->sequence, (unsigned)m->spo2,
           m->pleth_ok ? "ok" : "FLAT", hr_text, verdict);
}

int main(int argc, char *argv[])
{
    quiet = argc > 1 && strcmp(argv[1], "quiet") == 0;
    set_priority(PRIO_MONITOR);

    name_attach_t *attach = name_attach(NULL, MONITOR_NAME, 0);
    if (attach == NULL) {
        perror("name_attach");
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    /* Ask QNX to send us a pulse every second, so we notice silence. */
    int self = ConnectAttach(0, 0, attach->chid, _NTO_SIDE_CHANNEL, 0);
    struct sigevent event;
    SIGEV_PULSE_INIT(&event, self, SIGEV_PULSE_PRIO_INHERIT, PULSE_TICK, 0);
    timer_t timer;
    struct itimerspec every_second = { .it_value = { .tv_sec = 1 },
                                       .it_interval = { .tv_sec = 1 } };
    if (self == -1 || timer_create(CLOCK_MONOTONIC, &event, &timer) == -1 ||
        timer_settime(timer, 0, &every_second, NULL) == -1) {
        perror("timer setup");
        return EXIT_FAILURE;
    }
    printf("monitor: ready\n");

    for (;;) {
        incoming_t msg;

        /* Sleep here until something arrives. */
        struct _msg_info info;
        rcvid_t rcvid = MsgReceive(attach->chid, &msg, sizeof msg, &info);
        if (rcvid == -1) {
            perror("MsgReceive");
            break;
        }

        if (rcvid == 0) {  /* a pulse, not a message */
            if (msg.pulse.code == PULSE_TICK) {
                check_silence(&spo2);
                check_silence(&ecg);
            } else if (msg.pulse.code == _PULSE_CODE_DISCONNECT) {
                /* A sensor that vanishes without MSG_DONE has crashed. */
                sensor_t *all[] = { &spo2, &ecg };
                for (int i = 0; i < 2; i++) {
                    if (all[i]->active && all[i]->scoid == msg.pulse.scoid) {
                        raise_fault(all[i], "connection lost");
                        all[i]->scoid = 0;
                    }
                }
                ConnectDetach(msg.pulse.scoid);
            }
            continue;
        }

        switch (msg.type) {
        case _IO_CONNECT:  /* sent by name_open() */
            MsgReply(rcvid, EOK, NULL, 0);
            break;
        case MSG_ECG:
            MsgReply(rcvid, EOK, NULL, 0);
            heart_rate = msg.ecg.heart_rate;
            heard_from(&ecg, info.scoid);
            break;
        case MSG_SPO2:
            /* Reply first so the sensor is not kept waiting. */
            MsgReply(rcvid, EOK, NULL, 0);
            heard_from(&spo2, info.scoid);
            judge_spo2(&msg.spo2);
            break;
        case MSG_DONE:  /* a planned stop is not a fault */
            MsgReply(rcvid, EOK, NULL, 0);
            if (spo2.scoid == info.scoid) spo2.active = 0;
            if (quiet && spo2.scoid == info.scoid && timed > 0) {
                printf("decisions %llu, average %.3f ms, worst %.3f ms\n",
                       (unsigned long long)timed,
                       (double)total_ns / (double)timed / 1e6,
                       (double)worst_ns / 1e6);
            }
            if (ecg.scoid == info.scoid) ecg.active = 0;
            break;
        default:
            MsgError(rcvid, ENOSYS);
            break;
        }
    }

    name_detach(attach, 0);
    return EXIT_FAILURE;
}
