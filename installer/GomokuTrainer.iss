; Inno Setup script for 五子棋训练器 (GomokuTrainer)
; 结构参考 C:\Users\wangt\data\iss\ble-tool.iss

#define MyAppName "五子棋训练器"
#define MyAppVersion "1.2.2"
#define MyAppPublisher "GomokuTrainer"
#define MyAppExeName "GomokuTrainer.exe"
#define MyAppSourceDir "C:\Users\wangt\Documents\Codex\2026-12-31\8\outputs\GomokuTrainer-win64"

[Setup]
; NOTE: The value of AppId uniquely identifies this application. Do not use the same AppId value in installers for other applications.
AppId={{B41C7E52-9A64-4F3B-8D2E-5C6A7B8D9E01}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\GomokuTrainer
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#MyAppExeName}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; 默认按当前用户安装（免 UAC），安装界面可选择“为所有用户安装”
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=C:\Users\wangt\Documents\Codex\2026-12-31\8\outputs\GomokuTrainer-setup
OutputBaseFilename=GomokuTrainer_Setup_{#MyAppVersion}
SetupIconFile=C:\Users\wangt\Documents\Codex\2026-12-31\8\outputs\GomokuTrainer\src\icons\app.ico
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: checkedonce

[Files]
; 主程序、Qt 运行时、内置引擎（AIEngine）、使用说明
Source: "{#MyAppSourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "GomokuTrainer.exe.old,*-log.txt"

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
