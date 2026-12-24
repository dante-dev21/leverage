# Returns the folder of the engine version named in Leverage.uproject. Set LEVERAGE_UE to override.
$ErrorActionPreference = 'Stop'
if ($env:LEVERAGE_UE) { return $env:LEVERAGE_UE }
$wanted = ([IO.File]::ReadAllText((Resolve-Path "$PSScriptRoot\..\Leverage.uproject").Path) | ConvertFrom-Json).EngineAssociation

$candidates = @()
$builds = Get-Item 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
if ($builds) { $candidates += $builds.Property | ForEach-Object { $builds.GetValue($_) } }
$installed = Get-ItemProperty "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$wanted" -ErrorAction SilentlyContinue
if ($installed) { $candidates += $installed.InstalledDirectory }
$manifests = Join-Path $env:ProgramData 'Epic\EpicGamesLauncher\Data\Manifests'
if (Test-Path $manifests) {
    $candidates += [IO.Directory]::GetFiles($manifests, '*.item') | ForEach-Object { ([IO.File]::ReadAllText($_) | ConvertFrom-Json).InstallLocation }
}

foreach ($path in $candidates | Where-Object { $_ }) {
    $file = Join-Path $path 'Engine\Build\Build.version'
    if (Test-Path -LiteralPath $file) {
        $version = [IO.File]::ReadAllText($file) | ConvertFrom-Json
        if ("$($version.MajorVersion).$($version.MinorVersion)" -eq $wanted) { return $path.Replace('/', '\') }
    }
}
throw "UE $wanted not found. Install it from the Epic launcher, or set LEVERAGE_UE to its folder."
