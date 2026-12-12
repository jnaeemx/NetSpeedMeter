# Throwaway probe (branch "probe-taskbar"): how the taskbar reports the tray area on this Windows.
param([string] $Exe, [string] $Setup, [string] $Out = 'screenshots')
$ErrorActionPreference = 'Continue'
New-Item -ItemType Directory -Force -Path $Out | Out-Null
function Note([string] $msg) { [Console]::WriteLine("::notice title=Probe::$msg") }
Add-Type -AssemblyName System.Windows.Forms, System.Drawing, UIAutomationClient, UIAutomationTypes
Add-Type @"
using System; using System.Runtime.InteropServices; using System.Text; using System.Collections.Generic;
public static class W {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder sb, int n);
    delegate bool EP(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr p, EP f, IntPtr l);
    public static string R(IntPtr h) { RECT r; GetWindowRect(h, out r); return r.L + "," + r.T + "-" + r.R + "," + r.B; }
    public static string Children(IntPtr p) {
        var sb = new StringBuilder();
        EnumChildWindows(p, (h, l) => { var c = new StringBuilder(64); GetClassName(h, c, 64);
            sb.Append(c + (IsWindowVisible(h) ? "" : "(hidden)") + "[" + R(h) + "] "); return true; }, IntPtr.Zero);
        return sb.ToString();
    }
}
"@
$tb = [W]::FindWindow('Shell_TrayWnd', $null)
$tn = [W]::FindWindowEx($tb, [IntPtr]::Zero, 'TrayNotifyWnd', $null)
function Uia([string] $tag) {
    $root = [System.Windows.Automation.AutomationElement]::FromHandle($tb)
    $all = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
    $parts = @()
    foreach ($e in $all) {
        $c = $e.Current; $b = $c.BoundingRectangle
        $rect = if ($b.IsEmpty -or [double]::IsInfinity($b.X)) { 'off' } else { '{0},{1}-{2},{3}' -f [int]$b.Left, [int]$b.Top, [int]$b.Right, [int]$b.Bottom }
        $name = if ($c.Name) { $c.Name.Substring(0, [math]::Min(14, $c.Name.Length)) } else { '' }
        $parts += "$($c.ClassName)|$($c.ControlType.ProgrammaticName -replace 'ControlType\.','')|$($c.AutomationId)|$name|$rect"
    }
    $text = "$tag TrayNotifyWnd=$([W]::R($tn)) n=$($parts.Count): " + ($parts -join '; ')
    for ($i = 0; $i -lt $text.Length; $i += 3500) { Note $text.Substring($i, [math]::Min(3500, $text.Length - $i)) }
}
Note ("Windows {0}; taskbar {1}; children: {2}" -f [Environment]::OSVersion.Version, [W]::R($tb), [W]::Children($tb))
Uia 'BEFORE'

# three apps with tray icons, and three windows with taskbar buttons
$icons = @()
for ($i = 0; $i -lt 3; $i++) {
    $n = New-Object System.Windows.Forms.NotifyIcon
    $n.Icon = [System.Drawing.SystemIcons]::Information; $n.Text = "probe $i"; $n.Visible = $true
    $icons += $n
}
for ($i = 0; $i -lt 3; $i++) { Start-Process notepad }
for ($k = 0; $k -lt 20; $k++) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 100 }
$promoted = @(Get-ChildItem 'HKCU:\Control Panel\NotifyIconSettings' -ErrorAction SilentlyContinue | ForEach-Object { (Get-ItemProperty $_.PSPath).IsPromoted })
Note "NotifyIconSettings IsPromoted: $($promoted -join ',')"
Uia 'WITH3ICONS'

# promote them (as Settings > Personalization > Taskbar > Other system tray icons does) and re-add
Get-ChildItem 'HKCU:\Control Panel\NotifyIconSettings' -ErrorAction SilentlyContinue | ForEach-Object { Set-ItemProperty $_.PSPath -Name IsPromoted -Value 1 -Type DWord }
foreach ($n in $icons) { $n.Visible = $false }
for ($k = 0; $k -lt 5; $k++) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 100 }
foreach ($n in $icons) { $n.Visible = $true }
for ($k = 0; $k -lt 20; $k++) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 100 }
Uia 'PROMOTED'
foreach ($n in $icons) { $n.Visible = $false; $n.Dispose() }
Get-Process notepad -ErrorAction SilentlyContinue | Stop-Process -Force
Write-Output 'probe done'
