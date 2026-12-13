$ErrorActionPreference = 'Stop'
$setup = (Get-ChildItem 'dist' -Filter '*.exe' -File | Select-Object -First 1).FullName
$path = Join-Path $env:LOCALAPPDATA 'Programs\ServiciosRadioSocial'
$p = Start-Process $setup -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-' -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "Setup exit: $($p.ExitCode)" }
$exe = Join-Path $path 'ServiciosRadioSocial.exe'
if (-not (Test-Path $exe)) { throw 'Installed EXE missing' }
$probe = Join-Path $env:RUNNER_TEMP 'srs-smoke.txt'
$p = Start-Process $exe -ArgumentList "--smoke-result=`"$probe`"" -PassThru
try {
    $end = (Get-Date).AddSeconds(75)
    while (-not (Test-Path $probe) -and (Get-Date) -lt $end -and -not $p.HasExited) { Start-Sleep -Milliseconds 500 }
    if (-not (Test-Path $probe)) { throw 'No native UI startup result' }
    $value = (Get-Content $probe -ErrorAction Stop | Out-String).Trim()
    if ($value -ne 'ok-native-focus-and-profiles') { throw "Startup check: $value" }
    $p.Refresh()
    if ($p.HasExited -or $p.MainWindowHandle -eq 0) { throw 'Main window missing' }
    $screen = Join-Path $env:RUNNER_TEMP 'srs-window.png'
    Add-Type -AssemblyName System.Drawing, System.Windows.Forms
    $bounds = [System.Windows.Forms.SystemInformation]::VirtualScreen
    $bitmap = New-Object System.Drawing.Bitmap $bounds.Width, $bounds.Height
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.CopyFromScreen($bounds.Location, [System.Drawing.Point]::Empty, $bounds.Size)
    $bitmap.Save($screen, [System.Drawing.Imaging.ImageFormat]::Png)
    $graphics.Dispose(); $bitmap.Dispose()
    Write-Output 'Installed executable created a native main window. Focus dispatch, search without results and two independent drafts passed. No real account, network-provider or NVDA test was performed.'
    (Get-FileHash $setup).Hash
} finally {
    if (-not $p.HasExited) {
        $null = $p.CloseMainWindow()
        if (-not $p.WaitForExit(10000)) { Stop-Process -Id $p.Id }
    }
}
