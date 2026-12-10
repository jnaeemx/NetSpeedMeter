# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sk Md Jannatul Naeem
#
# Starts Net Speed Meter on a real Windows PC (GitHub's Windows runner) and checks
# the widget, the data usage counter and the Data usage window. Results appear as
# notes on the workflow run, and the screenshots as a downloadable artifact.
# Used by .github/workflows/windows-check.yml.

param(
    [Parameter(Mandatory = $true)] [string] $Exe,
    [string] $Out = 'screenshots'
)

$ErrorActionPreference = 'Stop'
trap {
    Write-Output "::error title=Windows check::$($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"
    exit 1
}
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Exe = (Resolve-Path $Exe).Path
$Out = (Resolve-Path $Out).Path
$script:failed = 0
function Note([string] $msg) { Write-Output "::notice title=Windows check::$msg" }
function Fail([string] $msg) { Write-Output "::error title=Windows check::$msg"; $script:failed++ }

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class Win {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindow(string cls, string title);
    // PowerShell turns $null into "" for string arguments, so the "any title" call is made here.
    public static IntPtr Find(string cls) { return FindWindow(cls, null); }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    public static Bitmap Capture(IntPtr h) {
        RECT r; GetWindowRect(h, out r);
        var bmp = new Bitmap(Math.Max(1, r.Right - r.Left), Math.Max(1, r.Bottom - r.Top), PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(bmp)) {
            IntPtr dc = g.GetHdc();
            PrintWindow(h, dc, 2 /* PW_RENDERFULLCONTENT */);
            g.ReleaseHdc(dc);
        }
        return bmp;
    }
    public static int CountColor(Bitmap b, int r, int g, int bl, int tol) {
        int n = 0;
        for (int y = 0; y < b.Height; y++)
            for (int x = 0; x < b.Width; x++) {
                Color c = b.GetPixel(x, y);
                if (Math.Abs(c.R - r) <= tol && Math.Abs(c.G - g) <= tol && Math.Abs(c.B - bl) <= tol) n++;
            }
        return n;
    }
}
"@

$key = 'HKCU:\Software\NetSpeedMeter'
function Set-Settings([hashtable] $values) {
    if (-not (Test-Path $key)) { New-Item -Path $key | Out-Null }   # -Force would wipe the other values
    foreach ($name in $values.Keys) {
        New-ItemProperty -Path $key -Name $name -Value $values[$name] -PropertyType DWord -Force | Out-Null
    }
}

function Get-Rect([IntPtr] $h, [switch] $Client) {
    $r = New-Object Win+RECT
    if ($Client) { [Win]::GetClientRect($h, [ref] $r) | Out-Null } else { [Win]::GetWindowRect($h, [ref] $r) | Out-Null }
    return $r
}

function Start-App {
    $p = Start-Process -FilePath $Exe -PassThru
    Start-Sleep -Seconds 3
    return $p
}

