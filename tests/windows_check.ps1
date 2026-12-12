# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sk Md Jannatul Naeem
#
# Starts Net Speed Meter on a real Windows PC (GitHub's Windows runner) and checks
# the widget, the data usage it reads from Windows' own records, and the Data usage
# window. Results appear as notes on the workflow run, and the screenshots as a
# downloadable artifact.
# Used by .github/workflows/windows-check.yml.

param(
    [Parameter(Mandatory = $true)] [string] $Exe,
    [string] $Setup = '',
    [string] $Out = 'screenshots'
)

$ErrorActionPreference = 'Stop'
trap {
    [Console]::WriteLine("::error title=Windows check::$($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))")
    exit 1
}
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Exe = (Resolve-Path $Exe).Path
$Out = (Resolve-Path $Out).Path
$script:failed = 0
# Written straight to the log (Write-Output inside a function would become its return value).
function Note([string] $msg) { [Console]::WriteLine("::notice title=Windows check::$msg") }
function Warn([string] $msg) { [Console]::WriteLine("::warning title=Windows check::$msg") }
function Fail([string] $msg) { [Console]::WriteLine("::error title=Windows check::$msg"); $script:failed++ }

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
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr GetProp(IntPtr h, string name);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string cls, string title);
    public static IntPtr FindChild(IntPtr parent, string cls) { return FindWindowEx(parent, IntPtr.Zero, cls, null); }
    [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint cmd);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] static extern void mouse_event(uint flags, int dx, int dy, uint data, UIntPtr extra);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    public static void Key(byte vk) { keybd_event(vk, 0, 0, UIntPtr.Zero); keybd_event(vk, 0, 2 /* KEYUP */, UIntPtr.Zero); }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, System.Text.StringBuilder sb, int n);
    public static string ClassOf(IntPtr h) { var sb = new System.Text.StringBuilder(128); GetClassName(h, sb, 128); return sb.ToString(); }
    [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int ht, bool repaint);
    public static IntPtr FindTitled(string cls, string title) { return FindWindow(cls, title); }
    [DllImport("user32.dll")] static extern IntPtr GetDlgItem(IntPtr dlg, int id);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, string l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, System.Text.StringBuilder l);
    [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    public static void SetItemText(IntPtr dlg, int id, string text) { SendMessage(GetDlgItem(dlg, id), 0x000C /* WM_SETTEXT */, IntPtr.Zero, text); }
    public static string ItemText(IntPtr dlg, int id) {
        var sb = new System.Text.StringBuilder(256);
        SendMessage(GetDlgItem(dlg, id), 0x000D /* WM_GETTEXT */, (IntPtr) 256, sb);
        return sb.ToString();
    }
    public static void SetCheck(IntPtr dlg, int id, bool on) { SendMessage(GetDlgItem(dlg, id), 0x00F1 /* BM_SETCHECK */, (IntPtr) (on ? 1 : 0), IntPtr.Zero); }
    public static void SelectItem(IntPtr dlg, int id, int index) { SendMessage(GetDlgItem(dlg, id), 0x014E /* CB_SETCURSEL */, (IntPtr) index, IntPtr.Zero); }
    public static int ItemCount(IntPtr dlg, int id) { return (int) SendMessage(GetDlgItem(dlg, id), 0x0146 /* CB_GETCOUNT */, IntPtr.Zero, IntPtr.Zero); }
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr parent, EnumProc f, IntPtr l);
    [DllImport("user32.dll")] static extern int GetWindowLong(IntPtr h, int index);
    // Each control of a dialog as "class|style|width|height|text", to check that labels fit.
    public static string[] Controls(IntPtr dlg) {
        var list = new System.Collections.Generic.List<string>();
        EnumChildWindows(dlg, (h, l) => {
            RECT r; GetWindowRect(h, out r);
            var sb = new System.Text.StringBuilder(256);
            SendMessage(h, 0x000D, (IntPtr) 256, sb);
            list.Add(ClassOf(h) + "|" + GetWindowLong(h, -16) + "|" + (r.Right - r.Left) + "|" + (r.Bottom - r.Top) + "|" + sb.ToString());
            return true;
        }, IntPtr.Zero);
        return list.ToArray();
    }
    public static void Press(IntPtr dlg, int id) { SendMessage(dlg, 0x0111 /* WM_COMMAND */, (IntPtr) id, GetDlgItem(dlg, id)); }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(POINT p);
    [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr h, uint flags);
    public static IntPtr RootAt(int x, int y) { POINT p; p.X = x; p.Y = y; return GetAncestor(WindowFromPoint(p), 2 /* GA_ROOT */); }
    public static void Click(int x, int y) {
        SetCursorPos(x, y);
        mouse_event(2 /* LEFTDOWN */, 0, 0, 0, UIntPtr.Zero);
        mouse_event(4 /* LEFTUP */, 0, 0, 0, UIntPtr.Zero);
    }
    static bool Below(IntPtr w, IntPtr other) {
        IntPtr h = w;
        for (int i = 0; i < 500; i++) { h = GetWindow(h, 3 /* GW_HWNDPREV */); if (h == IntPtr.Zero) return false; if (h == other) return true; }
        return false;
    }
    // Clicks at (x, y) and returns for how many milliseconds window w was below window tb.
    public static int ClickAndMeasure(int x, int y, IntPtr w, IntPtr tb, int ms) {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        Click(x, y);
        long covered = 0, last = sw.ElapsedTicks; bool was = Below(w, tb);
        while (sw.ElapsedMilliseconds < ms) {
            System.Threading.Thread.Sleep(1);
            long t = sw.ElapsedTicks; bool now = Below(w, tb);
            if (was) covered += t - last;
            was = now; last = t;
        }
        return (int)(covered * 1000 / System.Diagnostics.Stopwatch.Frequency);
    }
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
function Check-UsageWindow([IntPtr] $widget, [string] $name, [int[]] $barColor, [string] $widgetText, [switch] $Quiet) {
    [Win]::PostMessage($widget, 0x0203 <# WM_LBUTTONDBLCLK #>, [IntPtr] 1, [IntPtr] ((10 -shl 16) -bor 10)) | Out-Null
    Start-Sleep -Seconds 2
    $u = [Win]::Find('NetSpeedMeterUsage')
    if ($u -eq [IntPtr]::Zero -or -not [Win]::IsWindowVisible($u)) { Fail "$name - the Data usage window did not open."; return }
    $c = Get-Rect $u -Client
    $bmp = [Win]::Capture($u)
    $bmp.Save((Join-Path $Out "$name-data-usage.png"), [System.Drawing.Imaging.ImageFormat]::Png)
    $bars = [Win]::CountColor($bmp, $barColor[0], $barColor[1], $barColor[2], 3)
    $script:usageText = "$name - $widgetText; Data usage window $($c.Right) x $($c.Bottom) px (DPI $([Win]::GetDpiForWindow($u))), chart: $bars bar pixels."
    if (-not $Quiet) { Note $script:usageText }   # GitHub shows only 10 notes, so some are merged
    if ($script:expectBars -and $bars -lt 20) { Fail "$name - the chart shows no bars although Windows recorded data use." }
    [Win]::PostMessage($u, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    Start-Sleep -Milliseconds 500
}

# --- The app calls Windows Runtime methods by their place in each interface. ----
# Check those places and the interface IDs against the Windows SDK on this runner.
$expected = [ordered] @{
    'INetworkInformationStatics' = @('5074f851-950d-4165-9c15-365619481eea', @{ 6 = 'GetConnectionProfiles' })
    'IConnectionProfile'         = @('71ba143c-598e-49d0-84eb-8febaedcc195', @{ 6 = 'get_ProfileName'; 11 = 'get_NetworkAdapter' })
    'IConnectionProfile2'        = @('e2045145-4c9f-400c-9150-7ec7d6e2888a', @{ 6 = 'get_IsWwanConnectionProfile'
                                     7 = 'get_IsWlanConnectionProfile'; 13 = 'GetNetworkUsageAsync' })
    'INetworkAdapter'            = @('3b542e03-5388-496c-a8a3-affd39aec2e6', @{ 10 = 'get_NetworkAdapterId' })
    'INetworkUsage'              = @('49da8fce-9985-4927-bf5b-072b5c65f8d9', @{ 6 = 'get_BytesSent'; 7 = 'get_BytesReceived' })
}
$hdr = Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\Include\*\winrt\windows.networking.connectivity.h' -ErrorAction SilentlyContinue |
       Sort-Object FullName -Descending | Select-Object -First 1
if (-not $hdr) { Warn 'Windows SDK header not found on this runner; interface layout not checked.' }
else {
    $text = Get-Content $hdr.FullName -Raw
    foreach ($name in $expected.Keys) {
        $iid, $methods = $expected[$name]
        $m = [regex]::Match($text, "typedef struct __x_ABI_CWindows_CNetworking_CConnectivity_C${name}Vtbl\s*\{(.*?)END_INTERFACE", 'Singleline')
        if (-not $m.Success) { Fail "SDK: no vtable found for $name."; continue }
        $order = @([regex]::Matches($m.Groups[1].Value, '\(\s*STDMETHODCALLTYPE\s*\*\s*(\w+)\s*\)') | ForEach-Object { $_.Groups[1].Value })
        foreach ($i in $methods.Keys) {
            if ($order[$i] -ne $methods[$i]) { Fail "SDK: $name slot $i is $($order[$i]), the app expects $($methods[$i])." }
        }
        if ($text -notmatch ('MIDL_INTERFACE\("' + $iid + '"\)\s*' + $name + '\b')) {
            $real = [regex]::Match($text, 'MIDL_INTERFACE\("([0-9A-Fa-f-]+)"\)\s*' + $name + '\b').Groups[1].Value
            Fail "SDK: the ID of $name is $real, not $iid."
        }
    }
    Note "Interface layout and IDs match the Windows SDK ($($hdr.Directory.Parent.Name))."
}

# --- What Windows itself reports (the same API, through PowerShell) -------------
$svc = Get-Service -Name DusmSvc -ErrorAction SilentlyContinue
$script:svcText = if ($svc) { "Data Usage service: $($svc.Status)." } else { 'Data Usage service: not installed.' }

function Get-WindowsToday {
    try {
        [Windows.Networking.Connectivity.NetworkInformation, Windows.Networking.Connectivity, ContentType = WindowsRuntime] | Out-Null
        Add-Type -AssemblyName System.Runtime.WindowsRuntime
        $asTask = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
            $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and
            $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' } | Select-Object -First 1
        $listType = [System.Collections.Generic.IReadOnlyList[Windows.Networking.Connectivity.NetworkUsage]]
        $states = New-Object Windows.Networking.Connectivity.NetworkUsageStates
        $start = New-Object DateTimeOffset ((Get-Date).Date)
        $now = [DateTimeOffset]::Now
        [uint64] $total = 0
        $all = @([Windows.Networking.Connectivity.NetworkInformation]::GetConnectionProfiles())
        $seen = @()
        foreach ($p in $all) {
            try {
                $op = $p.GetNetworkUsageAsync($start, $now, [Windows.Networking.Connectivity.DataUsageGranularity]::Total, $states)
                $task = $asTask.MakeGenericMethod($listType).Invoke($null, @($op))
                $task.Wait(-1) | Out-Null
                $n = 0
                foreach ($u in $task.Result) { $total += $u.BytesReceived + $u.BytesSent; $n++ }
                $seen += "$($p.ProfileName): $n"
            } catch {
                $e = $_.Exception
                while ($e.InnerException) { $e = $e.InnerException }
                $seen += ("{0}: error 0x{1:X8} {2}" -f $p.ProfileName, $e.HResult, $e.Message)
                $script:psFailed = $true
            }
        }
        $script:psText = "{0} PowerShell: {1} networks. {2}" -f $script:svcText, $all.Count, ($seen -join '; ')
        if ($script:psFailed) { return $null }
        return $total
    } catch {
        $script:psText = "PowerShell could not read Windows' records: $($_.Exception.Message)"
        return $null
    }
}

# How many networks sit on a virtual adapter (Docker, Hyper-V, WSL, VPN) while a real
# adapter is connected: the app should leave exactly those out.
function Get-ExpectedLeftOut {
    try {
        [Windows.Networking.Connectivity.NetworkInformation, Windows.Networking.Connectivity, ContentType = WindowsRuntime] | Out-Null
        $adapters = @(Get-NetAdapter -IncludeHidden)
        $virtual = 0; $real = $false; $names = @()
        foreach ($p in [Windows.Networking.Connectivity.NetworkInformation]::GetConnectionProfiles()) {
            $a = $p.NetworkAdapter
            if (-not $a) { continue }
            $na = $adapters | Where-Object { $_.InterfaceGuid -eq ('{' + $a.NetworkAdapterId.ToString() + '}') } | Select-Object -First 1
            if (-not $na) { continue }
            if ($na.HardwareInterface) { $real = $true } elseif (-not ($p.IsWlanConnectionProfile -or $p.IsWwanConnectionProfile)) { $virtual++; $names += $p.ProfileName }
        }
        $script:virtualNames = $names -join ', '
        if ($real) { return $virtual } else { return 0 }
    } catch { $script:virtualNames = "error: $($_.Exception.Message)"; return $null }
}

# Docker's service creates a virtual network adapter (vEthernet): start it, so the
# check sees a virtual adapter that must not be counted twice.
$docker = Get-Service -Name docker -ErrorAction SilentlyContinue
if ($docker) {
    Start-Service docker -ErrorAction SilentlyContinue
    for ($i = 0; $i -lt 60 -and -not (Get-NetAdapter -IncludeHidden -Name 'vEthernet*' -ErrorAction SilentlyContinue); $i++) { Start-Sleep -Seconds 1 }
    Start-Sleep -Seconds 5
}

# Waits for the app's first read of Windows' records; returns its result code (or $null).
function Wait-AppUsage([IntPtr] $w) {
    for ($i = 0; $i -lt 40; $i++) {
        if ([Win]::GetProp($w, 'NetSpeedMeter.UsageProfiles') -ne [IntPtr]::Zero) {
            return [uint32] ([int64] [Win]::GetProp($w, 'NetSpeedMeter.UsageResult') -band 0xFFFFFFFF)
        }
        Start-Sleep -Milliseconds 500
    }
    return $null
}

function Download-Some {
    $traffic = Join-Path $env:TEMP 'nsm-traffic.bin'
    for ($i = 0; $i -lt 8; $i++) {
        Invoke-WebRequest -UseBasicParsing -OutFile $traffic `
            -Uri 'https://github.com/jnaeemx/NetSpeedMeter/releases/latest/download/NetSpeedMeter-Setup.exe'
    }
}

$script:expectBars = $false
Download-Some

# --- 1. light theme, two rows, data usage on the widget -----------------------
Set-Settings @{ Initialized = 1; SettingsVersion = 2; AutoUpdate = 0; AutoInstall = 0; ShowWidget = 1
                HideFullscreen = 0; Theme = 2; OneLine = 0; ShowUsage = 1 }
$p = Start-App
$w = [Win]::Find('NetSpeedMeterWidget')
if ($w -eq [IntPtr]::Zero) { Fail 'The widget did not appear.'; exit 1 }
$r = Get-Rect $w
$wideW = $r.Right - $r.Left
$lightText = "two rows with data usage: widget $wideW x $($r.Bottom - $r.Top) px"

$hr = Wait-AppUsage $w
$profiles = [int64] [Win]::GetProp($w, 'NetSpeedMeter.UsageProfiles') - 1
$step = [int64] [Win]::GetProp($w, 'NetSpeedMeter.UsageStep')
$leftOut = [int64] [Win]::GetProp($w, 'NetSpeedMeter.UsageLeftOut') - 1
$expectedLeftOut = Get-ExpectedLeftOut
if ($null -ne $expectedLeftOut -and $leftOut -ne $expectedLeftOut) {
    Fail "The app left out $leftOut virtual network(s); Windows shows $expectedLeftOut ($($script:virtualNames))."
}
$script:psFailed = $false
$winToday = Get-WindowsToday
if ($null -eq $hr) { Fail 'The app did not finish reading Windows'' data usage records.' }
elseif ($hr -ne 0) {
    $code = '0x{0:X8}' -f $hr
    Note "The app: $profiles networks, $leftOut virtual left out (expected $expectedLeftOut`: $($script:virtualNames)), error $code at step $step. $($script:psText)"
    if ($null -ne $winToday) { Fail "The app could not read Windows' records (error $code), but PowerShell could." }
    else { Warn "Windows' data usage records are not available on this runner (app error $code); the app shows a message instead." }
} else {
    $appToday = [uint64] [int64] [Win]::GetProp($w, 'NetSpeedMeter.UsageToday')
    $psToday = if ($null -ne $winToday) { " PowerShell reads today as {0:N1} MB." -f ($winToday / 1MB) } else { '' }
    Note ("The app read Windows' records: {0} networks ({1} virtual left out), today {2:N1} MB.{3} {4}" -f $profiles, $leftOut, ($appToday / 1MB), $psToday, $script:psText)
    if ($null -ne $winToday) {
        $diff = [math]::Abs([double] $winToday - [double] $appToday)
        if ($diff -gt [math]::Max(5MB, 0.2 * $winToday)) { Fail "Today's total differs from Windows: app $appToday, Windows $winToday bytes." }
    }
    $script:expectBars = $appToday -gt 0
}
Start-Sleep -Seconds 1
[Win]::Capture($w).Save((Join-Path $Out 'light-two-rows-widget.png'), [System.Drawing.Imaging.ImageFormat]::Png)
Check-UsageWindow $w 'light' @(29, 95, 214) $lightText
Stop-App $p

# --- 2. dark theme, one row ---------------------------------------------------
Set-Settings @{ Theme = 1; OneLine = 1 }
$p = Start-App
$w = [Win]::Find('NetSpeedMeterWidget')
Wait-AppUsage $w | Out-Null
Start-Sleep -Seconds 1
$r = Get-Rect $w
$darkText = "one row with data usage: widget $($r.Right - $r.Left) x $($r.Bottom - $r.Top) px"
[Win]::Capture($w).Save((Join-Path $Out 'dark-one-row-widget.png'), [System.Drawing.Imaging.ImageFormat]::Png)
Check-UsageWindow $w 'dark' @(79, 142, 240) $darkText
Stop-App $p

# --- 3. data usage off the widget: as narrow as before --------------------------
Set-Settings @{ Theme = 2; OneLine = 0; ShowUsage = 0 }
$p = Start-App
$w = [Win]::Find('NetSpeedMeterWidget')
$r = Get-Rect $w
$narrowW = $r.Right - $r.Left
$offText = "Data usage off the widget - widget $narrowW x $($r.Bottom - $r.Top) px."
if ($narrowW -ge $wideW) { Fail "The widget should be narrower without data usage ($narrowW vs $wideW px)." }
[Win]::Capture($w).Save((Join-Path $Out 'light-usage-off-widget.png'), [System.Drawing.Imaging.ImageFormat]::Png)
Stop-App $p

# --- 3b. a data limit: the dialog checks what is typed, saves it, and can remove it --
# Opened the way the menu does (Data usage > Data limit, command 150), then filled in
# like a person would: first a wrong amount, then a 1.5 GB pack for 7 days from today.
Set-Settings @{ Theme = 2; OneLine = 0; ShowUsage = 1; LimitKind = 0 }
$p = Start-App
$w = [Win]::Find('NetSpeedMeterWidget')
$problems = @()
function Open-LimitDialog {
    [Win]::PostMessage($w, 0x0111 <# WM_COMMAND #>, [IntPtr] 150, [IntPtr]::Zero) | Out-Null
    for ($i = 0; $i -lt 20; $i++) {
        Start-Sleep -Milliseconds 250
        $d = [Win]::FindTitled('#32770', 'Data limit')
        if ($d -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 300; return $d }
    }
    return [IntPtr]::Zero
}
$d = Open-LimitDialog
if ($d -eq [IntPtr]::Zero) { $problems += 'the dialog did not open' }
else {
    $defaults = "$([Win]::ItemText($d, 201)) $([Win]::ItemText($d, 202))"
    if ($defaults -ne '10 GB') { $problems += "it suggests '$defaults' instead of 10 GB" }
    if ([Win]::ItemCount($d, 203) -lt 1) { $problems += 'the network list is empty' }
    [Win]::Capture($d).Save((Join-Path $Out 'data-limit-dialog.png'), [System.Drawing.Imaging.ImageFormat]::Png)

    # every one-line label and button text fits its box in the dialog's font (Segoe UI 9 pt)
    Add-Type -AssemblyName System.Windows.Forms
    $dpi = [Win]::GetDpiForWindow($d)
    $font = New-Object System.Drawing.Font('Segoe UI', (9.0 * $dpi / 96), [System.Drawing.GraphicsUnit]::Point)
    $spare = 999; $tight = ''
    foreach ($c in [Win]::Controls($d)) {
        $cls, $style, $cw, $chh, $text = $c -split '\|', 5
        if (-not $text -or ($cls -ne 'Static' -and $cls -ne 'Button')) { continue }
        if ($cls -eq 'Static' -and [int] $chh -gt 22 * $dpi / 96) { continue }     # wraps over two lines
        $kind = [int] $style -band 0xF
        $room = [int] $cw - $(if ($cls -eq 'Button' -and ($kind -eq 3 -or $kind -eq 9)) { 18 * $dpi / 96 } elseif ($cls -eq 'Button') { 8 * $dpi / 96 } else { 0 })
        $need = [System.Windows.Forms.TextRenderer]::MeasureText($text, $font, (New-Object System.Drawing.Size(9999, 99)),
                    [System.Windows.Forms.TextFormatFlags]::NoPadding).Width
        if ($need -gt $room) { $problems += "'$text' needs $need px but has $room" }
        elseif ($room - $need -lt $spare) { $spare = $room - $need; $tight = $text }
    }
    $script:limitFit = "Every label fits (tightest: '$tight', $spare px spare)."

    [Win]::SetItemText($d, 201, 'lots')
    [Win]::Press($d, 1)                                              # Save
    Start-Sleep -Milliseconds 500
    $err = [Win]::ItemText($d, 212)
    if (-not [Win]::IsWindowVisible($d)) { $problems += 'it saved the amount "lots"' }
    elseif (-not $err) { $problems += 'no message for the amount "lots"' }

    [Win]::SetItemText($d, 201, '1.5')
    [Win]::SelectItem($d, 202, 0)                                    # GB
    [Win]::SetCheck($d, 205, $false); [Win]::SetCheck($d, 204, $false); [Win]::SetCheck($d, 207, $true)
    [Win]::Press($d, 207)                                            # pack: its boxes turn on
    [Win]::SetItemText($d, 208, '7')
    [Win]::Press($d, 1)
    Start-Sleep -Milliseconds 800
    if ([Win]::IsWindowVisible($d)) { $problems += "it did not save a 1.5 GB pack ($([Win]::ItemText($d, 212)))" }
    $v = Get-ItemProperty $key
    $today = ((Get-Date).Date - [datetime] '1970-01-01').Days
    if ($v.LimitKind -ne 3 -or $v.LimitMB -ne 1536 -or $v.LimitDays -ne 7 -or $v.LimitStart -ne $today) {
        $problems += "saved kind $($v.LimitKind), $($v.LimitMB) MB, $($v.LimitDays) days from day $($v.LimitStart) (expected 3, 1536, 7, $today)"
    }
}
Start-Sleep -Seconds 2
$r = Get-Rect $w
[Win]::Capture($w).Save((Join-Path $Out 'data-limit-widget.png'), [System.Drawing.Imaging.ImageFormat]::Png)
Check-UsageWindow $w 'data-limit' @(29, 95, 214) "widget $($r.Right - $r.Left) x $($r.Bottom - $r.Top) px" -Quiet

$d = Open-LimitDialog
if ($d -eq [IntPtr]::Zero) { $problems += 'the dialog did not open a second time' }
else {
    $again = "$([Win]::ItemText($d, 201)) $([Win]::ItemText($d, 202)), $([Win]::ItemText($d, 208)) days"
    if ($again -ne '1.5 GB, 7 days') { $problems += "it shows the saved limit as '$again'" }
    [Win]::Press($d, 211)                                            # Remove limit
    Start-Sleep -Milliseconds 800
    if ((Get-ItemProperty $key).LimitKind -ne 0) { $problems += 'Remove limit did not remove it' }
}
Stop-App $p
if ($problems) { foreach ($x in $problems) { Fail "Data limit - $x." } }
$limitText = if ($problems) { 'Data limit: see the errors.' } else { 'Data limit: the dialog refuses a wrong amount, saves a 1.5 GB pack for 7 days, shows it again and removes it.' }
Note "$offText $limitText $($script:limitFit) With the limit, $($script:usageText)"

# --- 4. on the taskbar: next to the tray, out of the way of app buttons ------------
# The widget is put on the taskbar the way the menu does (command 151). Then the taskbar
# changes under it, as it does when apps start: Explorer restarts with more room, apps add
# tray icons, and app windows open until their buttons need the widget's place.
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Windows.Forms
$btnCond = New-Object System.Windows.Automation.PropertyCondition(
    [System.Windows.Automation.AutomationElement]::ControlTypeProperty, [System.Windows.Automation.ControlType]::Button)
function Get-Dock([IntPtr] $w) {
    $tb = [Win]::Find('Shell_TrayWnd')
    $t = Get-Rect $tb
    $tn = [Win]::FindChild($tb, 'TrayNotifyWnd')
    $trayLeft = if ($tn -ne [IntPtr]::Zero) { (Get-Rect $tn).Left } else { $t.Right }
    $r = Get-Rect $w
    $cover = @(); $n = 0
    try {
        foreach ($e in [System.Windows.Automation.AutomationElement]::FromHandle($tb).FindAll('Descendants', $btnCond)) {
            $b = $e.Current.BoundingRectangle
            if ($b.IsEmpty -or $b.Width -le 0 -or ($b.Left + $b.Width / 2) -ge $trayLeft) { continue }
            $n++
            if ($b.Left -lt $r.Right -and $b.Right -gt $r.Left -and $b.Top -lt $r.Bottom -and $b.Bottom -gt $r.Top) { $cover += $e.Current.Name }
        }
    } catch { $cover += "UI Automation error: $($_.Exception.Message)" }
    [pscustomobject] @{
        State = [int64] [Win]::GetProp($w, 'NetSpeedMeter.Dock')            # 1 on the taskbar, 2 beside it
        Items = [int64] [Win]::GetProp($w, 'NetSpeedMeter.TaskbarItems') - 1
        OnBar = $r.Top -ge $t.Top -and $r.Bottom -le $t.Bottom
        Above = $r.Bottom -le $t.Top
        Gap = $trayLeft - $r.Right; TrayLeft = $trayLeft; Left = $r.Left; Buttons = $n; Cover = $cover
    }
}
# Waits (up to $ms) until the widget is placed right: on the taskbar next to the tray
# without covering a button, or just above it. Returns how long that took, or -1.
function Wait-Placed([IntPtr] $w, [int] $ms = 6000) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    do {
        [System.Windows.Forms.Application]::DoEvents()
        $d = Get-Dock $w
        $ok = $d.Cover.Count -eq 0 -and (($d.State -eq 1 -and $d.OnBar -and $d.Gap -ge 4 -and $d.Gap -le 8) -or ($d.State -eq 2 -and $d.Above))
        if ($ok) { return [int] $sw.ElapsedMilliseconds }
        Start-Sleep -Milliseconds 50
    } while ($sw.ElapsedMilliseconds -lt $ms)
    return -1
}
function Describe($d) {
    $where = if ($d.State -eq 1) { "on the taskbar $($d.Gap) px from the tray" } elseif ($d.State -eq 2) { 'just above the taskbar' } else { 'not docked' }
    $c = if ($d.Cover.Count) { ", covering $($d.Cover -join ', ')" } else { '' }
    "$where$c ($($d.Items) items read)"
}
$adv = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced'
function Restart-Explorer {
    Get-Process explorer -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Sleep -Seconds 2
    for ($i = 0; $i -lt 40 -and [Win]::Find('Shell_TrayWnd') -eq [IntPtr]::Zero; $i++) {
        if ($i -eq 10) { Start-Process explorer.exe }
        Start-Sleep -Milliseconds 500
    }
    Start-Sleep -Seconds 5                                      # let the taskbar settle
}

Set-Settings @{ Theme = 2; OneLine = 0; ShowUsage = 1; LimitKind = 0; HasPos = 0; Dock = 0; TopMost = 1; ShowWidget = 1; HideFullscreen = 1 }
$p = Start-App
$w = [Win]::Find('NetSpeedMeterWidget')
$steps = @()
[Win]::PostMessage($w, 0x0111, [IntPtr] 151, [IntPtr]::Zero) | Out-Null      # Move onto taskbar
Start-Sleep -Milliseconds 500
$ms = Wait-Placed $w
$d = Get-Dock $w
$steps += "Crowded taskbar ($($d.Buttons) buttons): $(Describe $d)"
if ($ms -lt 0) { Fail "Taskbar - put on a crowded taskbar, the widget is $(Describe $d)." }

# more room, as many people have it: no search box, no task view, left-aligned, one button per window
New-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Search' -Name SearchboxTaskbarMode -Value 0 -PropertyType DWord -Force | Out-Null
foreach ($v in @{ ShowTaskViewButton = 0; TaskbarAl = 0; TaskbarGlomLevel = 2 }.GetEnumerator()) {
    New-ItemProperty $adv -Name $v.Key -Value $v.Value -PropertyType DWord -Force | Out-Null
}
Restart-Explorer
$ms = Wait-Placed $w 8000
$d = Get-Dock $w
$steps += "after Explorer restarted with more room: $(Describe $d)"
if ($ms -lt 0 -or $d.State -ne 1) { Fail "Taskbar - after Explorer restarted with room on the taskbar, the widget is $(Describe $d)." }

# three apps add tray icons (shown on the taskbar, as Settings > Taskbar > Other system tray icons does)
$icons = @()
for ($i = 0; $i -lt 3; $i++) {
    $ni = New-Object System.Windows.Forms.NotifyIcon
    $ni.Icon = [System.Drawing.SystemIcons]::Information; $ni.Text = "Test app $i"; $ni.Visible = $true
    $icons += $ni
}
for ($k = 0; $k -lt 15; $k++) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 100 }
Get-ChildItem 'HKCU:\Control Panel\NotifyIconSettings' -ErrorAction SilentlyContinue | ForEach-Object { Set-ItemProperty $_.PSPath -Name IsPromoted -Value 1 -Type DWord }
foreach ($ni in $icons) { $ni.Visible = $false }
Start-Sleep -Milliseconds 300
$trayBefore = (Get-Dock $w).TrayLeft
foreach ($ni in $icons) { $ni.Visible = $true }
$sw = [Diagnostics.Stopwatch]::StartNew()
while ((Get-Dock $w).TrayLeft -eq $trayBefore -and $sw.ElapsedMilliseconds -lt 3000) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 20 }
$ms = Wait-Placed $w
$d = Get-Dock $w
$grew = $trayBefore - $d.TrayLeft
$steps += "3 tray icons added (tray $grew px wider): followed in $ms ms, $(Describe $d)"
if ($grew -le 0) { Warn 'Taskbar - the test tray icons did not show on the taskbar.' }
elseif ($ms -lt 0 -or $d.State -ne 1) { Fail "Taskbar - after 3 tray icons were added, the widget is $(Describe $d)." }
foreach ($ni in $icons) { $ni.Visible = $false; $ni.Dispose() }
Start-Sleep -Milliseconds 300
$ms = Wait-Placed $w
$d = Get-Dock $w
$steps += "icons removed: back in $ms ms"
if ($ms -lt 0 -or $d.State -ne 1) { Fail "Taskbar - after the tray icons went away, the widget is $(Describe $d)." }

