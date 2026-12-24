# Runs the automated tests without opening a window. Example: Test.ps1 -Filter Leverage.Physics
param([string]$Filter = 'Leverage')
$ue = & "$PSScriptRoot\Find-Engine.ps1"
$root = (Resolve-Path "$PSScriptRoot\..").Path
$report = Join-Path $root "Saved\TestReports\$Filter"
if (Test-Path "$report\index.json") { Remove-Item "$report\index.json" }
& "$ue\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\Leverage.uproject" "-ExecCmds=Automation RunTests $Filter;Quit" `
    "-ReportExportPath=$report" "-abslog=$report\test.log" "-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False" -unattended -nullrhi -nosplash -nosound -nop4 | Out-Null
if (-not (Test-Path "$report\index.json")) { Write-Host "No report was written. See $report\test.log"; exit 1 }
$result = [IO.File]::ReadAllText("$report\index.json") | ConvertFrom-Json
foreach ($test in $result.tests) {
    Write-Host ('{0,-8} {1}' -f $test.state, $test.fullTestPath)
    foreach ($entry in $test.entries) { Write-Host ('         {0}: {1}' -f $entry.event.type, $entry.event.message) }
}
$passed = $result.succeeded + $result.succeededWithWarnings
Write-Host "$passed passed, $($result.failed) failed"
if ($result.failed -gt 0 -or $passed -eq 0) { exit 1 }
exit 0
