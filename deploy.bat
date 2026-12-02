@echo off
REM Paket rilis PayrollPro (Qt MinGW). Jalankan dari "Qt 6.x.x (MinGW 64-bit)" command prompt.
REM Pemakaian: deploy.bat C:\jalur\ke\build-Release\PayrollPro.exe
if "%~1"=="" (echo Pemakaian: deploy.bat ^<jalur PayrollPro.exe hasil build Release^> & exit /b 1)
set EXE=%~1
set OUT=%~dp0release_pack
if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"
copy "%EXE%" "%OUT%\PayrollPro.exe" >nul
windeployqt --release --no-translations "%OUT%\PayrollPro.exe"
xcopy /e /i /y "%~dp0config" "%OUT%\config" >nul
xcopy /e /i /y "%~dp0resources" "%OUT%\resources" >nul
xcopy /e /i /y "%~dp0database" "%OUT%\database" >nul
if not exist "%OUT%\sqldrivers\qsqlodbc.dll" echo PERINGATAN: sqldrivers\qsqlodbc.dll tidak ada. Salin dari folder plugins Qt.
echo Selesai. Paket ada di %OUT%