# app windows open until their buttons need the widget's place, then close again
$opened = 0; $aside = 0
for ($i = 1; $i -le 8 -and -not $aside; $i++) {
    Start-Process notepad
    $opened = $i
    Start-Sleep -Milliseconds 800
    $ms = Wait-Placed $w 6000
    $d = Get-Dock $w
    if ($ms -lt 0) { Fail "Taskbar - with $i more app windows open, the widget is $(Describe $d)."; break }
    if ($d.State -eq 2) { $aside = $i }
}
$what = if ($aside) { "with $aside more app windows it moved above the taskbar, covering nothing" } else { "$opened more app windows still left room" }
$steps += $what
Get-Process notepad -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 1
$ms = Wait-Placed $w 8000
$d = Get-Dock $w
$steps += "windows closed: $(Describe $d)"
if ($aside -and ($ms -lt 0 -or $d.State -ne 1)) { Fail "Taskbar - after the app windows closed, the widget is $(Describe $d)." }
Stop-App $p
Note ('Taskbar: ' + ($steps -join '; ') + '.')

# --- 5. clicking the taskbar must not hide a widget that sits on it ------------
# The released version (from GitHub) is measured too, to show the difference.
function Measure-TaskbarClick([string] $exePath) {
    $tb = [Win]::Find('Shell_TrayWnd')
    if ($tb -eq [IntPtr]::Zero) { return 'no taskbar' }
    $t = Get-Rect $tb
    $tray = [Win]::FindChild($tb, 'TrayNotifyWnd')
    $right = if ($tray -ne [IntPtr]::Zero) { (Get-Rect $tray).Left - 8 } else { $t.Right - 260 }
    Set-Settings @{ Theme = 2; OneLine = 1; ShowUsage = 0; TopMost = 1; HideFullscreen = 0; ShowWidget = 1
                    HasPos = 1; X = [Math]::Max(0, $right - 200); Y = $t.Top + [int](($t.Bottom - $t.Top - 25) / 2) }
    $p = Start-Process -FilePath $exePath -PassThru
    Start-Sleep -Seconds 3
    $w = [Win]::Find('NetSpeedMeterWidget')
    $r = Get-Rect $w
    $y = [int](($r.Top + $r.Bottom) / 2)
    $x = $r.Left - 30
    for ($i = 0; $i -lt 6 -and [Win]::RootAt($x, $y) -ne $tb; $i++) { $x -= 40 }
    $result = 'no empty spot on the taskbar to click'
    if ([Win]::RootAt($x, $y) -eq $tb) {
        $times = @()
        $front = 0
        for ($i = 0; $i -lt 5; $i++) {
            $np = [Win]::Find('Notepad')                    # put another window in front first
            if ($np -ne [IntPtr]::Zero) { $nr = Get-Rect $np; [Win]::Click([int](($nr.Left + $nr.Right) / 2), [int](($nr.Top + $nr.Bottom) / 2)) }
            Start-Sleep -Milliseconds 400
            $times += [Win]::ClickAndMeasure($x, $y, $w, $tb, 600)
            if ([Win]::GetForegroundWindow() -eq $tb) { $front++ }
        }
        $result = [pscustomobject] @{ Max = ($times | Measure-Object -Maximum).Maximum; All = ($times -join ', ')
                                      Fg = "taskbar came to the front $front of 5 times" }
    }
    Stop-App $p
    return $result
}

