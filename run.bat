@echo off
rem Builds VitalGuard, copies it to the running QNX VM and runs it.
rem Start the VM first.
rem Usage: run.bat [probe^|emergency^|unfixed^|crash^|freeze]
setlocal
set SCENARIO=%~1
if "%SCENARIO%"=="" set SCENARIO=probe
call "%~dp0build.bat" || exit /b 1
call "%~dp0qnxenv.bat" || exit /b 1

set IP=
cd /d "%USERPROFILE%\qnxvm"
for /f "delims=" %%i in ('mkqnximage --getip') do set IP=%%i
if "%IP%"=="" (echo Could not find the VM. Is it running? & exit /b 1)

set OPTS=-i "%USERPROFILE%\.ssh\qnxvm_ed25519" -o "UserKnownHostsFile=%USERPROFILE%\.ssh\qnxvm_known_hosts" -o StrictHostKeyChecking=accept-new -o BatchMode=yes -o MACs=hmac-sha2-256-etm@openssh.com

rem Stop any copy left running (for example by the dashboard): QNX will not
rem overwrite the file of a program that is still running.
ssh %OPTS% root@%IP% "mkdir -p /data/vitalguard; slay -f watchdog ecg sensor monitor; true" || exit /b 1
scp %OPTS% "%~dp0build\monitor" "%~dp0build\sensor" "%~dp0build\ecg" "%~dp0build\watchdog" root@%IP%:/data/vitalguard/ || exit /b 1
echo Scenario: %SCENARIO%
ssh %OPTS% root@%IP% "cd /data/vitalguard; chmod +x monitor sensor ecg watchdog; ./monitor & sleep 2; ./watchdog %SCENARIO%; sleep 1; slay monitor; true"
