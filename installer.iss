; Opsional: installer Setup.exe dengan Inno Setup (https://jrsoftware.org/isdl.php)
; Jalankan build_release.bat dulu, lalu buka file ini di Inno Setup -> Build -> Compile.
[Setup]
AppName=PayrollPro
AppVersion=0.8.0
DefaultGroupName=PayrollPro
OutputDir=installer_out
OutputBaseFilename=PayrollPro_Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
; config/ ditulis di folder aplikasi saat pertama jalan, jadi pasang ke folder yang bisa ditulis pengguna
PrivilegesRequired=lowest
DefaultDirName={userappdata}\PayrollPro

[Files]
Source: "release_pack\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\PayrollPro"; Filename: "{app}\PayrollPro.exe"
Name: "{userdesktop}\PayrollPro"; Filename: "{app}\PayrollPro.exe"

[Run]
Filename: "{app}\PayrollPro.exe"; Description: "Jalankan PayrollPro"; Flags: nowait postinstall skipifsilent
