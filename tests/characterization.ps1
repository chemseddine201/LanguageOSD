$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class W {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr lp);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc cb, IntPtr lp);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder sb, int n);
  [DllImport("user32.dll", EntryPoint="SendMessageW")] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr wp, IntPtr lp);
  [DllImport("user32.dll", EntryPoint="SendMessageW", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageText(IntPtr h, uint msg, IntPtr wp, string lp);
  [DllImport("user32.dll", EntryPoint="SendMessageW", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageBuf(IntPtr h, uint msg, IntPtr wp, StringBuilder lp);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr wp, IntPtr lp);
  [DllImport("user32.dll", SetLastError=true)] public static extern IntPtr SendMessageTimeout(IntPtr h, uint msg, IntPtr wp, IntPtr lp, uint flags, uint timeout, out IntPtr res);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
  [DllImport("user32.dll", EntryPoint="GetWindowLongPtrW")] public static extern IntPtr GetWindowLongPtr(IntPtr h, int idx);
  [DllImport("user32.dll", EntryPoint="SetWindowLongPtrW")] public static extern IntPtr SetWindowLongPtr(IntPtr h, int idx, IntPtr val);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsZoomed(IntPtr h);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int ht, bool rep);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetLayeredWindowAttributes(IntPtr h, out uint cr, out byte alpha, out uint fl);
  [DllImport("user32.dll", EntryPoint="GetClassLongPtrW")] public static extern IntPtr GetClassLongPtr(IntPtr h, int idx);
  [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h, uint cmd);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern uint RegisterWindowMessage(string s);
  [DllImport("shell32.dll")] public static extern int Shell_NotifyIconGetRect(ref NOTIFYICONIDENTIFIER id, out RECT r);

  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
  [StructLayout(LayoutKind.Sequential)] public struct NOTIFYICONIDENTIFIER { public uint cbSize; public IntPtr hWnd; public uint uID; public Guid guidItem; }

  public static string ClassOf(IntPtr h) { var sb = new StringBuilder(256); GetClassName(h, sb, 256); return sb.ToString(); }
  public static string TextOf(IntPtr h) { var sb = new StringBuilder(512); SendMessageBuf(h, 0x000D, (IntPtr)512, sb); return sb.ToString(); }
  public static IntPtr FindByClass(string cls) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => { if (ClassOf(h) == cls) { found = h; return false; } return true; }, IntPtr.Zero);
    return found;
  }
  public static IntPtr FindDialogByOwner(IntPtr owner) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => {
      if (IsWindowVisible(h) && ClassOf(h) == "#32770" && GetWindow(h, 4) == owner) { found = h; return false; }
      return true;
    }, IntPtr.Zero);
    return found;
  }
  public static int ChildCount(IntPtr parent) {
    int n = 0;
    EnumChildWindows(parent, (h, l) => { n++; return true; }, IntPtr.Zero);
    return n;
  }
  public static bool Alive(IntPtr h) {
    IntPtr res;
    return SendMessageTimeout(h, 0, IntPtr.Zero, IntPtr.Zero, 2, 1500, out res) != IntPtr.Zero;
  }
  public static int TrayIconRect(IntPtr tray, out RECT r) {
    var id = new NOTIFYICONIDENTIFIER();
    id.cbSize = (uint)Marshal.SizeOf(typeof(NOTIFYICONIDENTIFIER));
    id.hWnd = tray; id.uID = 1; id.guidItem = Guid.Empty;
    return Shell_NotifyIconGetRect(ref id, out r);
  }
}
'@

