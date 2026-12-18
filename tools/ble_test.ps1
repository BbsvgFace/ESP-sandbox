# Talks to the pet over real Bluetooth LE from a Windows PC, the same way the phone page does.
#   powershell -File tools\ble_test.ps1 B8:1F:3F:A7:32:39      (Bluetooth address = the MAC esptool prints, plus 1)
$ErrorActionPreference='Stop'; Add-Type -AssemblyName System.Runtime.WindowsRuntime
$NS='Windows.Devices.Bluetooth'; $G="$NS.GenericAttributeProfile"
foreach($t in "$NS.BluetoothLEDevice","$NS.BluetoothDeviceId","$G.GattSession","$G.GattCharacteristic","$G.GattDeviceServicesResult","$G.GattCharacteristicsResult"){ [void][Type]::GetType("$t,$NS,ContentType=WindowsRuntime") }
[void][Windows.Storage.Streams.DataWriter,Windows.Storage.Streams,ContentType=WindowsRuntime]
$as=([System.WindowsRuntimeSystemExtensions].GetMethods()|Where-Object{$_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'})[0]
function Await($op,$type){ $t=$as.MakeGenericMethod($type).Invoke($null,@($op)); if(-not $t.Wait(15000)){throw 'timeout'}; $t.Result }
$TD=[Type]"$NS.BluetoothLEDevice"; $TS=[Type]"$G.GattSession"; $TR=[Type]"$G.GattDeviceServicesResult"; $TC=[Type]"$G.GattCharacteristicsResult"; $ST=[Type]"$G.GattCommunicationStatus"
$addr=[Convert]::ToUInt64(($args[0] -replace ':',''),16); $ok=$false
for($try=1;$try -le 5 -and -not $ok;$try++){ try{
  $dev=Await ($TD::FromBluetoothAddressAsync($addr)) $TD; "try $try : found $($dev.Name)"; if(-not $dev){ "try $try : not seen"; Start-Sleep 3; continue }
  $sv=Await ($dev.GetGattServicesForUuidAsync([guid]'6e400001-b5a3-f393-e0a9-e50e24dcca9e','Uncached')) $TR; "try $try : $($dev.Name) $($dev.ConnectionStatus) $($sv.Status)"
  if("$($sv.Status)" -eq 'Success' -and @($sv.Services).Count){ $ok=$true } else { $dev.Dispose(); Start-Sleep 2 }
}catch{ $x=$_.Exception; while($x.InnerException){$x=$x.InnerException}; "try $try : $($x.Message)"; Start-Sleep 2 } }
if(-not $ok){ 'FAILED: no connection'; exit 1 }
$s=@($sv.Services)[0]; $rx=@((Await ($s.GetCharacteristicsForUuidAsync([guid]'6e400002-b5a3-f393-e0a9-e50e24dcca9e','Uncached')) $TC).Characteristics)[0]; $tx=@((Await ($s.GetCharacteristicsForUuidAsync([guid]'6e400003-b5a3-f393-e0a9-e50e24dcca9e','Uncached')) $TC).Characteristics)[0]
"subscribe: $(Await ($tx.WriteClientCharacteristicConfigurationDescriptorAsync('Notify')) $ST)"
foreach($line in '@listen 1','@hear are you there','Are you there? Tell me a joke over bluetooth please'){ $b=[Text.Encoding]::UTF8.GetBytes("$line`n"); $r=''
  for($i=0;$i -lt $b.Length;$i+=20){ $d=New-Object Windows.Storage.Streams.DataWriter; $d.WriteBytes([byte[]]$b[$i..([Math]::Min($i+19,$b.Length-1))]); $r=Await ($rx.WriteValueAsync($d.DetachBuffer())) $ST }; "sent '$line': $r"; Start-Sleep 1 }
Start-Sleep 4; $s.Dispose(); $dev.Dispose(); 'done'
