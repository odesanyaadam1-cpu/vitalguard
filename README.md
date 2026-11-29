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

## Running it

You need Windows, QNX SDP 8.0 and a running x86_64 QNX virtual machine created with `mkqnximage`.

The scripts assume these locations, so edit them if yours differ:

- SDP in `%USERPROFILE%\qnx800_2`
- Virtual machine directory in `%USERPROFILE%\qnxvm`
- SSH key for the virtual machine at `%USERPROFILE%\.ssh\qnxvm_ed25519`

Then run:

```
run.bat probe
```

| Scenario | What is simulated |
|---|---|
| `probe` | The SpO2 probe slips off and is put back |
| `emergency` | Oxygen falls and heart rate rises |
| `unfixed` | The SpO2 signal is lost and not restored |
| `crash` | The ECG program crashes |
| `freeze` | The ECG program stops sending for a while |

## Dashboard

With Python 3 installed, run `dashboard.bat` to open a web page on your own computer with a button for each scenario. The readings, alarms and log come live from the programs on QNX. The moving waveforms are illustrations, not recorded signals.

## Limitations

- All signals are simulated.
- A normal ECG does not guarantee a pulse, so "check probe" can be wrong. This is why it escalates. Blood pressure is not yet used.
- A crashed sensor is restarted; a frozen one is only reported.
- Crash and freeze tests were run on the ECG only.
- Thread priorities and response times have not been tuned or measured.
