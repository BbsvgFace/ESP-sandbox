# Runs the pet's self-test, talks to it over USB and saves real frames from the board into shots\
param([string]$Port='COM5')
$out="$PSScriptRoot\..\shots"; New-Item -ItemType Directory -Force $out | Out-Null; Remove-Item "$out\*.png" -ErrorAction SilentlyContinue; Add-Type -AssemblyName System.Drawing
$p=New-Object System.IO.Ports.SerialPort $Port,115200; $p.ReadBufferSize=4MB; $p.DtrEnable=$false; $p.RtsEnable=$false; $p.Open(); $script:log=''; $script:imgs=@()
function Say($t){ $p.Write("$t`n") }
function Shot($n){ $script:log+=$p.ReadExisting(); Say '@shot'; $s=''; $t=Get-Date; while($s -notmatch 'ENDFRAME' -and ((Get-Date)-$t).TotalSeconds -lt 15){ $s+=$p.ReadExisting(); Start-Sleep -Milliseconds 5 }
 $l=($s -replace "`r",'') -split "`n"; $i=[Array]::IndexOf($l,'FRAME'); if($i -lt 0 -or $l.Count -lt $i+241){ "$n : no frame"; return }
 $b=New-Object Drawing.Bitmap 320,240; $d=$b.LockBits([Drawing.Rectangle]::new(0,0,320,240),'WriteOnly','Format16bppRgb565'); $r=New-Object byte[] 640
 for($y=0;$y -lt 240;$y++){ $h=$l[$i+1+$y]; if($h.Length -ne 1280){ continue }; for($x=0;$x -lt 320;$x++){ $v=[Convert]::ToInt32($h.Substring($x*4,4),16); $r[$x*2]=$v -band 255; $r[$x*2+1]=$v -shr 8 }; [Runtime.InteropServices.Marshal]::Copy($r,0,[IntPtr]($d.Scan0.ToInt64()+$y*$d.Stride),640) }
 $b.UnlockBits($d); $b.Save("$out\$n.png"); $script:imgs+=$b }
Say '@selftest'; Start-Sleep 2
$now=[DateTimeOffset]::Now; Say "@time $($now.ToUnixTimeSeconds()) $($now.Offset.TotalMinutes)"; Start-Sleep 12; Shot '01-idle'
Say '@listen 1'; Start-Sleep -Milliseconds 300; Say '@hear hello little'; Start-Sleep 1; Shot '02-listening'
Say 'Hello little robot!'; Start-Sleep -Milliseconds 500; Shot '03-thinking'; Start-Sleep 2; Shot '04-hello'
Say 'Tell me a joke'; Start-Sleep 4; Shot '05-joke'
Say 'You are so cute'; Start-Sleep 3; Shot '06-love'
Say 'You are stupid'; Start-Sleep 3; Shot '07-angry'
Say 'Boo!'; Start-Sleep 3; Shot '08-scared'
Say 'Remind me in 1 second to stretch my back and drink a big glass of water before the next meeting'; Start-Sleep 7; Shot '09-reminder'
Say 'What time is it?'; Start-Sleep 3; Shot '10-time'
Say 'Good night'; Start-Sleep 3; Shot '11-sleepy'; Start-Sleep 8; Shot '12-asleep'
$script:log+=$p.ReadExisting(); $p.Close(); $script:log -split "`n" | Where-Object { $_ -match 'PET|HEARD|SELF|FAIL|STAT|rst|Guru' }
$g0=New-Object Drawing.Bitmap 1280,720; $g=[Drawing.Graphics]::FromImage($g0); $n=0; foreach($i in $script:imgs){ $g.DrawImage($i,($n%4)*320,[Math]::Floor($n/4)*240,318,238); $n++ }; $g0.Save("$out\sheet.png")
