[CmdletBinding(SupportsShouldProcess)]
param(
    [ValidateSet('Install','Color','Remove')] [string] $Action = 'Install',
    [ValidatePattern('^#[0-9a-fA-F]{6}$')] [string] $Color,
    [switch] $EnableImages
)
$ErrorActionPreference = 'Stop'
if (![Environment]::Is64BitProcess) { throw 'Use 64-bit PowerShell.' }
$root = Join-Path ([Environment]::GetFolderPath('ProgramFiles')) 'EXL-Norwin Banner'
$exe = Join-Path $root 'Banner.exe'
$run = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run'
$name = 'EXL-Norwin Banner'
$shortcut = Join-Path ([Environment]::GetFolderPath("CommonPrograms")) "Banner Settings.lnk"
$taskName = 'EXL-Norwin Banner Images'
if ($Action -eq 'Color' -and !$Color) { throw 'Specify -Color "#RRGGBB".' }
if ($Action -eq 'Install' -and !(Test-Path -LiteralPath "$PSScriptRoot\Banner.exe")) {
    throw 'Run Setup.ps1 from the extracted release package.'
}
if (!$PSCmdlet.ShouldProcess($root, $Action)) { return }
$principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'Open an elevated PowerShell session.'
}
if ($Action -ne 'Install' -and !(Test-Path -LiteralPath $exe)) { throw 'Banner is not installed.' }
if ($Action -eq 'Remove') {
    if (Get-ScheduledTask -TaskName $taskName -TaskPath '\' -ErrorAction SilentlyContinue) {
        Stop-ScheduledTask -TaskName $taskName -TaskPath '\'
        Unregister-ScheduledTask -TaskName $taskName -TaskPath '\' -Confirm:$false
    }
    if (Test-Path -LiteralPath $shortcut) { Remove-Item -LiteralPath $shortcut }
    Remove-ItemProperty -Path $run -Name $name -ErrorAction SilentlyContinue
    foreach ($file in 'Banner.exe','Banner.png','Banner.tmp','color.txt') {
        $item = Join-Path $root $file
        if (Test-Path -LiteralPath $item) { Remove-Item -LiteralPath $item }
    }
    return
}
if ($Action -eq 'Install') {
    if (Test-Path -LiteralPath $root) {
        if ((Get-Item -LiteralPath $root).Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'Unexpected installation directory link.'
        }
    } else { New-Item -ItemType Directory -Path $root | Out-Null }
    Copy-Item -LiteralPath "$PSScriptRoot\Banner.exe" -Destination $exe -Force
    $link = (New-Object -ComObject WScript.Shell).CreateShortcut($shortcut)
    $link.TargetPath = $exe
    $link.Arguments = '--settings'
    $link.WorkingDirectory = $root
    $link.Description = 'Change the computer banner color as administrator'
    $link.Save()
    New-ItemProperty -Path $run -Name $name -Value ('"' + $exe + '"') -PropertyType String -Force | Out-Null
}
if ($Color) { Set-Content -LiteralPath "$root\color.txt" -Encoding Ascii -Value $Color }
if ($EnableImages -and $Action -eq 'Install') {
    $job = New-ScheduledTaskAction -Execute $exe -Argument '--watch' -WorkingDirectory $root
    $trigger = New-ScheduledTaskTrigger -AtStartup
    $options = New-ScheduledTaskSettingsSet -ExecutionTimeLimit ([TimeSpan]::Zero) -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -RestartCount 3 -RestartInterval (New-TimeSpan -Minutes 1)
    Register-ScheduledTask -TaskName $taskName -Action $job -Trigger $trigger -Settings $options -User SYSTEM -Force | Out-Null
    Start-ScheduledTask -TaskName $taskName
    Write-Output "Configure your device policy separately to use $root\Banner.png"
}
