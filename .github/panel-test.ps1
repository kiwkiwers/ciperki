# Opens the Motion panel in the real window, checks that the window gets wider, drags a modulator onto a bar and takes a picture of it.
param([string]$App)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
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
$a = Start-Process $App -PassThru; Start-Sleep 22
$h = (Get-Process -Id $a.Id).MainWindowHandle; [void][M]::SetWindowPos($h, [IntPtr]::Zero, 0, 0, 770, 560, 0x40); [void][M]::SetForegroundWindow($h); Start-Sleep 3
function Size() { $r = New-Object M+R; [void][M]::GetWindowRect($h, [ref]$r); $r }
$r = Size; $wide = 1280.0
function At($x, $y) { $z = ($r.Rt - $r.L - 2) / $wide; [int]($r.L + 1 + $x * $z); [int]($r.B - 1 - (880 - $y) * $z) }
function Go($p) { [void][M]::SetCursorPos($p[0], $p[1]); [M]::mouse_event(1, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 40 }
function Down() { [M]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 80 }; function Up() { [M]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 80 }
$before = $r.Rt - $r.L; Go (At 1202 36); Start-Sleep -Milliseconds 300; Down; Up; Start-Sleep 3
$r = Size; $after = $r.Rt - $r.L; "the window was $before wide and is $after now, $($r.B - $r.T) high"; $wide = 1600.0
$p = At 1440 285; $q = At 1089 380; Go $p; Down; foreach ($i in 1..20) { Go @([int]($p[0] + ($q[0] - $p[0]) * $i / 20), [int]($p[1] + ($q[1] - $p[1]) * $i / 20)) }; Start-Sleep -Milliseconds 700; foreach ($i in 1..12) { Go @($q[0], ($q[1] - $i)) }; Start-Sleep -Milliseconds 400
$b = New-Object System.Drawing.Bitmap ($r.Rt - $r.L), ($r.B - $r.T); [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($r.L, $r.T, 0, 0, $b.Size); $b.Save("$PWD\window-motion.png")
Up; Start-Sleep 1; Stop-Process $a -ErrorAction SilentlyContinue
if ($after -lt $before * 1.15) { 'it did not get wider'; exit 1 }