$projectDir = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $projectDir 'Release\LanguageOSD.exe'
if (-not (Test-Path $exe)) { $exe = Join-Path $projectDir 'build\Release\LanguageOSD.exe' }
if (-not (Test-Path $exe)) { $exe = Join-Path (Split-Path $PSScriptRoot -Parent) 'LanguageOSD\build\Release\LanguageOSD.exe' }
$temp = Join-Path $env:TEMP 'LanguageOSD-char-test'
New-Item -ItemType Directory -Force -Path $temp | Out-Null
$script:pass = 0; $script:fail = 0
function Check([string]$name, [bool]$cond, [string]$detail = '') {
    if ($cond) { $script:pass++; Write-Host "PASS  $name  $detail" }
    else { $script:fail++; Write-Host "FAIL  $name  $detail" -ForegroundColor Red }
}
function Info([string]$msg) { Write-Host "INFO  $msg" -ForegroundColor DarkGray }
function Section([string]$t) { Write-Host "`n=== $t ===" -ForegroundColor Cyan }
function Wait-Class([string]$cls, [int]$timeoutMs = 4000) {
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $timeoutMs) {
        $h = [W]::FindByClass($cls)
        if ($h -ne [IntPtr]::Zero) { return $h }
        Start-Sleep -Milliseconds 50
    }
    return [IntPtr]::Zero
}
function Wait-Gone([IntPtr]$h, [int]$timeoutMs = 3000) {
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $timeoutMs) {
        if (-not [W]::IsWindow($h)) { return $true }
        Start-Sleep -Milliseconds 40
    }
    return (-not [W]::IsWindow($h))
}
function Alpha([IntPtr]$h) {
    $cr = [uint32]0; $al = [byte]0; $fl = [uint32]0
    [void][W]::GetLayeredWindowAttributes($h, [ref]$cr, [ref]$al, [ref]$fl)
    return [int]$al
}
function Rect([IntPtr]$h) {
    $r = New-Object W+RECT
    [void][W]::GetWindowRect($h, [ref]$r)
    return $r
}
function RectStr($r) { return "$($r.Left),$($r.Top) $($r.Right - $r.Left)x$($r.Bottom - $r.Top)" }
function EditVal([IntPtr]$s, [int]$id) { return [W]::TextOf([W]::GetDlgItem($s, $id)) }
function UData([IntPtr]$h) { return [W]::GetWindowLongPtr($h, -21).ToInt64() }
function ClickCmd([IntPtr]$parent, [int]$id) {
    [void][W]::PostMessage($parent, 0x0111, [IntPtr]$id, [IntPtr]::Zero)
}
function ClickPicker([IntPtr]$picker, [int]$x, [int]$y) {
    $lp = [IntPtr](($y -shl 16) -bor $x)
    [void][W]::PostMessage($picker, 0x0201, [IntPtr]1, $lp)
    Start-Sleep -Milliseconds 70
    [void][W]::PostMessage($picker, 0x0202, [IntPtr]0, $lp)
    Start-Sleep -Milliseconds 220
}
function SetEdit([IntPtr]$s, [int]$id, [string]$text) {
    [void][W]::SendMessageText([W]::GetDlgItem($s, $id), 0x000C, [IntPtr]::Zero, $text)
    Start-Sleep -Milliseconds 200
}
function GetReg {
    if (-not (Test-Path 'HKCU:\Software\LanguageOSD')) { return $null }
    return Get-ItemProperty 'HKCU:\Software\LanguageOSD'
}
function ExpOsdPos($wa, [int]$loc) {
    $w = 360; $h = 120
    $x = $wa.Left + 10; $y = $wa.Top + 10
    switch ($loc) {
        0 { }
        1 { $x = $wa.Left + [int](($wa.Width - $w) / 2) + 10; $y = $wa.Top + 10 }
        2 { $x = $wa.Left + $wa.Width - $w + 10; $y = $wa.Top + 10 }
        3 { $x = $wa.Left + 10; $y = $wa.Top + [int](($wa.Height - $h) / 2) + 10 }
        4 { $x = $wa.Left + [int](($wa.Width - $w) / 2) + 10; $y = $wa.Top + [int](($wa.Height - $h) / 2) + 10 }
        5 { $x = $wa.Left + $wa.Width - $w + 10; $y = $wa.Top + [int](($wa.Height - $h) / 2) + 10 }
        6 { $x = $wa.Left + 10; $y = $wa.Top + $wa.Height - $h + 10 }
        7 { $x = $wa.Left + [int](($wa.Width - $w) / 2) + 10; $y = $wa.Top + $wa.Height - $h + 10 }
        8 { $x = $wa.Left + $wa.Width - $w + 10; $y = $wa.Top + $wa.Height - $h + 10 }
    }
    return @{ L = $x; T = $y }
}
function OsdAt([IntPtr]$osd, [int]$loc) {
    $r = Rect $osd
    foreach ($sc in [System.Windows.Forms.Screen]::AllScreens) {
        $exp = ExpOsdPos $sc.WorkingArea $loc
        if ($r.Left -eq $exp.L -and $r.Top -eq $exp.T) { return $sc.DeviceName }
    }
    return ''
}
function OsdAtDev([IntPtr]$osd, [int]$loc, [string]$dev) {
    foreach ($sc in [System.Windows.Forms.Screen]::AllScreens) {
        if ($sc.DeviceName -eq $dev) {
            $exp = ExpOsdPos $sc.WorkingArea $loc
            $r = Rect $osd
            return ($r.Left -eq $exp.L -and $r.Top -eq $exp.T)
        }
    }
    return $false
}
function Save-WindowShot([IntPtr]$hwnd, [string]$path) {
    [void][W]::SetWindowPos($hwnd, [IntPtr](-1), 0, 0, 0, 0, 0x13)
    [void][W]::SetForegroundWindow($hwnd)
    Start-Sleep -Milliseconds 450
    $r = Rect $hwnd
    $w = $r.Right - $r.Left; $h = $r.Bottom - $r.Top
    $bmp = New-Object System.Drawing.Bitmap($w, $h)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($r.Left, $r.Top, 0, 0, (New-Object System.Drawing.Size($w, $h)))
    $g.Dispose()
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    [void][W]::SetWindowPos($hwnd, [IntPtr](-2), 0, 0, 0, 0, 0x13)
}
function HotkeyOsd {
    [W]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero)
    [W]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero)
    [W]::keybd_event(0x4F, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 40
    [W]::keybd_event(0x4F, 0, 2, [UIntPtr]::Zero)
    [W]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
    [W]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero)
}
function Wait-OsdHidden([int]$timeoutMs) {
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $timeoutMs) {
        if (-not [W]::IsWindowVisible($script:osd)) { return $sw.ElapsedMilliseconds }
        Start-Sleep -Milliseconds 30
    }
    return -1
}
function Open-Settings([IntPtr]$tray) {
    ClickCmd $tray 1003
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $s = [IntPtr]::Zero
    while ($sw.ElapsedMilliseconds -lt 4000) {
        $cand = [W]::FindByClass('LanguageOSD_Settings')
        if ($cand -ne [IntPtr]::Zero -and [W]::IsWindowVisible($cand)) { $s = $cand; break }
        Start-Sleep -Milliseconds 50
    }
    if ($s -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 550
        $scr = [System.Windows.Forms.Screen]::FromHandle($s)
        $script:sdev = $scr.DeviceName
        $script:swa = $scr.WorkingArea
    }
    return $s
}

