# VitalGuard

A simulated patient monitor on **QNX 8.0** that tries to tell a real emergency apart from a faulty sensor, to help reduce alarm fatigue.

**This is a student prototype with simulated signals. It is not a medical device, and its thresholds are not clinically validated.**

## What it does

| Situation | Response |
|---|---|
| SpO2 below 90% with a pulse waveform present | Emergency |
| SpO2 waveform flat, ECG heart rate normal | "Check probe" |
| Waveform still flat after 5 readings | Emergency: check the patient |
| Waveform flat, ECG abnormal or unavailable | Emergency |
| A sensor program crashes | "Sensor fault", then the watchdog restarts it |
| A sensor goes silent for more than 3 seconds | "Sensor fault" |

## How it uses QNX

- Each part is a separate process: `monitor`, `sensor` (SpO2), `ecg` and `watchdog`.
- Sensors send readings to the monitor with QNX message passing (`MsgSend`, `MsgReceive`, `MsgReply`).
- The sensors find the monitor by name (`name_attach`, `name_open`).
- A disconnect pulse tells the monitor when a sensor has died, and a timer pulse lets it notice silence.
- The watchdog starts the sensors with `posix_spawn` and restarts one that crashes.
- Thread priorities keep alarms timely on a busy machine: watchdog 22, monitor 21, sensors 20, above ordinary programs at 10.

## Timing test

How long after a low SpO2 reading is due does the monitor decide on it, while other programs keep the processors busy?

| Run | Average, no priorities | Average, with priorities | Worst, no priorities | Worst, with priorities |
|---|---|---|---|---|
| 1 | 11.98 ms | 0.89 ms | 107.15 ms | 3.24 ms |
| 2 | 11.56 ms | 1.50 ms | 36.26 ms | 8.88 ms |
| 3 | 11.36 ms | 0.71 ms | 39.02 ms | 4.67 ms |

Each run takes 1000 readings, 10 ms apart, with `load` running 8 busy threads at ordinary priority on a VMware virtual machine with 2 processors. Run it yourself with `bench.bat`. Setting `VG_NO_PRIORITY` turns the priorities off for comparison.

These are measurements from a virtual machine, not guaranteed response times.

## Where to verify the QNX use

| File | QNX features |
|---|---|
| `monitor.c` | `name_attach`, `MsgReceive`, `MsgReply`, `MsgError`, disconnect pulses, a timer delivering pulses (`SIGEV_PULSE_INIT`, `timer_create`) |
| `sensor.c`, `ecg.c` | `name_open`, `MsgSend`, `name_close` |
| `common.h` | Message types placed above `_IO_MAX`, `pthread_setschedparam` with `SCHED_RR` |
| `sensor.c`, `load.c`, `bench.bat` | Timing test using `clock_nanosleep` to an absolute time |
| `watchdog.c` | `posix_spawn`, `waitpid` |
| `build.bat` | Cross-compiles with `qcc` |

## Build and run

| | |
|---|---|
| QNX version | QNX 8.0 (SDP 8.0) |
| Target | x86_64 virtual machine built with `mkqnximage --type=vmware`, run in VMware Workstation 17. Not tested on QEMU or physical hardware. |
| Toolchain | `qcc` from SDP 8.0 (GCC 12.2.0), variant `gcc_ntox86_64` |
| Host | Windows 11 |

Create the SSH key first with `ssh-keygen -t ed25519 -f %USERPROFILE%\.ssh\qnxvm_ed25519`, leaving the passphrase empty.

To create the virtual machine, open a command prompt, make the folder `%USERPROFILE%\qnxvm`, change into it and run the following. Use `qnx800` or whichever folder your SDP is installed in, and replace `YOU` with your Windows user name.

```
%USERPROFILE%\qnx800\qnxsdp-env.bat
mkqnximage --type=vmware --arch=x86_64 --ssh-ident=C:/Users/YOU/.ssh/qnxvm_ed25519.pub --build
mkqnximage --run
```

`build.bat` compiles the four programs and the `load` test tool into `build\`. `run.bat` builds them, copies them to the virtual machine and runs a scenario.

The scripts assume these locations:

- SDP in `%USERPROFILE%\qnx800` or `%USERPROFILE%\qnx800_2`. If yours is elsewhere, set `VG_QNX_SDP` to its folder first, for example `set VG_QNX_SDP=D:\qnx800`.
- Virtual machine directory in `%USERPROFILE%\qnxvm`
- SSH key for the virtual machine at `%USERPROFILE%\.ssh\qnxvm_ed25519`

Then run:

```
run.bat probe
```

That works in Command Prompt. In PowerShell, which is the usual terminal in VS Code, type `.\run.bat probe` instead. The same goes for the other scripts, for example `.\dashboard.bat`.

Close the dashboard before using `run.bat` or `bench.bat`, since they all use the same programs on the virtual machine.

| Scenario | What is simulated |
|---|---|
| `probe` | The SpO2 probe slips off and is put back |
| `emergency` | Oxygen falls and heart rate rises |
| `unfixed` | The SpO2 signal is lost and not restored |
| `crash` | The ECG program crashes |
| `freeze` | The ECG program stops sending for a while |

## Dashboard

With Python 3 installed, run `dashboard.bat` to open a web page on your own computer with a button for each scenario. The readings, alarms and log come live from the programs on QNX. The moving waveforms are illustrations, not recorded signals.

The page also makes sounds, modelled on how bedside monitors rank their alarms:

- An emergency plays fast, high-pitched bursts of beeps.
- A sensor fault or "check probe" plays a slower, lower set of 3 beeps.
- Each heartbeat plays a short blip whose pitch drops as SpO2 falls.

The **Sound** button turns the sounds off and on.

## Limitations

- All signals are simulated.
- A normal ECG does not guarantee a pulse, so "check probe" can be wrong. This is why it escalates. Blood pressure is not yet used.
- A crashed sensor is restarted; a frozen one is only reported.
- Crash and freeze tests were run on the ECG only.
- Response times were measured only in a virtual machine, for the SpO2 path, against processor load.
