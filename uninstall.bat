@echo off
rem 確認後移除指定 DCS 使用者資料目錄中的模組
rem 使用方式 uninstall.bat [DCS 使用者資料目錄]

rem 取得待移除的模組路徑
set MOD_NAME=F-CK-1C

if not "%~1"=="" (
  set TARGET_ROOT=%~1
) else (
  set TARGET_ROOT=%USERPROFILE%\Saved Games\DCS
)

set DST=%TARGET_ROOT%\Mods\aircraft\%MOD_NAME%

rem 要求輸入確認文字
echo This will remove "%DST%" if it exists.
set /p CONFIRM=Type YES to proceed: 
if /I not "%CONFIRM%"=="YES" (
  echo Aborted.
  pause
  exit /b 1
)

rem 移除模組目錄並確認結果
if exist "%DST%" (
  rmdir /S /Q "%DST%"
  if exist "%DST%" (
    echo Failed to remove "%DST%". Try running as Administrator.
    pause
    exit /b 1
  ) else (
    echo Removed "%DST%"
    pause
    exit /b 0
  )
) else (
  echo Not found: "%DST%"
  pause
  exit /b 0
)
