param([switch]$Vr)
$ErrorActionPreference = 'Stop'
if (Get-Process RobloxPlayerBeta -ErrorAction SilentlyContinue) {
    throw 'Feche o Roblox antes de trocar de modo.'
}
$file = Join-Path $env:LOCALAPPDATA 'Roblox\GlobalBasicSettings_13.xml'
if (Test-Path -LiteralPath $file) {
    $settings = [IO.File]::ReadAllText($file)
    $value = if ($Vr) { 'true' } else { 'false' }
    $updated = [regex]::Replace($settings, '(<bool name="VREnabled">)(true|false)(</bool>)', ('${1}' + $value + '${3}'))
    if ($updated -ne $settings) {
        Copy-Item -LiteralPath $file -Destination "$file.jobmouse.bak" -Force
        [IO.File]::WriteAllText($file, $updated)
    }
}
