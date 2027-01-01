; MojiChan-<版>-Setup.exeを作ります。先にcmake/BundleGui.cmakeで一体版のフォルダーを作り、次のように実行します。
; ISCC /DVersion=1.1.0 /DSource=一体版のフォルダー /DOut=保存先 installer\MojiChan.iss
#if !defined(Version) || !defined(Source) || !defined(Out)
  #error Version、Source、Outを指定してください。
#endif

[Setup]
AppId={{DD544850-7C00-47E3-AF86-6E09D08B8E40}
AppName=MojiChan
AppVersion={#Version}
AppVerName=MojiChan {#Version}
AppPublisher=Maahes
AppPublisherURL=https://github.com/maahes-gh/MojiChan
AppUpdatesURL=https://github.com/maahes-gh/MojiChan/releases
UninstallDisplayName=MojiChan
UninstallDisplayIcon={app}\MojiChan.exe
SetupIconFile=..\GUI\MojiChan.ico
; 使っている人だけにインストールします。管理者の許可がいらず、設定と文章を同じフォルダーに保存できます。
PrivilegesRequired=lowest
DefaultDirName={autopf}\MojiChan
DisableProgramGroupPage=yes
MinVersion=10.0.17763
; 抽出用DLLはゲームの中で動きます。ゲームまで閉じないように、閉じる対象はMojiChanだけにします。
CloseApplications=yes
CloseApplicationsFilter=MojiChan.exe
WizardStyle=modern
Compression=lzma2/ultra64
LZMAUseSeparateProcess=yes
SolidCompression=yes
OutputDir={#Out}
OutputBaseFilename=MojiChan-{#Version}-Setup
VersionInfoVersion={#Version}

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"

[CustomMessages]
en.GameRunning=A game is still using MojiChan. Close the game, then run Setup again.
ja.GameRunning=ゲームがMojiChanのファイルを使っています。ゲームを終了してから、もう一度お試しください。

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"

[InstallDelete]
; 1.0.1までのzipにだけ入っていたファイルです。同じフォルダーに更新したときに片付けます。
Type: files; Name: "{app}\Qt5WinExtras.dll"
Type: files; Name: "{app}\imageformats\qico.dll"
Type: dirifempty; Name: "{app}\imageformats"
Type: files; Name: "{app}\runtime\x64\Qt5WinExtras.dll"
Type: files; Name: "{app}\runtime\x64\imageformats\qico.dll"
Type: dirifempty; Name: "{app}\runtime\x64\imageformats"

[Files]
; 同梱するファイルだけを置き換えます。History、設定、ゲームごとの記録には触れません。
Source: "{#Source}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{autoprograms}\MojiChan"; Filename: "{app}\MojiChan.exe"
Name: "{autodesktop}\MojiChan"; Filename: "{app}\MojiChan.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\MojiChan.exe"; Description: "{cm:LaunchProgram,MojiChan}"; Flags: nowait postinstall skipifsilent

[Code]
{ 抽出用DLLがゲームに読み込まれていると置き換えられません。途中で止まらないよう、始める前に調べます。 }
function InUse(Name: String): Boolean;
var
  Stream: TFileStream;
begin
  Result := False;
  Name := ExpandConstant('{app}\') + Name;
  if not FileExists(Name) then Exit;
  try
    Stream := TFileStream.Create(Name, fmOpenReadWrite or fmShareDenyNone);
    Stream.Free;
  except
    Result := True;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  if InUse('texthook.dll') or InUse('runtime\x64\texthook.dll') then
    Result := CustomMessage('GameRunning');
end;
