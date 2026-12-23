$ErrorActionPreference='Stop'
$path='HKLM:\SYSTEM\CurrentControlSet\Enum\ACPI\ERKB8750\0'
$service=(Get-ItemProperty $path).Service
$k=Get-ItemProperty "$path\Device Parameters"
$o=[ordered]@{time=(Get-Date).ToString('s');service=$service}
function Add-PogoCounters($fields,$blob){
    if($blob.Length -ne 4*$fields.Length){throw 'Unexpected counter version'}
    for($i=0;$i -lt $fields.Length;$i++){$o[$fields[$i]]=[BitConverter]::ToUInt32($blob,4*$i)}
}
Add-PogoCounters ('version stage why attempt clockPath sourceHz calculatedBaud polls items irqOr frames sync heart key pad crcBad tailBad fifoFaults badInput txCount echoes awake vhfErrors'.Split(' ')) $k.PogoSummaryV1
if($service -eq 'OpdR8Keys'){Add-PogoCounters ('media fnDown fnCombo consumerDown back mic lock padSwitch motion two wheels left right tap1 tap2'.Split(' ')) $k.PogoR8Counts}
if($k.PogoR10Counts){Add-PogoCounters ('three tap3 four leftSwipe rightSwipe notifyErrors middleDown middleUp'.Split(' ')) $k.PogoR10Counts}
[PSCustomObject]$o


