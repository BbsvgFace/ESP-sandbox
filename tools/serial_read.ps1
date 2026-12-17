param([int]$sec=30,[switch]$noreset)
# Resets the board, then records its serial output.
$p=New-Object System.IO.Ports.SerialPort 'COM5',115200; $p.DtrEnable=$false; $p.RtsEnable=$false; $p.ReadBufferSize=1MB; $p.Open()
if(-not $noreset){ $p.RtsEnable=$true; Start-Sleep -Milliseconds 150; $p.RtsEnable=$false }
$s=''; $t=Get-Date
while(((Get-Date)-$t).TotalSeconds -lt $sec){ try{ if(-not $p.IsOpen){$p.Open()}; $s+=$p.ReadExisting() }catch{ try{$p.Close()}catch{} }; Start-Sleep -Milliseconds 30 }
try{$p.Dispose()}catch{}; $s