$notepad = Start-Process notepad -PassThru
Start-Sleep -Seconds 3
$np = [Win]::Find('Notepad')
if ($np -ne [IntPtr]::Zero) { [Win]::MoveWindow($np, 100, 100, 600, 400, $true) | Out-Null }
$old = Join-Path $env:TEMP 'nsm-released.exe'
Invoke-WebRequest -UseBasicParsing -OutFile $old -Uri 'https://github.com/jnaeemx/NetSpeedMeter/releases/latest/download/NetSpeedMeter.exe'
$before = Measure-TaskbarClick $old
$after = Measure-TaskbarClick $Exe
Stop-Process -Id $notepad.Id -ErrorAction SilentlyContinue
Get-Process -Name Notepad -ErrorAction SilentlyContinue | Stop-Process -ErrorAction SilentlyContinue
if ($after -is [string]) { Warn "Taskbar click test skipped: $after." }
else {
    Note ("Taskbar click: widget hidden for at most {0} ms now ({1}; {2}), {3} ms in the released version ({4})." -f `
          $after.Max, $after.All, $after.Fg, $before.Max, $before.All)
    if ($after.Max -gt 60) { Fail "The widget stays hidden behind the taskbar for $($after.Max) ms after a click." }
}

# --- 6. the Start menu must not hide the widget; a full-screen app still does ---
Add-Type -AssemblyName System.Windows.Forms
function Test-StartAndFullScreen([string] $exePath) {
    Set-Settings @{ HideFullscreen = 1; ShowUsage = 0; OneLine = 1; TopMost = 1; ShowWidget = 1 }
    $p = Start-Process -FilePath $exePath -PassThru
    Start-Sleep -Seconds 3
    $w = [Win]::Find('NetSpeedMeterWidget')
    [Win]::Key(0x5B)                                   # Windows key: open Start
    Start-Sleep -Milliseconds 1500
    $startCls = [Win]::ClassOf([Win]::GetForegroundWindow())
    $withStart = [Win]::IsWindowVisible($w)
    [Win]::Key(0x1B)                                   # Esc: close it
    Start-Sleep -Milliseconds 1000

    $f = New-Object System.Windows.Forms.Form           # a borderless window covering the screen
    $f.FormBorderStyle = 'None'
    $f.StartPosition = 'Manual'
    $f.Bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $f.BackColor = [System.Drawing.Color]::Black
    $f.Show()
    $f.Activate()
    for ($i = 0; $i -lt 15; $i++) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 100 }
    $fsFront = [Win]::GetForegroundWindow() -eq $f.Handle
    $withFs = [Win]::IsWindowVisible($w)
    $f.Close()
    $f.Dispose()
    Stop-App $p
    return [pscustomobject] @{ StartCls = $startCls; WithStart = $withStart; FsFront = $fsFront; WithFs = $withFs }
}
$old2 = Test-StartAndFullScreen $old
$new2 = Test-StartAndFullScreen $Exe
$show = { param($v) if ($v) { 'shown' } else { 'hidden' } }
Note ("Start menu open ({0} in front): widget {1} now, {2} in the released version. Full-screen window {3}: widget {4} now, {5} before." -f `
      $new2.StartCls, (& $show $new2.WithStart), (& $show $old2.WithStart),
      $(if ($new2.FsFront) { 'in front' } else { 'not in front' }), (& $show $new2.WithFs), (& $show $old2.WithFs))
if (-not $new2.WithStart) { Fail 'The widget hides while the Start menu is open.' }
if ($new2.FsFront -and $new2.WithFs) { Fail 'The widget stays visible over a full-screen window.' }

# --- 7. the update check works when GitHub's API doesn't answer -----------------
# On shared connections (mobile data) GitHub's hourly limit for API calls can be used up
# by others. The app then asks github.com itself. Here the hosts file makes first the API,
# then all of GitHub unreachable, and Check for updates (command 152) is used each time.
$hostsFile = Join-Path $env:windir 'System32\drivers\etc\hosts'
$hostsBefore = Get-Content $hostsFile -Raw
function Test-UpdateCheck([string[]] $blocked) {
    Set-Content $hostsFile -Value ($hostsBefore + "`r`n" + (($blocked | ForEach-Object { "127.0.0.1 $_" }) -join "`r`n") + "`r`n") -Encoding ASCII
    ipconfig /flushdns | Out-Null
    Set-Settings @{ ShowWidget = 1; Dock = 0; HasPos = 0 }
    $p = Start-App
    $w = [Win]::Find('NetSpeedMeterWidget')
    [Win]::PostMessage($w, 0x0111, [IntPtr] 152, [IntPtr]::Zero) | Out-Null
    $box = [IntPtr]::Zero
    for ($i = 0; $i -lt 120 -and $box -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 500; $box = [Win]::FindTitled('#32770', 'Net Speed Meter') }
    $r = [pscustomobject] @{ Result = [int64] [Win]::GetProp($w, 'NetSpeedMeter.UpdateCheck') - 1; Text = '' }
    if ($box -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 300
        $r.Text = [Win]::ItemText($box, 65535) -replace "`r?`n", ' '
        [Win]::Capture($box).Save((Join-Path $Out ("update-check-" + $blocked.Count + ".png")), [System.Drawing.Imaging.ImageFormat]::Png)
        [Win]::Press($box, 7)                                     # No (on the error message) ...
        Start-Sleep -Milliseconds 300
        if ([Win]::IsWindowVisible($box)) { [Win]::Press($box, 1) }   # ... or OK
    }
    Stop-App $p
    return $r
}
try {
    $noApi = Test-UpdateCheck @('api.github.com')
    $noGitHub = Test-UpdateCheck @('api.github.com', 'github.com')
} finally {
    Set-Content $hostsFile -Value $hostsBefore -Encoding ASCII -NoNewline
    ipconfig /flushdns | Out-Null
}
if ($noApi.Result -ne 0 -or $noApi.Text -notmatch 'latest version') {
    Fail "Update check - without GitHub's API it answered '$($noApi.Text)' (result $($noApi.Result)), not the latest version."
}
if ($noGitHub.Result -ne 2 -or $noGitHub.Text -notmatch 'could not be reached' -or $noGitHub.Text -notmatch 'download page') {
    Fail "Update check - without GitHub it answered '$($noGitHub.Text)' (result $($noGitHub.Result))."
}
$updText = "Update check: without GitHub's API it still found the latest version ('$($noApi.Text)'); without GitHub at all it says: '$($noGitHub.Text)'"

# --- 8. the installer: install, update, uninstall --------------------------------
if ($Setup) {
    $Setup = (Resolve-Path $Setup).Path
    $inst = Join-Path $env:LOCALAPPDATA 'Programs\NetSpeedMeter'
    $uninstKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\NetSpeedMeter'
    $runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
    $approvedKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run'
    $version = (Get-Content (Join-Path $PSScriptRoot '..\VERSION') -Raw).Trim()
    $problems = @()

    Start-Process $Setup -ArgumentList '/S' -Wait
    foreach ($f in 'NetSpeedMeter.exe', 'LICENSE.txt', 'THIRD-PARTY-NOTICES.txt', 'Uninstall.exe') {
        if (-not (Test-Path (Join-Path $inst $f))) { $problems += "install: $f missing" }
    }
    $shown = (Get-ItemProperty $uninstKey -ErrorAction SilentlyContinue).DisplayVersion
    if ($shown -ne $version) { $problems += "install: Apps list shows version '$shown', not $version" }
    if (-not (Get-ItemProperty $runKey -Name NetSpeedMeter -ErrorAction SilentlyContinue)) { $problems += 'install: no startup entry' }

    # turn startup off the way Windows Settings > Apps > Startup does, then update
    if (-not (Test-Path $approvedKey)) { New-Item -Path $approvedKey -Force | Out-Null }
    New-ItemProperty -Path $approvedKey -Name NetSpeedMeter -PropertyType Binary -Force `
        -Value ([byte[]] (3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)) | Out-Null
    Start-Process $Setup -ArgumentList '/S' -Wait
    $flag = (Get-ItemProperty $approvedKey -Name NetSpeedMeter -ErrorAction SilentlyContinue).NetSpeedMeter
    if (-not $flag -or $flag[0] -ne 3) { $problems += 'update: switched startup back on' }
    if (-not (Test-Path (Join-Path $inst 'NetSpeedMeter.exe'))) { $problems += 'update: app missing' }

    Start-Process (Join-Path $inst 'Uninstall.exe') -ArgumentList '/S' -Wait
    for ($i = 0; $i -lt 30 -and (Test-Path (Join-Path $inst 'NetSpeedMeter.exe')); $i++) { Start-Sleep -Milliseconds 500 }
    Start-Sleep -Seconds 1
    if (Test-Path (Join-Path $inst 'NetSpeedMeter.exe')) { $problems += 'uninstall: app still there' }
    if (Test-Path $uninstKey) { $problems += 'uninstall: still in the Apps list' }
    if (Test-Path 'HKCU:\Software\NetSpeedMeter') { $problems += 'uninstall: settings left behind' }
    if (Get-ItemProperty $runKey -Name NetSpeedMeter -ErrorAction SilentlyContinue) { $problems += 'uninstall: startup entry left behind' }

    if ($problems) { foreach ($p in $problems) { Fail "Installer - $p." } }
    else { Note "Installer: installs v$version, an update keeps startup switched off, uninstall removes the app, its settings and its startup entry. $updText" }
} else { Note $updText }

if ($script:failed) { Write-Output "$($script:failed) check(s) failed"; exit 1 }
Write-Output 'All Windows checks passed'
