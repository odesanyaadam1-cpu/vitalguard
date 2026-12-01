@echo off
rem Timing test: how quickly is a low reading judged while the VM is busy?
rem Runs once with every program at ordinary priority, then with priorities.
setlocal
call "%~dp0build.bat" || exit /b 1
call "%USERPROFILE%\qnx800_2\qnxsdp-env.bat" >nul 2>&1
@echo off

set IP=
cd /d "%USERPROFILE%\qnxvm"
for /f "delims=" %%i in ('mkqnximage --getip') do set IP=%%i
if "%IP%"=="" (echo Could not find the VM. Is it running? & exit /b 1)

set OPTS=-i "%USERPROFILE%\.ssh\qnxvm_ed25519" -o "UserKnownHostsFile=%USERPROFILE%\.ssh\qnxvm_known_hosts" -o StrictHostKeyChecking=accept-new -o BatchMode=yes -o MACs=hmac-sha2-256-etm@openssh.com

ssh %OPTS% root@%IP% "mkdir -p /data/vitalguard; slay -f watchdog ecg sensor monitor load; true" || exit /b 1
scp %OPTS% "%~dp0build\monitor" "%~dp0build\sensor" "%~dp0build\load" root@%IP%:/data/vitalguard/ || exit /b 1

set RUN=cd /data/vitalguard; chmod +x monitor sensor load; ./load 30 ^& sleep 1; ./monitor quiet ^& sleep 1; ./sensor bench; sleep 1; slay -f monitor load; true

echo.
echo WITHOUT priorities, machine busy:
ssh %OPTS% root@%IP% "export VG_NO_PRIORITY=1; %RUN%"
echo.
echo WITH priorities, machine busy:
ssh %OPTS% root@%IP% "%RUN%"
