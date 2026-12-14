$ErrorActionPreference = 'Stop'
# The fixture uses the original 0.1.0 app ID and setup layout with the CI binary and without Edge prerequisites.
$prior = Join-Path $env:RUNNER_TEMP 'srs-base-migration-test.exe'
$setup = (Resolve-Path 'dist/ServiciosRadioSocial_Setup.exe').Path
$install = Join-Path $env:LOCALAPPDATA 'Programs/ServiciosRadioSocial'
$data = Join-Path $env:LOCALAPPDATA 'ServiciosRadioSocial'
function Install($exe) {
    $p = Start-Process $exe -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-' -Wait -PassThru
    if ($p.ExitCode) { throw "Setup exit: $($p.ExitCode)" }
}
Install $prior
$app = Join-Path $install 'ServiciosRadioSocial.exe'
if (-not (Test-Path $app)) { throw 'Missing 0.1.0 setup installation' }
$primary = Join-Path $data 'Perfiles/WhatsApp-0'
$radio = Join-Path $data 'Perfiles/WhatsApp-1'
New-Item -ItemType Directory -Force $primary,$radio | Out-Null
$fixtures = @{
    (Join-Path $data 'perfiles.ini') = "Cuenta1=Radio`nSeleccionado=1"
    (Join-Path $primary 'session-test.txt') = 'dummy-profile-zero'
    (Join-Path $radio 'session-test.txt') = 'dummy-profile-one'
}
foreach ($path in $fixtures.Keys) { Set-Content -LiteralPath $path -Value $fixtures[$path] }
Install $setup
if (-not (Test-Path $app) -or ((Get-FileHash $app).Hash -ne (Get-FileHash 'build/ServiciosRadioSocial.exe').Hash)) { throw 'Update not installed in place' }
if ((Get-ChildItem $install -Filter 'unins*.exe').Count -ne 1) { throw 'Update created a parallel installation entry' }
foreach ($path in $fixtures.Keys) { if ((Get-Content -LiteralPath $path -Raw).TrimEnd() -ne $fixtures[$path]) { throw 'Profile data changed during install' } }
Write-Output 'Original 0.1.0 setup layout -> 0.2.1 setup: one installation entry and both dummy profile trees intact.'
