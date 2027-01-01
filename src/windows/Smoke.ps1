param([Parameter(Mandatory)] [string] $Executable)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class BannerWindowTest {
  [StructLayout(LayoutKind.Sequential)] public struct Rect { public int left, top, right, bottom; }
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr window, out Rect rect);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls,string title);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr window,out uint id);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window,uint msg,IntPtr w,IntPtr l);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr window);
}
"@
$p = Start-Process $Executable -PassThru -WindowStyle Hidden
try {
    Start-Sleep -Seconds 3
    if ($p.HasExited) { throw "Banner exited with code $($p.ExitCode)" }
    $handle = [BannerWindowTest]::FindWindow('EXLNorwinBanner','System Information Banner')
    [uint32]$owner = 0
    [void][BannerWindowTest]::GetWindowThreadProcessId($handle,[ref]$owner)
    if ($owner -ne $p.Id) { throw 'Desktop window missing' }
    if (![BannerWindowTest]::IsWindowVisible($handle)) { throw 'Window hidden' }
    $rect = New-Object 'BannerWindowTest+Rect'
    if (![BannerWindowTest]::GetClientRect($handle,[ref]$rect)) { throw 'Cannot measure banner' }
    $height = $rect.bottom - $rect.top
    "Banner client height is $height pixels"
    if ($height -ne 18) { throw 'Unexpected desktop height' }
    [void][BannerWindowTest]::PostMessage($handle,16,0,0)
    if (!$p.WaitForExit(4000) -or $p.ExitCode) { throw 'Desktop app failed to exit normally' }
    'Desktop window opened and closed'
} finally {
    if (!$p.HasExited) { $p.Kill() }
}
