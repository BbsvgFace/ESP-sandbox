# Shows every mood at full size and in chat, and saves real frames from the board into shots\moods.png
param([string]$Port='COM5')
$out="$PSScriptRoot\..\shots"; New-Item -ItemType Directory -Force $out | Out-Null; Add-Type -AssemblyName System.Drawing
$p=New-Object System.IO.Ports.SerialPort $Port,115200; $p.ReadBufferSize=4MB; $p.Open(); $imgs=@()
function Say($t){ $p.Write("$t`n") }
function Shot(){ [void]$p.ReadExisting(); Say '@shot'; $s=''; $t=Get-Date; while($s -notmatch 'ENDFRAME' -and ((Get-Date)-$t).TotalSeconds -lt 15){ $s+=$p.ReadExisting(); Start-Sleep -Milliseconds 5 }
 $l=($s -replace "`r",'') -split "`n"; $i=[Array]::IndexOf($l,'FRAME'); $b=New-Object Drawing.Bitmap 320,240; if($i -lt 0){ return $b }
 $d=$b.LockBits([Drawing.Rectangle]::new(0,0,320,240),'WriteOnly','Format16bppRgb565'); $r=New-Object byte[] 640
 for($y=0;$y -lt 240;$y++){ $h=$l[$i+1+$y]; if($h.Length -ne 1280){ continue }; for($x=0;$x -lt 320;$x++){ $v=[Convert]::ToInt32($h.Substring($x*4,4),16); $r[$x*2]=$v -band 255; $r[$x*2+1]=$v -shr 8 }; [Runtime.InteropServices.Marshal]::Copy($r,0,[IntPtr]($d.Scan0.ToInt64()+$y*$d.Stride),640) }
 $b.UnlockBits($d); $b }
$names='normal','happy','curious','sleepy','asleep','angry','scared','love','sad','listening','thinking'
for($m=0;$m -lt 11;$m++){ Say "@mood $m"; Start-Sleep -Milliseconds 1800; $imgs+=,@($names[$m],(Shot)) }
Say 'Tell me a joke'; Start-Sleep 3; $imgs+=,@('chat',(Shot))
Say 'you are stupid'; Start-Sleep 2; $imgs+=,@('chat angry',(Shot))
$p.Close()
$sheet=New-Object Drawing.Bitmap 1280,(4*258); $g=[Drawing.Graphics]::FromImage($sheet); $g.Clear([Drawing.Color]::White); $f=New-Object Drawing.Font 'Segoe UI',11; $n=0
foreach($e in $imgs){ $x=($n%4)*320; $y=[Math]::Floor($n/4)*258; $g.DrawImage($e[1],$x,$y+18,318,238); $g.DrawString($e[0],$f,[Drawing.Brushes]::Black,$x+4,$y); $n++ }
$sheet.Save("$out\moods.png"); "saved $n frames"
