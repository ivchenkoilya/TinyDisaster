param([string]$Game="", [int]$Clients=3, [int]$Port=17786)
$ErrorActionPreference='Stop'
if($Clients -lt 1 -or $Clients -gt 3){throw 'Choose 1 to 3 clients'}
$Root=(Resolve-Path "$PSScriptRoot\..").Path
$Out=Join-Path $Root 'Saved\LAN'
New-Item -Type Directory $Out -Force | Out-Null
$Prefix=''
if(!$Game){
  $Game="C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
  $Prefix='"'+$Root+'\TinyDisaster.uproject" '
}
$RunId=Get-Date -Format 'yyyyMMddHHmmss'
$Processes=@()
$Records=@()
try {
    foreach($I in 0..$Clients){
        $Url=if($I -eq 0){'/Game/Maps/LivingRoom?listen?Room'}else{"127.0.0.1:$Port"}
        $Log=Join-Path $Out "$RunId-$I.log"
        $Records+=$Log
        $Line=$Prefix+$Url+' -game -TDLan -nosound -nullrhi -unattended -NoLiveCoding -NoCrashDialog -NoSplash -NoShaderCompile -NoP4 -multihome=127.0.0.1 -port='+$Port+' -ModelContextProtocolPort='+(39700+$I)+' -ExecCmds="t.MaxFPS 45" -abslog="'+$Log+'"'
        $Proc=Start-Process -FilePath $Game -ArgumentList $Line -PassThru -WindowStyle Hidden
        $Processes+=$Proc
        if($I -eq 0){
            $Deadline=(Get-Date).AddSeconds(100)
            while((Get-Date) -lt $Deadline -and !$Proc.HasExited){
                if((Test-Path $Log) -and (Select-String -Path $Log -Pattern 'listening on port|listening on|TD screen=3' -Quiet)){break}
                Start-Sleep -Milliseconds 250
            }
        }
    }
    $Deadline=(Get-Date).AddSeconds(110)
    while((Get-Date) -lt $Deadline -and ($Processes | Where-Object { !$_.HasExited })){Start-Sleep -Seconds 1}
} finally {
    foreach($Proc in $Processes){if(!$Proc.HasExited){$Proc.Kill()}}
}
foreach($Log in $Records){
    Write-Host $Log
    Select-String -Path $Log -Pattern 'TD (screen|check|layout|login|logout|pickup|release|launched)|NetworkFailure|Fatal error' | Select-Object -ExpandProperty Line
}
if(!(Select-String -Path $Records[0] -Pattern ('players='+($Clients+1)) -Quiet)){throw 'Room did not fill'}
foreach($Log in $Records){
    if(!(Select-String -Path $Log -Pattern 'items=20 held=1 lost=0' -Quiet)){throw "Missing pickup in $Log"}
}
