param([Parameter(Mandatory)][string]$Installer)
$ErrorActionPreference = 'Stop'
# This exercises real per-user installation and uninstallation on a clean CI profile.
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Use a disposable GitHub-hosted Windows runner for this test.' }
$appDir = Join-Path $env:LOCALAPPDATA 'Programs\SnowTale'
$app = Join-Path $appDir 'SnowTale.exe'
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'SnowTale.lnk'
$settings = 'HKCU:\Software\SnowTale.Win64'
$uninstall = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{CE7E8D28-2D60-4F15-90D2-EE47B26E54C1}_is1'
$runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$approvalKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run'
$valueName = 'SnowTale.Win64'
$flags = @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART')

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
    public static extern int GetWindowLong(System.IntPtr window, int index);
'@
function Start-App {
    $process = Start-Process -FilePath $app -PassThru -WindowStyle Hidden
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
function Remove-App {
    $uninstaller = Join-Path $appDir 'unins000.exe'
    Run-Checked $uninstaller $flags
    # The uninstaller can finish removing its original executable from a temporary copy.
    $until = [DateTime]::UtcNow.AddSeconds(20)
    while ((Test-Path $uninstaller) -and [DateTime]::UtcNow -lt $until) { Start-Sleep -Milliseconds 150 }
}

foreach ($path in @($appDir,$shortcut,$settings,$uninstall)) {
    if (Test-Path $path) { throw "Unexpected pre-existing SnowTale installation: $path" }
}
if ((Startup-Value $runKey) -or (Startup-Value $approvalKey)) { throw 'Unexpected pre-existing startup registration' }
Run-Checked $Installer $flags
Check ((Test-Path $app) -and (Test-Path $shortcut) -and (Test-Path $uninstall)) 'Program, shortcut and uninstall registration installed'
Check ($null -eq (Startup-Value $runKey)) 'Startup is opt-in'
$pe = [IO.File]::ReadAllBytes($app)
$peOffset = [BitConverter]::ToInt32($pe,0x3c)
Check ([BitConverter]::ToUInt16($pe,$peOffset+4) -eq 0x8664) 'Installed executable is x86-64'
Run-Checked $app @('--self-test')
Set-ItemProperty $settings -Name Battery -Type DWord -Value 1
if (!(Test-Path $runKey)) { New-Item $runKey -Force | Out-Null }
if (!(Test-Path $approvalKey)) { New-Item $approvalKey -Force | Out-Null }
$command = '"{0}"' -f $app
Set-ItemProperty $runKey -Name $valueName -Type String -Value $command
Set-ItemProperty $approvalKey -Name $valueName -Type Binary -Value ([byte[]](2,0,0,0,0,0,0,0,0,0,0,0))
$process = Start-App
$second = Start-Process $app -PassThru -WindowStyle Hidden
Check ($second.WaitForExit(5000) -and $second.ExitCode -eq 0 -and !$process.HasExited) 'A second launch reuses the existing instance'
Run-Checked $Installer $flags
Check ($process.WaitForExit(5000)) 'An in-place upgrade closes the running copy'
Check (((Get-ItemPropertyValue $settings Battery) -eq 1) -and ((Startup-Value $runKey) -eq $command)) 'An upgrade retains preferences and the startup opt-in'
$process = Start-App
Remove-App
Check ($process.WaitForExit(5000)) 'Uninstall closes the running copy'
foreach ($path in @($appDir,$shortcut,$settings,$uninstall)) { Check (!(Test-Path $path)) "Removed $path" }
Check (($null -eq (Startup-Value $runKey)) -and ($null -eq (Startup-Value $approvalKey))) 'Startup registration and approval state removed'

Run-Checked $Installer $flags
$personalFile = Join-Path $appDir 'personal.txt'
Set-Content -LiteralPath $personalFile -Value 'keep me'
Set-ItemProperty $runKey -Name $valueName -Value 'another-program.exe'
Remove-App
Check ((Get-Content -LiteralPath $personalFile -Raw).Trim() -eq 'keep me') 'An unrelated user file survives uninstall'
Check ((Startup-Value $runKey) -eq 'another-program.exe') 'A foreign startup command survives uninstall'
Check (!(Test-Path $app)) 'The program is removed even when the user keeps files in its folder'

$existingReadme = Join-Path $appDir 'README.md'
Set-Content -LiteralPath $existingReadme -Value 'pre-existing document'
$blocked = Start-Process $Installer -ArgumentList $flags -PassThru -WindowStyle Hidden
Check ($blocked.WaitForExit(60000) -and $blocked.ExitCode -ne 0) 'A fresh install declines to overwrite a pre-existing file'
Check ((Get-Content -LiteralPath $existingReadme -Raw).Trim() -eq 'pre-existing document') 'The pre-existing file is intact'
