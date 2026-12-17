# Plays a little over USB and saves real frames from the board into .\shots
$r=$PSScriptRoot; $out="$r\shots"; New-Item -ItemType Directory -Force $out | Out-Null; Add-Type -AssemblyName System.Drawing
$p=New-Object System.IO.Ports.SerialPort 'COM5',115200; $p.DtrEnable=$true; $p.ReadBufferSize=1MB; $p.Open(); Start-Sleep 12
function Shot($n){ [void]$p.ReadExisting(); $p.Write('P'); $s=''; $t=Get-Date; while($s -notmatch 'ENDFRAME' -and ((Get-Date)-$t).TotalSeconds -lt 20){$s+=$p.ReadExisting(); Start-Sleep -Milliseconds 10}
 $l=($s -replace "`r",'') -split "`n"; $i=[Array]::IndexOf($l,'FRAME'); if($i -lt 0){"$n no frame"; return}; $pl=$l[$i+1]; $px=$l[($i+2)..($i+1001)] -join ''; "$n palette $($pl.Length) pixels $($px.Length)"; if($pl.Length -ne 1024 -or $px.Length -ne 128000){return}
 $b=New-Object Drawing.Bitmap 320,200; $c=@(); for($k=0;$k -lt 256;$k++){ $v=[Convert]::ToInt32($pl.Substring($k*4+2,2)+$pl.Substring($k*4,2),16); $c+=[Drawing.Color]::FromArgb((($v -shr 11) -band 31)*8,(($v -shr 5) -band 63)*4,($v -band 31)*8) }
 for($y=0;$y -lt 200;$y++){for($x=0;$x -lt 320;$x++){ $b.SetPixel($x,$y,$c[[Convert]::ToInt32($px.Substring(($y*320+$x)*2,2),16)]) }}; $b.Save("$out\$n.png"); $b.Dispose() }
function Key($k,$n=1,$gap=100){ for($i=0;$i -lt $n;$i++){ $p.Write($k); Start-Sleep -Milliseconds $gap } }
Remove-Item "$out\*.png" -ErrorAction SilentlyContinue
Shot '1-attract'; Key 'e'; Start-Sleep 1; Shot '2-menu'
Key 'e'; Start-Sleep -Milliseconds 700; Key 'e'; Start-Sleep -Milliseconds 700; Key 'e'; Start-Sleep 4; Shot '3-level'
Key 'w' 15; Key 'f' 3; Shot '4-walk-fire'
[void]$p.ReadExisting(); Start-Sleep 11; $p.ReadExisting(); $p.Close()
$sheet=New-Object Drawing.Bitmap 1280,800; $g=[Drawing.Graphics]::FromImage($sheet); $n=0; foreach($f in (Get-ChildItem "$out\?-*.png" | Sort-Object Name)){ $im=[Drawing.Image]::FromFile($f.FullName); $g.DrawImage($im,($n%2)*640,[Math]::Floor($n/2)*400,640,400); $im.Dispose(); $n++ }; $sheet.Save("$out\sheet.png"); $g.Dispose(); $sheet.Dispose()
