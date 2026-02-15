setup CL

"$vs = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vs -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$bat = Join-Path $vsPath "Common7\Tools\VsDevCmd.bat"

cmd /c "`"$bat`" -arch=x64 && set" | ForEach-Object {
  if ($_ -match "^(.*?)=(.*)$") { Set-Item -Path "Env:$($matches[1])" -Value $matches[2] }
}

cl
"

compile:
 cl /EHsc /std:c++17 /O2 main3.cpp /link user32.lib