# ---------------------------------------------------------------
Get-Process LanguageOSD -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 700
Remove-Item 'HKCU:\Software\LanguageOSD' -Recurse -Force -ErrorAction SilentlyContinue
[void][W]::SetCursorPos(2560, 700)

Section 'A. Fresh launch, logo, tray icon, no startup flash'
$p = Start-Process $exe -PassThru
$tray = Wait-Class 'LanguageOSD_Tray' 5000
$osd = Wait-Class 'LanguageOSD_OSD' 2000
$script:osd = $osd
# Watch the first moments after the window is created: the OSD must never flash.
$sawOsdFlash = $false
$observe = [System.Diagnostics.Stopwatch]::StartNew()
while ($observe.ElapsedMilliseconds -lt 1500) {
    if ([W]::IsWindowVisible($osd)) { $sawOsdFlash = $true; break }
    Start-Sleep -Milliseconds 15
}
Start-Sleep -Milliseconds 600
Check 'tray window created' ($tray -ne [IntPtr]::Zero) "hwnd=$tray"
Check 'OSD window created hidden (no startup flash)' ($osd -ne [IntPtr]::Zero -and -not $sawOsdFlash -and -not [W]::IsWindowVisible($osd))
Check 'process alive & responsive' ($p.HasExited -eq $false -and [W]::Alive($tray))
$trayClsIcon = [W]::GetClassLongPtr($tray, -14)
Check 'tray window class has app logo icon' ($trayClsIcon -ne [IntPtr]::Zero) "hicon=$trayClsIcon"
$r = New-Object W+RECT
$hr = [W]::TrayIconRect($tray, [ref]$r)
Check 'notification-area icon registered with shell' (($hr -eq 0 -or $hr -eq 1) -and $r.Right -gt $r.Left -and $r.Bottom -gt $r.Top) ("hr=0x{0:X8} rect={1}" -f $hr, (RectStr $r))
$exeIcon = [System.Drawing.Icon]::ExtractAssociatedIcon($exe)
Check 'exe embeds custom application icon' ($exeIcon -ne $null -and $exeIcon.Width -ge 32) "extracted=$($exeIcon.Width)x$($exeIcon.Height)"
Check 'no registry key written before user saves' ((GetReg) -eq $null)

# Pause polling-driven detection so timing measurements are not disturbed by real desktop activity.
ClickCmd $tray 1001
Start-Sleep -Milliseconds 200

Section 'B. Global hotkey Ctrl+Alt+O shows OSD then fades'
$tk = [System.Diagnostics.Stopwatch]::StartNew()
HotkeyOsd
Start-Sleep -Milliseconds 240
Check 'hotkey shows OSD' ([W]::IsWindowVisible($osd))
Check 'OSD uses configured opacity alpha (90% -> 229)' ((Alpha $osd) -eq 229) "alpha=$(Alpha $osd)"
$locDev = OsdAt $osd 4
Check 'OSD centered on active monitor work area' ($locDev -ne '') "rect=$(RectStr (Rect $osd)) screen=$locDev"
[void](Wait-OsdHidden 2600)
$totalMs = $tk.ElapsedMilliseconds
Check 'OSD auto-hides after hotkey duration (1 s) + fade' ($totalMs -ge 1150 -and $totalMs -le 2500) "hidden at total ${totalMs}ms"
Check 'process still responsive after OSD fade' ([W]::Alive($tray))

