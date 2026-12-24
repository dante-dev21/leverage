# Opens the project in the Unreal editor.
$ue = & "$PSScriptRoot\Find-Engine.ps1"
Start-Process "$ue\Engine\Binaries\Win64\UnrealEditor.exe" "`"$((Resolve-Path "$PSScriptRoot\..\Leverage.uproject").Path)`""