function Stop-App($p) {
    $w = [Win]::Find('NetSpeedMeterWidget')
    if ($w -ne [IntPtr]::Zero) { [Win]::PostMessage($w, 0x0010 <# WM_CLOSE #>, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null }
    if (-not $p.WaitForExit(15000)) { Fail 'The app did not close within 15 seconds.'; $p.Kill() }
}

# Opens the Data usage window the way a double-click on the widget does, then checks and captures it.
function Check-UsageWindow([IntPtr] $widget, [string] $name, [int[]] $barColor) {
    [Win]::PostMessage($widget, 0x0203 <# WM_LBUTTONDBLCLK #>, [IntPtr] 1, [IntPtr] ((10 -shl 16) -bor 10)) | Out-Null
    Start-Sleep -Seconds 2
    $u = [Win]::Find('NetSpeedMeterUsage')
    if ($u -eq [IntPtr]::Zero -or -not [Win]::IsWindowVisible($u)) { Fail "$name - the Data usage window did not open."; return }
    $c = Get-Rect $u -Client
    Note "$name - Data usage window: $($c.Right) x $($c.Bottom) px (DPI $([Win]::GetDpiForWindow($u)))."
    $bmp = [Win]::Capture($u)
    $bmp.Save((Join-Path $Out "$name-data-usage.png"), [System.Drawing.Imaging.ImageFormat]::Png)
    $bars = [Win]::CountColor($bmp, $barColor[0], $barColor[1], $barColor[2], 3)
    if ($bars -lt 1000) { Fail "$name - the chart shows too few bars ($bars bar pixels)." }
    else { Note "$name - chart drawn ($bars bar pixels)." }
    [Win]::PostMessage($u, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    Start-Sleep -Milliseconds 500
}

# --- 29 days of made-up history, so the chart has something to show ---------
$dir = Join-Path $env:LOCALAPPDATA 'NetSpeedMeter'
$csvPath = Join-Path $dir 'usage.csv'
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$today = (Get-Date).Date
$lines = @('# test history written by tests/windows_check.ps1', 'date,download_bytes,upload_bytes')
for ($i = 29; $i -ge 1; $i--) {
    $day = $today.AddDays(-$i).ToString('yyyy-MM-dd')
    $down = [int64](($i % 6) + 1) * 400MB
    $up = [int64](($i % 3) + 1) * 20MB
    $lines += "$day,$down,$up"
}
Set-Content -Path $csvPath -Value $lines -Encoding ascii

# --- 1. light theme, two rows, data usage on --------------------------------
Set-Settings @{ Initialized = 1; SettingsVersion = 2; AutoUpdate = 0; AutoInstall = 0; ShowWidget = 1
                HideFullscreen = 0; Theme = 2; OneLine = 0; UsageTrack = 1; UsageShow = 1 }
$p = Start-App
$w = [Win]::Find('NetSpeedMeterWidget')
if ($w -eq [IntPtr]::Zero) { Fail 'The widget did not appear.'; exit 1 }
$r = Get-Rect $w
$wideW = $r.Right - $r.Left
Note "Light, two rows, data usage on - widget $wideW x $($r.Bottom - $r.Top) px."

$traffic = Join-Path $env:TEMP 'nsm-traffic.bin'
for ($i = 0; $i -lt 8; $i++) {   # a few MB of real downloading for the counter
    Invoke-WebRequest -UseBasicParsing -OutFile $traffic `
        -Uri 'https://github.com/jnaeemx/NetSpeedMeter/releases/latest/download/NetSpeedMeter-Setup.exe'
}
Start-Sleep -Seconds 3
[Win]::Capture($w).Save((Join-Path $Out 'light-two-rows-widget.png'), [System.Drawing.Imaging.ImageFormat]::Png)
Check-UsageWindow $w 'light' @(29, 95, 214)
Stop-App $p

# today's line is saved when the app closes
$saved = Get-Content $csvPath
$todayLine = $saved | Where-Object { $_ -like "$($today.ToString('yyyy-MM-dd')),*" }
if (-not $todayLine) { Fail 'usage.csv has no line for today after closing the app.' }
elseif ([int64]($todayLine.Split(',')[1]) -lt 2MB) { Fail "Today's download count looks too small: $todayLine" }
else { Note "usage.csv after closing: $todayLine" }
$days = @($saved | Where-Object { $_ -match '^\d{4}-\d{2}-\d{2},\d+,\d+$' }).Count
if ($days -ne 30) { Fail "usage.csv should hold 30 days, found $days." }

# --- 2. dark theme, one row, data usage on ----------------------------------
Set-Settings @{ Theme = 1; OneLine = 1 }
$p = Start-App
$w = [Win]::Find('NetSpeedMeterWidget')
$r = Get-Rect $w
Note "Dark, one row, data usage on - widget $($r.Right - $r.Left) x $($r.Bottom - $r.Top) px."
[Win]::Capture($w).Save((Join-Path $Out 'dark-one-row-widget.png'), [System.Drawing.Imaging.ImageFormat]::Png)
Check-UsageWindow $w 'dark' @(79, 142, 240)
Stop-App $p

# --- 3. data usage off: the widget is as narrow as before, nothing is counted --
$before = (Get-Item $csvPath).LastWriteTimeUtc
Set-Settings @{ Theme = 2; OneLine = 0; UsageTrack = 0 }
$p = Start-App
$w = [Win]::Find('NetSpeedMeterWidget')
$r = Get-Rect $w
$narrowW = $r.Right - $r.Left
Note "Data usage off - widget $narrowW x $($r.Bottom - $r.Top) px."
if ($narrowW -ge $wideW) { Fail "The widget should be narrower with data usage off ($narrowW vs $wideW px)." }
[Win]::Capture($w).Save((Join-Path $Out 'light-usage-off-widget.png'), [System.Drawing.Imaging.ImageFormat]::Png)
Invoke-WebRequest -UseBasicParsing -OutFile $traffic `
    -Uri 'https://github.com/jnaeemx/NetSpeedMeter/releases/latest/download/NetSpeedMeter-Setup.exe'
Start-Sleep -Seconds 2
Stop-App $p
if ((Get-Item $csvPath).LastWriteTimeUtc -ne $before) { Fail 'usage.csv changed while counting was off.' }
else { Note 'Counting off: usage.csv was left alone.' }

if ($script:failed) { Write-Output "$($script:failed) check(s) failed"; exit 1 }
Write-Output 'All Windows checks passed'
