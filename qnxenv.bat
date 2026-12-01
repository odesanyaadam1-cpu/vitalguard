@echo off
rem Sets up the QNX SDP 8.0 tools for the other scripts.
rem Uses VG_QNX_SDP if set, otherwise looks in %USERPROFILE%\qnx800,
rem then %USERPROFILE%\qnx800_2.
if not defined VG_QNX_SDP if exist "%USERPROFILE%\qnx800\qnxsdp-env.bat" set "VG_QNX_SDP=%USERPROFILE%\qnx800"
if not defined VG_QNX_SDP if exist "%USERPROFILE%\qnx800_2\qnxsdp-env.bat" set "VG_QNX_SDP=%USERPROFILE%\qnx800_2"
if not defined VG_QNX_SDP (
    echo QNX SDP 8.0 not found in %USERPROFILE%\qnx800 or %USERPROFILE%\qnx800_2. 1>&2
    echo Set VG_QNX_SDP to the folder that contains qnxsdp-env.bat. 1>&2
    exit /b 1
)
if not exist "%VG_QNX_SDP%\qnxsdp-env.bat" (
    echo No qnxsdp-env.bat in VG_QNX_SDP=%VG_QNX_SDP% 1>&2
    exit /b 1
)
call "%VG_QNX_SDP%\qnxsdp-env.bat" >nul 2>&1
@echo off
exit /b 0
