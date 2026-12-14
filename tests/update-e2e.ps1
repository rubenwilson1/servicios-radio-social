$ErrorActionPreference = 'Stop'
$setup = (Resolve-Path 'dist/ServiciosRadioSocial_Setup.exe').Path
$installed = Join-Path $env:LOCALAPPDATA 'Programs/ServiciosRadioSocial/ServiciosRadioSocial.exe'
$state = Join-Path $env:LOCALAPPDATA 'ServiciosRadioSocial'
# Previous script seeded these fixtures in-place. Snapshot them byte for byte.
$hashes = @{}
Get-ChildItem $state -Recurse -File | ForEach-Object { $hashes[$_.FullName] = (Get-FileHash $_.FullName).Hash }
if ($hashes.Count -lt 3) { throw 'Migration fixtures unavailable' }
$expected = (Get-FileHash $installed).Hash
# This isolated copy stands in for the previous app. It is not packaged or delivered.
Copy-Item 'build/srs_isolated_update_test.exe' -Destination $installed -Force
if ((Get-FileHash $installed).Hash -eq $expected) { throw 'Test harness not installed' }
$feed = Start-Process python -ArgumentList ('tests/update-feed.py "{0}"' -f $setup) -PassThru
try {
    $ready = $false
    for ($i = 0; $i -lt 20 -and -not $ready; $i++) {
        try {
            $endpoint = 'http://127.0.0.1:38543/repos/rubenwilson1/ServiciosRadioSocial-Updates/releases/latest'
            $ready = (Invoke-RestMethod $endpoint -TimeoutSec 1).tag_name -eq 'v0.2.1'
        } catch { Start-Sleep -Milliseconds 250 }
    }
    if (-not $ready) { throw 'No loopback update feed' }
    $app = Start-Process $installed -PassThru
    try {
        $shell = New-Object -ComObject WScript.Shell
        $activated = $false
        for ($i = 0; $i -lt 24 -and -not $activated; $i++) {
            Start-Sleep -Milliseconds 250
            $app.Refresh()
            if ($app.MainWindowHandle -ne 0) { $activated = $shell.AppActivate($app.Id) }
        }
        if (-not $activated) { throw 'Isolated test app window unavailable' }
        $shell.SendKeys('^%u')
        Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
        $root = [Windows.Automation.AutomationElement]::RootElement
        $condition = [Windows.Automation.AndCondition]::new(
            [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::ProcessIdProperty, $app.Id),
            [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::NameProperty, 'Actualización de Servicios de Radio Social'))
        $window = $null
        for ($i = 0; $i -lt 32 -and -not $window; $i++) {
            Start-Sleep -Milliseconds 250
            $window = $root.FindFirst([Windows.Automation.TreeScope]::Children, $condition)
        }
        if (-not $window) { throw 'Keyboard update check did not present confirmation' }
        $button = $window.FindFirst([Windows.Automation.TreeScope]::Descendants,
            [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::AutomationIdProperty, '6'))
        if (-not $button) { throw 'Accessible Yes button missing' }
        $button.SetFocus(); $shell.SendKeys(' ')
        if (-not $app.WaitForExit(20000)) { throw 'Updater did not download, verify and launch the test setup' }
        $done = $false
        for ($i = 0; $i -lt 45 -and -not $done; $i++) {
            Start-Sleep -Milliseconds 500
            try { $done = (Get-FileHash $installed -ErrorAction Stop).Hash -eq $expected } catch {}
        }
        if (-not $done) { throw 'Verified setup did not replace the test EXE in place' }
        if ((Get-ChildItem (Split-Path $installed) -Filter 'unins*.exe').Count -ne 1) { throw 'Parallel installations detected' }
        foreach ($f in $hashes.Keys) { if ((Get-FileHash $f).Hash -ne $hashes[$f]) { throw 'Profile or settings changed' } }
        Write-Output 'Keyboard update check -> local feed -> consent -> hash-verified setup -> in-place install; all dummy profiles and settings byte-identical.'
    } finally { if (-not $app.HasExited) { Stop-Process -Id $app.Id } }
} finally { if (-not $feed.HasExited) { Stop-Process -Id $feed.Id } }