Section 'C. Settings panel loads with initialized controls and icons'
$s = Open-Settings $tray
Check 'settings window opened' ($s -ne [IntPtr]::Zero -and [W]::IsWindowVisible($s))
Check 'settings window responsive (no hang/crash)' ([W]::Alive($s))
$cc = [W]::ChildCount($s)
Check 'all 35 child controls created' ($cc -eq 35) "children=$cc"
Check 'switch-app display option exists and is off by default' ([W]::GetDlgItem($s, 2023) -ne [IntPtr]::Zero -and [W]::SendMessage([W]::GetDlgItem($s, 2023), 0x00F0, [IntPtr]0, [IntPtr]0).ToInt64() -eq 0)
Check 'window switch time loaded' ((EditVal $s 2001) -eq '2000') "val=$(EditVal $s 2001)"
Check 'hotkey time loaded' ((EditVal $s 2003) -eq '1000') "val=$(EditVal $s 2003)"
Check 'poll interval loaded' ((EditVal $s 2005) -eq '120') "val=$(EditVal $s 2005)"
Check 'opacity loaded' ((EditVal $s 2008) -eq '90') "val=$(EditVal $s 2008)"
Check 'font size loaded' ((EditVal $s 2009) -eq '40') "val=$(EditVal $s 2009)"
Check 'background hex label loaded' ((EditVal $s 2012) -eq '#2D2D2D') "val=$(EditVal $s 2012)"
Check 'text color hex label loaded' ((EditVal $s 2015) -eq '#FFFFFF') "val=$(EditVal $s 2015)"
Check 'slider position initialized' ((UData ([W]::GetDlgItem($s, 2007))) -eq 90) "val=$(UData ([W]::GetDlgItem($s, 2007)))"
Check 'position picker initialized to Center' ((UData ([W]::GetDlgItem($s, 2018))) -eq 4) "val=$(UData ([W]::GetDlgItem($s, 2018)))"
Check 'swatches initialized' ((UData ([W]::GetDlgItem($s, 2011))) -eq 0x2D2D2D -and (UData ([W]::GetDlgItem($s, 2014))) -eq 0xFFFFFF)
Check 'settings window exposes logo icon (large + small)' (([W]::GetClassLongPtr($s, -14) -ne [IntPtr]::Zero) -and ([W]::GetClassLongPtr($s, -34) -ne [IntPtr]::Zero))
Check 'live preview OSD visible while settings open' ([W]::IsWindowVisible($osd))
Check 'live preview uses configured opacity' ((Alpha $osd) -eq 229) "alpha=$(Alpha $osd)"
$swa = $script:swa
$sr = Rect $s
Check 'settings window fits inside its monitor work area' ($sr.Left -ge $swa.Left -and $sr.Top -ge $swa.Top -and $sr.Right -le $swa.Right -and $sr.Bottom -le $swa.Bottom) "$(RectStr $sr) work=$($swa.Left),$($swa.Top) $($swa.Width)x$($swa.Height)"
Check 'live preview centered on settings monitor' (OsdAtDev $osd 4 $script:sdev) "rect=$(RectStr (Rect $osd)) screen=$script:sdev"
Save-WindowShot $s "$temp\final_settings_default.png"

Section 'D. Live preview editing, picker, slider, spinner, color dialog'
SetEdit $s 2001 '3500'
Check 'edit accepts typed window-switch time' ((EditVal $s 2001) -eq '3500') "val=$(EditVal $s 2001)"
SetEdit $s 2008 '55'
Check 'opacity edit live-updates slider' ((UData ([W]::GetDlgItem($s, 2007))) -eq 55) "slider=$(UData ([W]::GetDlgItem($s, 2007)))"
Check 'opacity edit live-updates OSD preview alpha' ((Alpha $osd) -eq 140) "alpha=$(Alpha $osd)"
SetEdit $s 2009 '64'
$picker = [W]::GetDlgItem($s, 2018)
ClickPicker $picker 135 88   # bottom-right (index 8)
Check 'picker click changes selection to Bottom-right' ((UData $picker) -eq 8) "val=$(UData $picker)"
Check 'live preview moves OSD to bottom-right' (OsdAtDev $osd 8 $script:sdev) "rect=$(RectStr (Rect $osd))"
$slider = [W]::GetDlgItem($s, 2007)
[void][W]::PostMessage($slider, 0x0100, [IntPtr]0x25, [IntPtr]0)   # VK_LEFT
Start-Sleep -Milliseconds 220
Check 'slider keyboard step updates value to 54' ((UData $slider) -eq 54) "val=$(UData $slider)"
Check 'slider keyboard step updates alpha to 137' ((Alpha $osd) -eq 137) "alpha=$(Alpha $osd)"
Check 'slider keyboard step syncs opacity edit' ((EditVal $s 2008) -eq '54') "val=$(EditVal $s 2008)"
# Spinner arrow click (synchronous sends to the up-down control)
$spin = [W]::GetDlgItem($s, 2002)
$lpSpin = [IntPtr]((4 -shl 16) -bor 9)
[void][W]::SendMessage($spin, 0x0201, [IntPtr]1, $lpSpin)
Start-Sleep -Milliseconds 60
[void][W]::SendMessage($spin, 0x0202, [IntPtr]0, $lpSpin)
Start-Sleep -Milliseconds 300
$showAfterSpin = EditVal $s 2001
Check 'spinner up arrow increments typed value (3500 -> 3501)' ($showAfterSpin -eq '3501') "val=$showAfterSpin"
[void][W]::SendMessage($spin, 0x0201, [IntPtr]1, [IntPtr]((20 -shl 16) -bor 9))
Start-Sleep -Milliseconds 60
[void][W]::SendMessage($spin, 0x0202, [IntPtr]0, [IntPtr]((20 -shl 16) -bor 9))
Start-Sleep -Milliseconds 300
$showAfterDown = EditVal $s 2001
Check 'spinner down arrow decrements value (3501 -> 3500)' ($showAfterDown -eq '3500') "val=$showAfterDown"
# Checkbox
$chk = [W]::GetDlgItem($s, 2017)
[void][W]::PostMessage($chk, 0x00F1, [IntPtr]0, [IntPtr]0)
[void][W]::PostMessage($chk, 0x00F5, [IntPtr]0, [IntPtr]0)
Start-Sleep -Milliseconds 180
$chkState = [W]::SendMessage($chk, 0x00F0, [IntPtr]0, [IntPtr]0).ToInt64()
[void][W]::PostMessage($chk, 0x00F5, [IntPtr]0, [IntPtr]0)
Start-Sleep -Milliseconds 180
Check 'checkbox toggles and back' ($chkState -eq 1) "checked=$chkState"
# Color dialog opens/closes cleanly
$bgBtn = [W]::GetDlgItem($s, 2013)
[void][W]::PostMessage($s, 0x0111, [IntPtr]2013, $bgBtn)
$dlg = [IntPtr]::Zero
$sw = [System.Diagnostics.Stopwatch]::StartNew()
while ($sw.ElapsedMilliseconds -lt 2500 -and $dlg -eq [IntPtr]::Zero) {
    $dlg = [W]::FindDialogByOwner($s)
    if ($dlg -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 50 }
}
Check 'Choose color opens standard color dialog' ($dlg -ne [IntPtr]::Zero)
if ($dlg -ne [IntPtr]::Zero) { [void][W]::PostMessage($dlg, 0x0010, [IntPtr]0, [IntPtr]0) }
$sw.Restart()
while ($sw.ElapsedMilliseconds -lt 2500 -and [W]::FindDialogByOwner($s) -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 50 }
Start-Sleep -Milliseconds 300
Check 'closing color dialog returns to live settings window' ([W]::Alive($s) -and [W]::IsWindowVisible($s))
Check 'cancelled color dialog leaves colors unchanged' ((EditVal $s 2012) -eq '#2D2D2D' -and (EditVal $s 2015) -eq '#FFFFFF')

