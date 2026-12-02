@echo off
setlocal
REM ============================================================
REM  PayrollPro - satu klik: build Release -> paket desktop (.exe) -> ZIP
REM  Jalankan dari start menu: "Qt 6.10.x (MinGW 64-bit)"  (command prompt)
REM  Pemakaian:  build_release.bat
REM ============================================================
cd /d "%~dp0"

REM --- Cari CMake (bawaan Qt Creator) bila belum ada di PATH ---
where cmake >nul 2>&1
if errorlevel 1 (
  for /d %%D in ("C:\Qt\Tools\CMake_64\bin") do set "PATH=%%~D;%PATH%"
)
where cmake >nul 2>&1 || (echo [GAGAL] cmake tidak ditemukan. Pasang CMake atau tambahkan C:\Qt\Tools\CMake_64\bin ke PATH. & exit /b 1)
where g++ >nul 2>&1 || (echo [GAGAL] g++ tidak ditemukan. Buka lewat prompt "Qt 6.10.x ^(MinGW 64-bit^)". & exit /b 1)
where mingw32-make >nul 2>&1 || (echo [GAGAL] mingw32-make tidak ditemukan. Buka lewat prompt "Qt 6.10.x ^(MinGW 64-bit^)". & exit /b 1)

REM --- Lokasi Qt dari qmake ---
for /f "delims=" %%Q in ('qmake -query QT_INSTALL_PREFIX') do set "QT_PREFIX=%%Q"
if "%QT_PREFIX%"=="" (echo [GAGAL] qmake tidak ditemukan. & exit /b 1)
echo Qt: %QT_PREFIX%

REM --- Build Release ---
cmake -S . -B build-release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_PREFIX%" || exit /b 1
cmake --build build-release --target PayrollPro -j || exit /b 1

REM --- Kumpulkan DLL Qt + config + resources + database ---
call "%~dp0deploy.bat" "%~dp0build-release\PayrollPro.exe" || exit /b 1

REM --- ZIP siap bagikan (tinggal ekstrak lalu klik PayrollPro.exe) ---
if exist "%~dp0PayrollPro_Portable.zip" del "%~dp0PayrollPro_Portable.zip"
powershell -NoProfile -Command "Compress-Archive -Path '%~dp0release_pack\*' -DestinationPath '%~dp0PayrollPro_Portable.zip'"
echo.
echo ===== SELESAI =====
echo Folder siap pakai : %~dp0release_pack\PayrollPro.exe
echo ZIP untuk dibagikan: %~dp0PayrollPro_Portable.zip
endlocal
