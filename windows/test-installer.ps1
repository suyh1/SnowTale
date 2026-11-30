param([Parameter(Mandatory)][string]$Installer)
$ErrorActionPreference = 'Stop'
# This exercises real per-user installation and uninstallation on a clean CI profile.
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Use a disposable GitHub-hosted Windows runner for this test.' }
$appDir = Join-Path $env:RUNNER_TEMP '自选目录 SnowTale'
$app = Join-Path $appDir 'SnowTale.exe'
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'SnowTale.lnk'
$ini = Join-Path $appDir 'data\settings.ini'
$legacySettings = 'HKCU:\Software\SnowTale.Win64'
$uninstall = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{CE7E8D28-2D60-4F15-90D2-EE47B26E54C1}_is1'
$runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$approvalKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run'
$valueName = 'SnowTale.Win64'
$flags = @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART')

$installFlags = $flags + ('/DIR="{0}"' -f $appDir)

function Run-Checked([string]$file, [string[]]$arguments) {
    $p = Start-Process -FilePath $file -ArgumentList $arguments -PassThru -WindowStyle Hidden
    if (!$p.WaitForExit(90000)) { throw "Timed out running $file $arguments" }
    if ($p.ExitCode -ne 0) { throw "$file $arguments returned $($p.ExitCode)" }
}
function Check([bool]$condition,[string]$description) {
    if (!$condition) { throw $description }
    Write-Host $description
}
function Startup-Value([string]$key) {
    $registryKey = Get-Item -LiteralPath $key -ErrorAction SilentlyContinue
    if ($registryKey) { $registryKey.GetValue($valueName) }
}
Add-Type -Namespace SnowTaleTest -Name Native -MemberDefinition @'
    [System.Runtime.InteropServices.DllImport("user32.dll", CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
    public static extern System.IntPtr FindWindow(string className, string name);
    [System.Runtime.InteropServices.DllImport("user32.dll")]
    public static extern System.IntPtr GetDlgItem(System.IntPtr window, int id);
    [System.Runtime.InteropServices.DllImport("user32.dll")]
    public static extern bool IsWindowVisible(System.IntPtr window);
    [System.Runtime.InteropServices.DllImport("user32.dll")]
    public static extern int GetWindowLong(System.IntPtr window, int index);
    [System.Runtime.InteropServices.DllImport("user32.dll", CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
    public static extern System.IntPtr FindWindowEx(System.IntPtr parent, System.IntPtr after, string className, string name);
    [System.Runtime.InteropServices.DllImport("user32.dll", EntryPoint="SendMessageW")]
    public static extern System.IntPtr Send(System.IntPtr window, uint message, System.IntPtr wp, System.IntPtr lp);
'@
function Start-App([switch]$TestSettings) {
    $previous = $env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS
    try {
        if ($TestSettings) { $env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = '--remote-debugging-port=0' }
        $process = Start-Process -FilePath $app -PassThru -WindowStyle Hidden
    } finally {
        $env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = $previous
    }
    $until = [DateTime]::UtcNow.AddSeconds(15)
    do {
        if ($process.HasExited) { throw "SnowTale exited during startup: $($process.ExitCode)" }
        $window = [SnowTaleTest.Native]::FindWindow('SnowTale.Win64.Desktop', 'SnowTale')
        if ($window -ne [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 150
    } while ([DateTime]::UtcNow -lt $until)
    Check ($window -ne [IntPtr]::Zero) 'Desktop overlay created'
    $styles = [SnowTaleTest.Native]::GetWindowLong($window,-20)
    $required = 0x080800a8 # no activation, layered, click-through, tool window, topmost
    Check (($styles -band $required) -eq $required) 'Overlay has the expected desktop interaction styles'
    return $process
}
function Set-PowerSavingFromPanel {
    $native = [SnowTaleTest.Native]
    $desktop = $native::FindWindow('SnowTale.Win64.Desktop', 'SnowTale')
    # Deliver the same NIN_SELECT callback as a click on the tray icon.
    $null = $native::Send($desktop, 0x8001, 0, 0x10400)
    $panel = $native::FindWindow('SnowTale.SettingsPanel', 'SnowTale 设置')
    Check ($panel -ne [IntPtr]::Zero) 'Tray selection opens the settings window'
    $nav = $native::GetDlgItem($panel, 100)
    $portFile = Join-Path $appDir 'data\settings-browser\EBWebView\DevToolsActivePort'
    $until = [DateTime]::UtcNow.AddSeconds(18)
    while (!(Test-Path $portFile) -and !$native::IsWindowVisible($nav) -and [DateTime]::UtcNow -lt $until) {
        Start-Sleep -Milliseconds 100
    }
    if (Test-Path $portFile) {
        $port = Get-Content -LiteralPath $portFile -TotalCount 1
        & node (Join-Path $PSScriptRoot 'tools\test-settings.mjs') $port
        Check ($LASTEXITCODE -eq 0) 'Installed WebView settings respond to pointer gestures and update native settings'
        Check ([IO.File]::ReadAllText($ini).Contains('Battery=1')) 'Power saving persists in the installation folder'
        $null = $native::Send($panel, 0x10, 0, 0)
        return
    }
    Check ($native::IsWindowVisible($nav)) 'Native settings are visible when WebView2 is unavailable'
    $count = $native::Send($nav, 0x18B, 0, 0).ToInt32() # LB_GETCOUNT, general settings is the last page
    Check ($count -gt 0) 'Settings categories are available'
    $null = $native::Send($nav, 0x186, ($count - 1), 0) # LB_SETCURSEL
    $null = $native::Send($panel, 0x111, 0x10064, $nav) # LBN_SELCHANGE, navigationId
    $body = $native::FindWindowEx($panel, 0, 'Static', '')
    $toggle = $native::FindWindowEx($body, 0, 'Button', '省电模式')
    Check ($toggle -ne [IntPtr]::Zero) 'General settings exposes the power-saving checkbox'
    $null = $native::Send($toggle, 0xF5, 0, 0) # BM_CLICK
    Check ([IO.File]::ReadAllText($ini).Contains('Battery=1')) 'Changing a checkbox saves the preference'
    $null = $native::Send($panel, 0x10, 0, 0) # WM_CLOSE
}

function Remove-App {
    $uninstaller = Join-Path $appDir 'unins000.exe'
    Run-Checked $uninstaller $flags
    # The uninstaller can finish removing its original executable from a temporary copy.
    $until = [DateTime]::UtcNow.AddSeconds(20)
    while ((Test-Path $uninstaller) -and [DateTime]::UtcNow -lt $until) { Start-Sleep -Milliseconds 150 }
}

foreach ($path in @($appDir,$shortcut,$legacySettings,$uninstall)) {
    if (Test-Path $path) { throw "Unexpected pre-existing SnowTale installation: $path" }
}
if ((Startup-Value $runKey) -or (Startup-Value $approvalKey)) { throw 'Unexpected pre-existing startup registration' }
Run-Checked $Installer $installFlags
Check ((Test-Path $app) -and (Test-Path $shortcut) -and (Test-Path $uninstall)) 'Program, shortcut and uninstall registration installed'
Check ((Get-ItemPropertyValue $uninstall InstallLocation).TrimEnd('\') -eq $appDir) 'Installed in the selected folder'
Check ((Test-Path $ini) -and (Test-Path "$appDir\data\music\winter.mid") -and
       (Test-Path "$appDir\data\screensaver_bg.jpg") -and !(Test-Path "$appDir\assets")) 'Settings and bundled media are under data'
Check (!(Test-Path $legacySettings)) 'Fresh installation does not create a preferences registry key'
Check ($null -eq (Startup-Value $runKey)) 'Startup is opt-in'
$pe = [IO.File]::ReadAllBytes($app)
$peOffset = [BitConverter]::ToInt32($pe,0x3c)
Check ([BitConverter]::ToUInt16($pe,$peOffset+4) -eq 0x8664) 'Installed executable is x86-64'
Run-Checked $app @('--self-test')
$defaults = [IO.File]::ReadAllText($ini)
Check ($defaults.Contains('Battery=0')) 'Initialized preferences contain the defaults'
if (!(Test-Path $runKey)) { New-Item $runKey -Force | Out-Null }
if (!(Test-Path $approvalKey)) { New-Item $approvalKey -Force | Out-Null }
$command = '"{0}"' -f $app
Set-ItemProperty $runKey -Name $valueName -Type String -Value $command
Set-ItemProperty $approvalKey -Name $valueName -Type Binary -Value ([byte[]](2,0,0,0,0,0,0,0,0,0,0,0))
$process = Start-App -TestSettings
Set-PowerSavingFromPanel
$second = Start-Process $app -PassThru -WindowStyle Hidden
Check ($second.WaitForExit(5000) -and $second.ExitCode -eq 0 -and !$process.HasExited) 'A second launch reuses the existing instance'
Run-Checked $Installer $flags
Check ($process.WaitForExit(5000)) 'An in-place upgrade closes the running copy'
Check (([IO.File]::ReadAllText($ini).Contains('Battery=1')) -and ((Startup-Value $runKey) -eq $command)) 'An upgrade retains preferences and the startup opt-in'
$process = Start-App
Remove-App
Check ($process.WaitForExit(5000)) 'Uninstall closes the running copy'
foreach ($path in @($appDir,$shortcut,$legacySettings,$uninstall)) { Check (!(Test-Path $path)) "Removed $path" }
Check (($null -eq (Startup-Value $runKey)) -and ($null -eq (Startup-Value $approvalKey))) 'Startup registration and approval state removed'

# Recreate the legacy on-disk layout and registry values from before 1.3.
$legacyAssets = Join-Path $appDir 'assets'
New-Item -Path $legacyAssets -ItemType Directory -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '..\assets\screensaver_bg.jpg') -Destination $legacyAssets
New-Item -Path $uninstall -Force | Out-Null
Set-ItemProperty $uninstall -Name InstallLocation -Value $appDir
Set-ItemProperty $uninstall -Name DisplayVersion -Value '1.2.1'
New-Item -Path $legacySettings -Force | Out-Null
Set-ItemProperty $legacySettings -Name Battery -Type DWord -Value 1
Set-ItemProperty $legacySettings -Name Flakes -Type DWord -Value 600
Set-ItemProperty $legacySettings -Name Wind -Type DWord -Value (-100)
Set-ItemProperty $legacySettings -Name Buddy2 -Type DWord -Value 3
Set-ItemProperty $legacySettings -Name StartupTouched -Type DWord -Value 1
Run-Checked $Installer $installFlags
$migrated = Get-Content -LiteralPath $ini
foreach ($entry in 'Battery=1','Flakes=600','Wind=-100','Buddy2=3','StartupTouched=1','Theme=0') {
    Check ($migrated -contains $entry) "Migrated $entry"
}
Check (!(Test-Path $legacySettings) -and !(Test-Path $legacyAssets)) 'Legacy settings and packaged media migrated'
$personalFile = Join-Path $appDir 'data\personal.txt'
Set-Content -LiteralPath $personalFile -Value 'keep me'
Set-ItemProperty $runKey -Name $valueName -Value 'another-program.exe'
Remove-App
Check ((Get-Content -LiteralPath $personalFile -Raw).Trim() -eq 'keep me') 'An unrelated user file survives uninstall'
Check ((Startup-Value $runKey) -eq 'another-program.exe') 'A foreign startup command survives uninstall'
Remove-ItemProperty -LiteralPath $runKey -Name $valueName
Check (!(Test-Path $app)) 'The program is removed even when the user keeps files in its folder'

Set-Content -LiteralPath $ini -Value 'pre-existing document'
$blocked = Start-Process $Installer -ArgumentList $installFlags -PassThru -WindowStyle Hidden
Check ($blocked.WaitForExit(60000) -and $blocked.ExitCode -ne 0) 'A fresh install declines to overwrite a pre-existing file'
Check ((Get-Content -LiteralPath $ini -Raw).Trim() -eq 'pre-existing document') 'The pre-existing file is intact'