Section 'E. Resize, maximize, minimize/restore do not break layout'
$swa = $script:swa
[void][W]::MoveWindow($s, $swa.Left + 100, $swa.Top + 80, 760, 820, $true)
Start-Sleep -Milliseconds 400
Check 'after enlarge: alive, responsive, all controls' ([W]::Alive($s) -and [W]::ChildCount($s) -eq 35)
$rBig = Rect $s
Check 'window took new enlarged size' (($rBig.Right - $rBig.Left) -ge 700 -and ($rBig.Bottom - $rBig.Top) -ge 780) (RectStr $rBig)
Save-WindowShot $s "$temp\final_settings_large.png"
$mmi = [System.Runtime.InteropServices.Marshal]::AllocHGlobal(40)
[void][W]::SendMessage($s, 0x0024, [IntPtr]0, $mmi)
$minX = [System.Runtime.InteropServices.Marshal]::ReadInt32($mmi, 24)
$minY = [System.Runtime.InteropServices.Marshal]::ReadInt32($mmi, 28)
$maxX = [System.Runtime.InteropServices.Marshal]::ReadInt32($mmi, 32)
$maxY = [System.Runtime.InteropServices.Marshal]::ReadInt32($mmi, 36)
[System.Runtime.InteropServices.Marshal]::FreeHGlobal($mmi)
Check 'minimum tracking size enforced via WM_GETMINMAXINFO' ($minX -ge 520 -and $minY -ge 680) "minTrack=${minX}x${minY}"
Check 'maximum tracking size capped for professional layout' ($maxX -gt $minX -and $maxY -gt $minY -and $maxX -le 1010 -and $maxY -le 1035) "maxTrack=${maxX}x${maxY}"
[void][W]::MoveWindow($s, $swa.Left + 150, $swa.Top + 100, $minX, $minY, $true)
Start-Sleep -Milliseconds 350
Check 'at minimum size: alive and controls intact' ([W]::Alive($s) -and [W]::ChildCount($s) -eq 35)
[void][W]::MoveWindow($s, $swa.Left + 60, $swa.Top + 40, $maxX, $maxY, $true)
Start-Sleep -Milliseconds 450
$okBtn = [W]::GetDlgItem($s, 2020)
$okR = Rect $okBtn
Check 'at maximum size: alive, responsive, OK button visible' ([W]::Alive($s) -and [W]::ChildCount($s) -eq 35 -and $okR.Left -ge $swa.Left -and $okR.Top -ge $swa.Top -and $okR.Right -le $swa.Right -and $okR.Bottom -le $swa.Bottom) "ok=$(RectStr $okR)"
Save-WindowShot $s "$temp\final_settings_max.png"
[void][W]::ShowWindow($s, 6)  # SW_MINIMIZE
Start-Sleep -Milliseconds 300
Check 'settings minimized' ([W]::IsIconic($s))
ClickCmd $tray 1003
Start-Sleep -Milliseconds 500
Check 'tray Settings command restores minimized window (no duplicate)' ([W]::Alive($s) -and -not [W]::IsIconic($s) -and [W]::FindByClass('LanguageOSD_Settings') -eq $s)
Save-WindowShot $s "$temp\final_settings_after_edit.png"

