# Launch a real listen server and 1–3 loopback clients with isolated saves.
param([string]$Game="",[ValidateRange(1,3)][int]$Clients=1,[ValidateRange(1024,65520)][int]$Port=17892,
      [switch]$FileCache,[switch]$RenderHost,[switch]$Drain)
$ErrorActionPreference='Stop'
$Root=(Resolve-Path "$PSScriptRoot\..").Path
$Folder=Join-Path $Root 'Saved\LAN'
New-Item -ItemType Directory $Folder -Force | Out-Null
$Prefix=''
if(!$Game){
    $Game="C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $Prefix='"'+$Root+'\TinyDisaster.uproject" '
}
$RunId="Kitchen-$(Get-Date -Format 'yyyyMMdd-HHmmss-fff')-$PID"
$Processes=@()
$Records=@()
try {
    foreach($Index in 0..$Clients){
        $Url=if($Index){"127.0.0.1:$Port"}else{'/Game/Maps/LivingRoom?listen?Room'}
        $Log=Join-Path $Folder "$RunId-$Index.log"
        $Records+=$Log
        $Line=$Prefix+$Url+" -game -TDKitchenNet -TDPlay -TDPlayers=$($Clients+1) -nosound -unattended -NoLiveCoding -NoCrashDialog -NoSplash -NoP4 -multihome=127.0.0.1 -port=$Port -ModelContextProtocolPort=$(39820+$Index)"
        $Line+=' -forcelogflush -ExecCmds="t.MaxFPS 45" -abslog="'+$Log+'"'
        if($RenderHost -and !$Index){$Line+=' -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ForceRes -TDMedium'
            $Line=$Line.Replace('t.MaxFPS 45','t.MaxFPS 45,DisableAllScreenMessages')
        }
        else{$Line+=' -nullrhi -NoShaderCompile'}
        if($FileCache -and $Prefix){$Line+=' "-ddc=(InstalledEnginePak,InstalledLocal)"'}
        if($Drain){$Line+=' -TDObserveDrain'}
        $Process=Start-Process -FilePath $Game -ArgumentList $Line -PassThru -WindowStyle Hidden
        $Processes+=$Process
        if(!$Index){
            $Ready=(Get-Date).AddSeconds(110)
            while((Get-Date) -lt $Ready -and !$Process.HasExited){
                if((Test-Path -LiteralPath $Log) -and (Select-String -LiteralPath $Log -Pattern 'IpNetDriver listening on port|TD screen=3' -Quiet)){break}
                Start-Sleep -Milliseconds 250
            }
            if($Process.HasExited){throw "Host exited before lobby. See $Log"}
        }
    }
    $Deadline=(Get-Date).AddSeconds(120)
    while((Get-Date) -lt $Deadline -and ($Processes | Where-Object {!$_.HasExited})){
        if($Processes[0].HasExited){break}
        Start-Sleep -Seconds 1
    }
} finally {
    foreach($Process in $Processes){if(!$Process.HasExited){$Process.Kill()}}
}
$Starts=@()
$Seats=foreach($Log in $Records){
    Write-Host $Log
    Select-String -LiteralPath $Log -Pattern 'TD kitchen LAN' | ForEach-Object {Write-Host $_.Line}
    if(Select-String -LiteralPath $Log -Pattern 'TD kitchen LAN FAIL|Fatal error|Ensure condition failed' -Quiet){throw "Kitchen failure in $Log"}
    $Pass=Select-String -LiteralPath $Log -Pattern 'TD kitchen LAN PASS seat=(\d+) players=(\d+) seen=16383 ' | Select-Object -Last 1
    if(!$Pass -or [int]$Pass.Matches[0].Groups[2].Value -ne ($Clients+1)){throw "Kitchen check did not finish in $Log"}
    if($Drain -and $Pass.Line -notmatch 'drained=1 '){throw "Water did not drain in $Log"}
    $Start=Select-String -LiteralPath $Log -Pattern 'TD kitchen LAN flood seat=\d+ start=([0-9.]+) source=1' | Select-Object -Last 1
    if(!$Start){throw "Missing sink incident in $Log"}
    $Starts+=$Start.Matches[0].Groups[1].Value
    [int]$Pass.Matches[0].Groups[1].Value
}
if((($Seats | Sort-Object -Unique) -join ',') -ne ((0..$Clients) -join ',')){throw 'Duplicate or missing Kitchen seat'}
if(@($Starts | Sort-Object -Unique).Count -ne 1){throw 'Different water start times across peers'}
Write-Host "TD kitchen LAN verified $($Clients+1) players sharing one flood at $($Starts[0])"
