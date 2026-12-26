# Drags the groove out of the real window and drops it on another program, the way you would drop it into Live.
# (A hit goes the same way, but needs a sound device to exist first, and build machines have none.)
param([string]$App)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class M {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int z, uint f);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  public struct R { public int L, T, Rt, B; }
}
'@
[void][M]::SetProcessDPIAware()
Remove-Item drop.txt -ErrorAction SilentlyContinue
$target = @'
Add-Type -AssemblyName System.Windows.Forms
$f = New-Object System.Windows.Forms.Form; $f.Text = 'target'; $f.StartPosition = 'Manual'; $f.Location = New-Object System.Drawing.Point 800, 60; $f.Size = New-Object System.Drawing.Size 215, 600; $f.TopMost = $true; $f.AllowDrop = $true
$f.Add_DragEnter({ $_.Effect = 'Copy'; Add-Content drop.txt 'entered' }); $f.Add_DragDrop({ $_.Data.GetData('FileDrop') | ForEach-Object { Add-Content drop.txt "dropped $_ $((Get-Item $_).Length)" } })
[System.Windows.Forms.Application]::Run($f)
'@
Set-Content target.ps1 $target
$source = @'
Add-Type -AssemblyName System.Windows.Forms
$f = New-Object System.Windows.Forms.Form; $f.Text = 'source'; $f.StartPosition = 'Manual'; $f.Location = New-Object System.Drawing.Point 500, 590; $f.Size = New-Object System.Drawing.Size 215, 110; $f.TopMost = $true
$f.Add_MouseDown({ $d = New-Object System.Windows.Forms.DataObject; $l = New-Object System.Collections.Specialized.StringCollection; [void]$l.Add("$PWD\source.ps1"); $d.SetFileDropList($l); [void]$f.DoDragDrop($d, 'Copy') })
[System.Windows.Forms.Application]::Run($f)
'@
Set-Content source.ps1 $source
$t = Start-Process powershell -ArgumentList '-STA', '-NoProfile', '-File', 'target.ps1' -PassThru
$u = Start-Process powershell -ArgumentList '-STA', '-NoProfile', '-File', 'source.ps1' -PassThru
$a = Start-Process $App -PassThru; Start-Sleep 22
$h = (Get-Process -Id $a.Id).MainWindowHandle; [void][M]::SetWindowPos($h, [IntPtr]::Zero, 0, 0, 770, 560, 0x40); [void][M]::SetForegroundWindow($h); Start-Sleep 3
$r = New-Object M+R; [void][M]::GetWindowRect($h, [ref]$r); $w = $r.Rt - $r.L; $z = ($w - 2) / 1280.0; $top = $r.B - $r.T - 1 - 880 * $z
"window $($r.L),$($r.T) to $($r.Rt),$($r.B), title $top"
function At($x, $y) { [int]($r.L + 1 + $x * $z); [int]($r.T + $top + $y * $z) }
function Go($p) { [void][M]::SetCursorPos($p[0], $p[1]); [M]::mouse_event(1, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 60 }
function Shot($n) { if (-not $env:DRAG_SHOTS) { return }; Add-Type -AssemblyName System.Drawing; $b = New-Object System.Drawing.Bitmap 1024, 768; [System.Drawing.Graphics]::FromImage($b).CopyFromScreen(0, 0, 0, 0, $b.Size); $c = New-Object System.Drawing.Bitmap $b, 640, 480; $m = New-Object IO.MemoryStream; $c.Save($m, [System.Drawing.Imaging.ImageFormat]::Jpeg); "SHOT $n $([Convert]::ToBase64String($m.ToArray()))" }
# first prove that the receiving window works, with a drag from an ordinary program
Go @(600, 660); Start-Sleep -Milliseconds 300; [M]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 200; foreach ($i in 1..15) { Go @((600 + 20 * $i), (660 - 24 * $i)) }; Start-Sleep 1; [M]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep 1
if (Test-Path drop.txt) { "control: $(Get-Content drop.txt)"; Remove-Item drop.txt } else { 'control: the receiving window got nothing either' }; [void][M]::SetForegroundWindow($h); Start-Sleep 1
Go (At 160 640); [M]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 80; [M]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep 1; Shot 'before'
$p = At 1134 35; Go $p; Start-Sleep -Milliseconds 400; [M]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 150
foreach ($i in 1..30) { Go @([int]($p[0] + (900 - $p[0]) * $i / 30), [int]($p[1] + (300 - $p[1]) * $i / 30)) }
Start-Sleep 2; Shot 'outside'; foreach ($i in 1..8) { Go @((900 + $i), (300 + $i)) }; Start-Sleep 1; [M]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep 2; Shot 'after'
Stop-Process $a -ErrorAction SilentlyContinue; Stop-Process $t -ErrorAction SilentlyContinue; Stop-Process $u -ErrorAction SilentlyContinue
if ($env:CIPERKI_DRAG_LOG -and (Test-Path $env:CIPERKI_DRAG_LOG)) { Get-Content $env:CIPERKI_DRAG_LOG }
if (Test-Path drop.txt) { Get-Content drop.txt } else { 'nothing arrived' }
Get-ChildItem "$([Environment]::GetFolderPath('MyDocuments'))\ciperki" -Recurse -File | ForEach-Object { "$($_.FullName) $($_.Length)" }
if (-not ((Test-Path drop.txt) -and (Select-String -Quiet 'dropped' drop.txt))) { exit 1 }