Section 'F. Reset to defaults (live only), then Cancel reverts pending changes'
ClickCmd $s 2022
Start-Sleep -Milliseconds 400
Check 'Reset restores default values in controls' ((EditVal $s 2001) -eq '2000' -and (EditVal $s 2003) -eq '1000' -and (EditVal $s 2005) -eq '120' -and (EditVal $s 2008) -eq '90' -and (EditVal $s 2009) -eq '40') "show=$(EditVal $s 2001) hot=$(EditVal $s 2003) poll=$(EditVal $s 2005) op=$(EditVal $s 2008) font=$(EditVal $s 2009)"
Check 'Reset restores picker/slider to defaults' ((UData ([W]::GetDlgItem($s, 2018))) -eq 4 -and (UData ([W]::GetDlgItem($s, 2007))) -eq 90)
Check 'Reset live preview returns to center + 90% opacity' ((Alpha $osd) -eq 229 -and (OsdAtDev $osd 4 $script:sdev)) "alpha=$(Alpha $osd) rect=$(RectStr (Rect $osd))"
SetEdit $s 2008 '50'
ClickPicker ([W]::GetDlgItem($s, 2018)) 32 23   # top-left
Check 'pending changes update live preview before cancel' ((Alpha $osd) -eq 127 -and (OsdAtDev $osd 0 $script:sdev)) "alpha=$(Alpha $osd) rect=$(RectStr (Rect $osd))"
ClickCmd $s 2021
$gone = Wait-Gone $s 3000
Check 'Cancel closes settings window' $gone
Check 'Cancel hides preview OSD and keeps app responsive' (-not [W]::IsWindowVisible($osd) -and [W]::Alive($tray))
Check 'Cancel does not write registry' ((GetReg) -eq $null)
$s = Open-Settings $tray
Check 'reopened after Cancel: defaults restored' ((EditVal $s 2008) -eq '90' -and (UData ([W]::GetDlgItem($s, 2018))) -eq 4 -and (EditVal $s 2001) -eq '2000') "op=$(EditVal $s 2008) loc=$(UData ([W]::GetDlgItem($s, 2018))) show=$(EditVal $s 2001)"
Check 'reopened after Cancel: preview back at center 90%' ((Alpha $osd) -eq 229 -and (OsdAtDev $osd 4 $script:sdev)) "alpha=$(Alpha $osd) rect=$(RectStr (Rect $osd))"
Check 'reopened after Cancel: all controls intact' ([W]::ChildCount($s) -eq 35 -and [W]::Alive($s))

Section 'G. Apply persists, Cancel after Apply reverts to applied snapshot'
SetEdit $s 2001 '3333'
SetEdit $s 2003 '1500'
SetEdit $s 2005 '250'
SetEdit $s 2009 '64'
SetEdit $s 2008 '60'
ClickPicker ([W]::GetDlgItem($s, 2018)) 135 23   # top-right (index 2)
$chkApply = [W]::GetDlgItem($s, 2017)
if ([W]::SendMessage($chkApply, 0x00F0, [IntPtr]0, [IntPtr]0).ToInt64() -ne 1) { [void][W]::PostMessage($chkApply, 0x00F5, [IntPtr]0, [IntPtr]0); Start-Sleep -Milliseconds 200 }
$appSwitchApply = [W]::GetDlgItem($s, 2023)
if ([W]::SendMessage($appSwitchApply, 0x00F0, [IntPtr]0, [IntPtr]0).ToInt64() -ne 1) { [void][W]::PostMessage($appSwitchApply, 0x00F5, [IntPtr]0, [IntPtr]0); Start-Sleep -Milliseconds 200 }
Check 'preview at top-right, 60% opacity' ((OsdAtDev $osd 2 $script:sdev) -and (Alpha $osd) -eq 153) "rect=$(RectStr (Rect $osd)) alpha=$(Alpha $osd)"
ClickCmd $s 2019   # Apply
Start-Sleep -Milliseconds 550
$reg = GetReg
Check 'Apply writes all settings to registry' ($reg -ne $null -and $reg.AutoDisplayMs -eq 3333 -and $reg.HotkeyDisplayMs -eq 1500 -and $reg.PollIntervalMs -eq 250 -and $reg.FontSize -eq 64 -and $reg.Opacity -eq 60 -and $reg.Location -eq 2 -and $reg.PauseOnStartup -eq 1 -and $reg.ShowOnAppSwitch -eq 1) "Auto=$($reg.AutoDisplayMs) Hot=$($reg.HotkeyDisplayMs) Poll=$($reg.PollIntervalMs) Font=$($reg.FontSize) Opacity=$($reg.Opacity) Loc=$($reg.Location) AppSwitch=$($reg.ShowOnAppSwitch)"
Check 'Apply keeps settings window open and preview visible' ([W]::IsWindowVisible($s) -and [W]::IsWindowVisible($osd))
SetEdit $s 2008 '33'
ClickPicker ([W]::GetDlgItem($s, 2018)) 32 88   # bottom-left (index 6)
SetEdit $s 2001 '4500'
Check 'post-Apply edits preview live (33% -> alpha 84, bottom-left)' ((Alpha $osd) -eq 84 -and (OsdAtDev $osd 6 $script:sdev)) "alpha=$(Alpha $osd) rect=$(RectStr (Rect $osd))"
ClickCmd $s 2021
Check 'Cancel after Apply closes window' (Wait-Gone $s 3000)
$reg = GetReg
Check 'Cancel after Apply leaves applied registry intact' ($reg.AutoDisplayMs -eq 3333 -and $reg.Opacity -eq 60 -and $reg.Location -eq 2 -and $reg.HotkeyDisplayMs -eq 1500 -and $reg.FontSize -eq 64) "Auto=$($reg.AutoDisplayMs) Opacity=$($reg.Opacity) Loc=$($reg.Location)"
$s = Open-Settings $tray
Check 'reopen after Apply+Cancel shows applied snapshot' ((EditVal $s 2001) -eq '3333' -and (EditVal $s 2003) -eq '1500' -and (EditVal $s 2005) -eq '250' -and (EditVal $s 2009) -eq '64' -and (EditVal $s 2008) -eq '60' -and (UData ([W]::GetDlgItem($s, 2018))) -eq 2 -and [W]::SendMessage([W]::GetDlgItem($s, 2023), 0x00F0, [IntPtr]0, [IntPtr]0).ToInt64() -eq 1) "show=$(EditVal $s 2001) hot=$(EditVal $s 2003) poll=$(EditVal $s 2005) font=$(EditVal $s 2009) opacity=$(EditVal $s 2008) loc=$(UData ([W]::GetDlgItem($s, 2018)))"
Check 'reopen after Apply+Cancel previews applied settings' ((Alpha $osd) -eq 153 -and (OsdAtDev $osd 2 $script:sdev)) "alpha=$(Alpha $osd) rect=$(RectStr (Rect $osd))"
Save-WindowShot $s "$temp\final_settings_applied.png"
SetEdit $s 2008 '44'
[void][W]::PostMessage($s, 0x0010, [IntPtr]0, [IntPtr]0)  # WM_CLOSE
Check 'title-bar Close (WM_CLOSE) closes window' (Wait-Gone $s 3000)
Check 'WM_CLOSE reverts live edits, preview hidden' (-not [W]::IsWindowVisible($osd) -and (GetReg).Opacity -eq 60) "regOpacity=$((GetReg).Opacity)"
$s = Open-Settings $tray
Check 'third open in a row loads correctly (60%, top-right)' ((EditVal $s 2008) -eq '60' -and (Alpha $osd) -eq 153 -and (OsdAtDev $osd 2 $script:sdev)) "op=$(EditVal $s 2008) alpha=$(Alpha $osd)"
ClickCmd $s 2020   # OK
Check 'OK closes settings window' (Wait-Gone $s 3000)
Check 'OK hides preview, app stays responsive, registry unchanged' (-not [W]::IsWindowVisible($osd) -and [W]::Alive($tray) -and (GetReg).Opacity -eq 60)

