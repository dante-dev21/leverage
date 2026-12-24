# Compiles the editor build. Close the editor first.
$ue = & "$PSScriptRoot\Find-Engine.ps1"
$project = (Resolve-Path "$PSScriptRoot\..\Leverage.uproject").Path
& "$ue\Engine\Build\BatchFiles\Build.bat" LeverageEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReload
exit $LASTEXITCODE
