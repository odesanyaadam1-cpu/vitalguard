@echo off
rem Builds both programs for an x86_64 QNX virtual machine.
setlocal
call "%USERPROFILE%\qnx800_2\qnxsdp-env.bat" >nul 2>&1
@echo off
cd /d "%~dp0"
if not exist build mkdir build
qcc -Vgcc_ntox86_64 -Wall -Wextra -g -o build\monitor monitor.c || exit /b 1
qcc -Vgcc_ntox86_64 -Wall -Wextra -g -o build\sensor sensor.c || exit /b 1
qcc -Vgcc_ntox86_64 -Wall -Wextra -g -o build\ecg ecg.c || exit /b 1
qcc -Vgcc_ntox86_64 -Wall -Wextra -g -o build\watchdog watchdog.c || exit /b 1
qcc -Vgcc_ntox86_64 -Wall -Wextra -g -o build\load load.c || exit /b 1
echo BUILD OK