Section 'H. Relaunch restores saved settings end-to-end'
ClickCmd $tray 1002   # Exit
$exited = $p.WaitForExit(4000)
Check 'Exit tray command terminates cleanly' $exited
Start-Sleep -Milliseconds 600
$p = Start-Process $exe -PassThru
$tray = Wait-Class 'LanguageOSD_Tray' 5000
$osd = Wait-Class 'LanguageOSD_OSD' 2000
$script:osd = $osd
Start-Sleep -Seconds 4
Check 'relaunch: no startup OSD flash' ($tray -ne [IntPtr]::Zero -and -not [W]::IsWindowVisible($osd) -and [W]::Alive($tray))
$tk = [System.Diagnostics.Stopwatch]::StartNew()
HotkeyOsd
Start-Sleep -Milliseconds 300
$locDev = OsdAt $osd 2
Check 'relaunch: hotkey OSD uses saved top-right location & 60% alpha' ([W]::IsWindowVisible($osd) -and $locDev -ne '' -and (Alpha $osd) -eq 153) "rect=$(RectStr (Rect $osd)) alpha=$(Alpha $osd) screen=$locDev"
[void](Wait-OsdHidden 3000)
$totalMs = $tk.ElapsedMilliseconds
Check 'relaunch: hotkey OSD uses saved 1500 ms duration before fading out' ($totalMs -ge 1700 -and $totalMs -le 2900) "hidden at total ${totalMs}ms (expected ~1800-2100ms)"
$s = Open-Settings $tray
Check 'relaunch: settings panel loads saved values' ((EditVal $s 2001) -eq '3333' -and (EditVal $s 2003) -eq '1500' -and (EditVal $s 2005) -eq '250' -and (EditVal $s 2009) -eq '64' -and (EditVal $s 2008) -eq '60' -and (UData ([W]::GetDlgItem($s, 2018))) -eq 2 -and [W]::SendMessage([W]::GetDlgItem($s, 2023), 0x00F0, [IntPtr]0, [IntPtr]0).ToInt64() -eq 1) "show=$(EditVal $s 2001) hot=$(EditVal $s 2003) poll=$(EditVal $s 2005) font=$(EditVal $s 2009) op=$(EditVal $s 2008) loc=$(UData ([W]::GetDlgItem($s, 2018)))"
Check 'relaunch: preview matches saved location/opacity' ((OsdAtDev $osd 2 $script:sdev) -and (Alpha $osd) -eq 153) "rect=$(RectStr (Rect $osd)) alpha=$(Alpha $osd)"

