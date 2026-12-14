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
$feedLog = Join-Path $env:RUNNER_TEMP "srs-update-feed.log"
$feed = Start-Process python -RedirectStandardError $feedLog -ArgumentList ('tests/update-feed.py "{0}"' -f $setup) -PassThru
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
        Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class UpdateKeys {
    [DllImport("user32.dll")] static extern void keybd_event(byte key, byte scan, uint flags, UIntPtr extra);
    public static void Key(byte key, bool up = false) { keybd_event(key, 0, up ? 2u : 0u, UIntPtr.Zero); }
    public static bool HasNativeButton(IntPtr dialog, string expected) {
        IntPtr h = IntPtr.Zero;
        while ((h = FindWindowEx(dialog, h, "Button", null)) != IntPtr.Zero) {
            var title = new System.Text.StringBuilder(250);
            GetWindowText(h, title, title.Capacity);
            if (title.ToString().Replace("&", "") == expected) return true;
        }
        return false;
    }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string cls, string title);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr hwnd, System.Text.StringBuilder text, int max);
}
"@
        Start-Sleep -Milliseconds 250
        [UpdateKeys]::Key(17); [UpdateKeys]::Key(18); [UpdateKeys]::Key(85)
        [UpdateKeys]::Key(85, $true); [UpdateKeys]::Key(18, $true); [UpdateKeys]::Key(17, $true)
        Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
        $root = [Windows.Automation.AutomationElement]::RootElement
        $condition = [Windows.Automation.AndCondition]::new(
            [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::ProcessIdProperty, $app.Id),
            [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::NameProperty, 'Actualización de Servicios de Radio Social'))
        $anchor = [Windows.Automation.AutomationElement]::FromHandle($app.MainWindowHandle)
        $window = $null
        for ($i = 0; $i -lt 32 -and -not $window; $i++) {
            Start-Sleep -Milliseconds 250
            $window = $root.FindFirst([Windows.Automation.TreeScope]::Children, $condition)
            if (-not $window) { $window = $anchor.FindFirst([Windows.Automation.TreeScope]::Descendants, $condition) }
        }
        if (-not $window) {
            $other = $root.FindAll([Windows.Automation.TreeScope]::Children, [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::ProcessIdProperty, $app.Id))
            foreach ($w in $other) { Write-Output ('App window: ' + $w.Current.Name) }
            if (Test-Path $feedLog) { Get-Content $feedLog }
            throw 'Keyboard update check did not present confirmation'
        }
        $hwnd = [IntPtr]$window.Current.NativeWindowHandle
        if (-not [UpdateKeys]::HasNativeButton($hwnd, 'Instalar actualización')) { throw 'Named native Install update button missing' }
        if (-not [UpdateKeys]::HasNativeButton($hwnd, 'Ahora no')) { throw 'Named native Cancel button missing' }
        # Use the actual mnemonic, not a fixed automation ID or a mouse click.
        [UpdateKeys]::Key(18); [UpdateKeys]::Key(73); [UpdateKeys]::Key(73, $true); [UpdateKeys]::Key(18, $true)
        if (-not $app.WaitForExit(20000)) {
            if (Test-Path $feedLog) { Get-Content $feedLog }
            throw 'Updater did not download, verify and launch the test setup after Alt+I'
        }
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
