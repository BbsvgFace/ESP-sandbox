# Exercises looks, games and weather replies over USB and saves real frames into shots\features.png
param([string]$Port='COM5')
$out="$PSScriptRoot\..\shots"; New-Item -ItemType Directory -Force $out | Out-Null; Add-Type -AssemblyName System.Drawing
$p=New-Object System.IO.Ports.SerialPort $Port,115200; $p.ReadBufferSize=4MB; $p.Open(); $imgs=@(); $script:log=''
function Say($t){ $p.Write("$t`n") }
function Shot($name){ $script:log+=$p.ReadExisting(); Say '@shot'; $s=''; $t=Get-Date; while($s -notmatch 'ENDFRAME' -and ((Get-Date)-$t).TotalSeconds -lt 15){ $s+=$p.ReadExisting(); Start-Sleep -Milliseconds 5 }
 $l=($s -replace "`r",'') -split "`n"; $i=[Array]::IndexOf($l,'FRAME'); $b=New-Object Drawing.Bitmap 320,240
 if($i -ge 0){ $d=$b.LockBits([Drawing.Rectangle]::new(0,0,320,240),'WriteOnly','Format16bppRgb565'); $r=New-Object byte[] 640
  for($y=0;$y -lt 240;$y++){ $h=$l[$i+1+$y]; if($h.Length -ne 1280){ continue }; for($x=0;$x -lt 320;$x++){ $v=[Convert]::ToInt32($h.Substring($x*4,4),16); $r[$x*2]=$v -band 255; $r[$x*2+1]=$v -shr 8 }; [Runtime.InteropServices.Marshal]::Copy($r,0,[IntPtr]($d.Scan0.ToInt64()+$y*$d.Stride),640) }
  $b.UnlockBits($d) }; $script:imgs+=,@($name,$b) }
Say '@selftest'; Start-Sleep 2
Say '@look mint'; Start-Sleep 6; Shot 'look: mint'
Say '@pupil cat'; Start-Sleep 6; Shot 'mint + cat pupils'
Say 'make your eyes berry'; Start-Sleep 7; Shot 'voice: berry eyes'
Say '@look classic'; Start-Sleep 1; Say '@pupil round'; Start-Sleep 6
Say '@key 4'; Start-Sleep 1; Say '@key 6'; Start-Sleep 1; Shot 'games menu'
Say '@key 2'; Start-Sleep 1; Say 'play snake'; Start-Sleep 3; Say '@key 6'; Start-Sleep -Milliseconds 700; Say '@key 3'; Start-Sleep 1; Shot 'snake'
Say '@key 2'; Start-Sleep 1; Say 'follow the eyes'; Start-Sleep 2.6; Shot 'follow the eyes: watch'; Start-Sleep 2; Shot 'follow the eyes: your turn'
Say '@key 2'; Start-Sleep 1; Say 'what is the weather'; Start-Sleep 4; Shot 'weather (no Wi-Fi yet)'
$script:log+=$p.ReadExisting(); $p.Close(); $script:log -split "`n" | Where-Object { $_ -match 'SELF|FAIL|PET:|STAT|Guru|rst:' } | Select-Object -First 14
$sheet=New-Object Drawing.Bitmap 1280,(3*258); $g=[Drawing.Graphics]::FromImage($sheet); $g.Clear([Drawing.Color]::White); $f=New-Object Drawing.Font 'Segoe UI',11; $n=0
foreach($e in $imgs){ $x=($n%4)*320; $y=[Math]::Floor($n/4)*258; $g.DrawImage($e[1],$x,$y+18,318,238); $g.DrawString($e[0],$f,[Drawing.Brushes]::Black,$x+4,$y); $n++ }
$sheet.Save("$out\features.png")