Section 'I. Reset + OK saves defaults; tray duration presets work'
ClickCmd $s 2022
Start-Sleep -Milliseconds 350
ClickCmd $s 2020
$closed = Wait-Gone $s 3000
Start-Sleep -Milliseconds 250
$reg = GetReg
Check 'Reset+OK closes and writes defaults to registry' ($closed -and $reg.AutoDisplayMs -eq 2000 -and $reg.HotkeyDisplayMs -eq 1000 -and $reg.PollIntervalMs -eq 120 -and $reg.FontSize -eq 40 -and $reg.Opacity -eq 90 -and $reg.Location -eq 4 -and $reg.ShowOnAppSwitch -eq 0) "Auto=$($reg.AutoDisplayMs) Hot=$($reg.HotkeyDisplayMs) Font=$($reg.FontSize) Op=$($reg.Opacity) Loc=$($reg.Location) AppSwitch=$($reg.ShowOnAppSwitch)"
ClickCmd $tray 1100   # 1 second preset
Start-Sleep -Milliseconds 350
Check 'tray duration preset (1 s) updates registry' ((GetReg).AutoDisplayMs -eq 1000) "Auto=$((GetReg).AutoDisplayMs)"
ClickCmd $tray 1004   # Show current language
Start-Sleep -Milliseconds 280
Check 'tray Show current language shows OSD center/90%' ([W]::IsWindowVisible($osd) -and (OsdAt $osd 4) -ne '' -and (Alpha $osd) -eq 229) "rect=$(RectStr (Rect $osd)) alpha=$(Alpha $osd)"
$hidMs = Wait-OsdHidden 2400
Check 'tray-triggered OSD hides during 1 s preset' ($hidMs -ge 300 -and $hidMs -le 1800) "additional wait ${hidMs}ms"
$s = Open-Settings $tray
Check 'settings panel reflects tray preset (1000 ms)' ((EditVal $s 2001) -eq '1000') "val=$(EditVal $s 2001)"
ClickCmd $s 2021
[void](Wait-Gone $s 3000)

Section 'J. Explorer restart (TaskbarCreated) re-registers tray icon'
$msgId = [W]::RegisterWindowMessage('TaskbarCreated')
[void][W]::PostMessage($tray, $msgId, [IntPtr]0, [IntPtr]0)
Start-Sleep -Milliseconds 500
$hr = [W]::TrayIconRect($tray, [ref]$r)
Check 'tray icon still registered after TaskbarCreated' (($hr -eq 0 -or $hr -eq 1) -and $r.Right -gt $r.Left -and $r.Bottom -gt $r.Top -and [W]::Alive($tray)) ("hr=0x{0:X8} rect={1}" -f $hr, (RectStr $r))

Section 'K. Black color (#000000) persists across restart'
ClickCmd $tray 1002
[void]$p.WaitForExit(4000)
Start-Sleep -Milliseconds 600
Set-ItemProperty 'HKCU:\Software\LanguageOSD' -Name 'BgColor' -Value 0 -Type DWord
Set-ItemProperty 'HKCU:\Software\LanguageOSD' -Name 'FontColor' -Value 65280 -Type DWord
Set-ItemProperty 'HKCU:\Software\LanguageOSD' -Name 'ShowOnAppSwitch' -Value 1 -Type DWord
$p = Start-Process $exe -PassThru
$tray = Wait-Class 'LanguageOSD_Tray' 5000
$osd = Wait-Class 'LanguageOSD_OSD' 2000
Start-Sleep -Seconds 3
$s = Open-Settings $tray
Check 'settings opened for custom color load' ([W]::Alive($s) -and [W]::ChildCount($s) -eq 35)
Check 'black background loaded from registry as #000000' ((EditVal $s 2012) -eq '#000000') "val=$(EditVal $s 2012)"
Check 'black swatch retains COLORREF 0 (not overwritten by default)' ((UData ([W]::GetDlgItem($s, 2011))) -eq 0) "udata=$(UData ([W]::GetDlgItem($s, 2011)))"
Check 'custom green text color loaded as #00FF00' ((EditVal $s 2015) -eq '#00FF00') "val=$(EditVal $s 2015)"
Check 'saved ShowOnAppSwitch registry value restored' ([W]::SendMessage([W]::GetDlgItem($s, 2023), 0x00F0, [IntPtr]0, [IntPtr]0).ToInt64() -eq 1)
Save-WindowShot $s "$temp\final_settings_black.png"
ClickCmd $s 2020
[void](Wait-Gone $s 3000)
Check 'process healthy after black-color round trip' ([W]::Alive($tray))

# Cleanup
ClickCmd $tray 1002
[void]$p.WaitForExit(4000)
Get-Process LanguageOSD -ErrorAction SilentlyContinue | Stop-Process -Force
Remove-Item 'HKCU:\Software\LanguageOSD' -Recurse -Force -ErrorAction SilentlyContinue
Write-Host "`n============================================="
Write-Host "RESULT: PASS=$script:pass  FAIL=$script:fail"
Write-Host "============================================="
if ($script:fail -gt 0) { exit 1 } else { exit 0 }

