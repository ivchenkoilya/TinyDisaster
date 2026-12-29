param([string]$Game="", [int]$Clients=3, [int]$Port=17786, [switch]$Expedition, [switch]$Reconnect, [switch]$Guest,
    [switch]$Pop, [switch]$House, [switch]$Voice, [switch]$Survivors, [switch]$FileCache, [switch]$RenderHost, [switch]$Contracts, [switch]$Energy, [switch]$Night)
if($Night -and ($Energy -or $Contracts -or $Pop -or $House -or $Survivors -or $Voice -or $Expedition -or $Reconnect -or $Guest)){throw 'Use -Night as a standalone scenario'}
if($Energy -and ($Contracts -or $Pop -or $House -or $Survivors -or $Voice -or $Expedition -or $Reconnect -or $Guest)){throw 'Use -Energy as a standalone scenario'}
if($Pop -and $House){throw 'Choose Pop or House'}
if(($House -or $Pop) -and ($Survivors -or $Voice -or $Expedition -or $Reconnect -or $Guest)){throw 'Use -House as a standalone scenario'}
if($Contracts -and ($Pop -or $House -or $Survivors -or $Voice -or $Expedition -or $Reconnect -or $Guest)){throw 'Use -Contracts as a standalone scenario'}
if($Survivors -and ($Expedition -or $Reconnect -or $Guest)){throw 'Choose one LAN scenario for the survivors check'}
if($Guest){
    if($Expedition -or $Reconnect -or ($PSBoundParameters.ContainsKey('Clients') -and $Clients -ne 1)){throw 'Guest check requires exactly one client and no other scenario'}
    $Clients=1
}
if($Reconnect -and ($Expedition -or $Clients -ne 3)){throw 'Reconnect check requires three original clients without -Expedition'}
if($Expedition -and $Clients -ne 3){throw 'Expedition check requires three clients'}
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
$RunId=(Get-Date -Format 'yyyyMMddHHmmssfff')+"-$PID"
$Processes=@()
$Records=@()
try {
    $LastClient=$Clients+[int]$Reconnect.IsPresent
    foreach($I in 0..$LastClient){
        if($I -gt $Clients){
            $Deadline=(Get-Date).AddSeconds(85)
            $Ready=$false
            while((Get-Date) -lt $Deadline -and !$Processes[0].HasExited){
                if(Select-String -LiteralPath $Records[0] -Pattern 'TD reconnect vacant seat=3 mask=1 items=45' -Quiet){
                    $Ready=$true
                    break
                }
                Start-Sleep -Milliseconds 250
            }
            if(!$Ready){throw "Host did not release seat and item. See $($Records[0])"}
        }
        $Url=if($I -eq 0){'/Game/Maps/LivingRoom?listen?Room'}else{"127.0.0.1:$Port"}
        $Log=Join-Path $Out "$RunId-$I.log"
        $Records+=$Log
        $Line=$Prefix+$Url+' -game -TDLan -nosound -nullrhi -unattended -NoLiveCoding -NoCrashDialog -NoSplash -NoShaderCompile -NoP4 -multihome=127.0.0.1 -port='+$Port+' -ModelContextProtocolPort='+(39700+$I)+' -ExecCmds="t.MaxFPS 45" -abslog="'+$Log+'"'
        if(!$Expedition -and !$Guest -and !$Reconnect -and !$Pop -and !$House -and !$Survivors -and !$Contracts -and !$Energy -and !$Night){
            $Line+=" -TDPlayers=$($Clients+1)"
        }
        if($RenderHost -and $I -eq 0){
            $Line=$Line.Replace('-nullrhi','-RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ForceRes -TDMedium').Replace('-NoShaderCompile','')
        }
        if($FileCache -and $Prefix){$Line+=' "-ddc=(InstalledEnginePak,InstalledLocal)"'}
        if($Night){$Line=$Line.Replace('-TDLan',"-TDNight -TDPlay -TDPlayers=$($Clients+1) -forcelogflush")}
        if($Expedition){$Line=$Line.Replace('-TDLan','-TDNetTest')}
        if($Survivors){$Line=$Line.Replace('-TDLan',"-TDTeamGear -TDPlay -TDPlayers=$($Clients+1)")}
        if($Pop){$Line=$Line.Replace('-TDLan',"-TDPop -TDPlay -TDPlayers=$($Clients+1) -forcelogflush")}
        if($House){$Line=$Line.Replace('-TDLan',"-TDHouse -TDPlay -TDPlayers=$($Clients+1) -forcelogflush")}
        if($Contracts){$Line=$Line.Replace('-TDLan',"-TDContracts -TDPlay -TDPlayers=$($Clients+1) -forcelogflush")}
        if($Energy){$Line=$Line.Replace('-TDLan',"-TDEnergy -TDPlay -TDPlayers=$($Clients+1) -forcelogflush")}
        if($Voice){$Line=$Line.Replace('-nosound','-TDAcousticsAuto -AudioMixer -enablesound -muteaudio')}
        if($Guest){$Line=$Line.Replace('-TDLan','-TDNetTest -TDGuest -forcelogflush')}
        if($Reconnect){
            $Line=$Line.Replace('-TDLan','-TDNetTest -TDReconnect -forcelogflush')
            if($I -gt $Clients){$Line+=' -TDReplacement'}
        }
        $Proc=Start-Process -FilePath $Game -ArgumentList $Line -PassThru -WindowStyle Hidden
        $Processes+=$Proc
        if($I -eq 0){
            $Deadline=(Get-Date).AddSeconds(100)
            while((Get-Date) -lt $Deadline -and !$Proc.HasExited){
                if((Test-Path $Log) -and (Select-String -Path $Log -Pattern 'IpNetDriver listening on port|TD screen=3' -Quiet)){break}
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
    Select-String -Path $Log -Pattern 'TD (screen|check|layout|login|logout|pickup|release|launched|reconnect|guest|net FAIL)|NetworkFailure|Fatal error' | Select-Object -ExpandProperty Line
}
if(!(Select-String -Path $Records[0] -Pattern ('players='+($Clients+1)) -Quiet)){throw 'Room did not fill'}
if($Voice){
    # Only original peers are present at the time of the synthetic burst.
    $Senders=0
    $Listeners=foreach($Log in $Records[0..$Clients]){
        if(Select-String -LiteralPath $Log -Pattern 'Creating capture .*\[16000:1\]|Fatal error' -Quiet){throw "Unexpected microphone activation or crash in $Log"}
        $Sent=Select-String -LiteralPath $Log -Pattern 'TD voice test sent source=1 frames=60 input=synthetic' -Quiet
        $Decoded=Select-String -LiteralPath $Log -Pattern 'TD voice test decoded source=1 listener=([0-3]) verified=10 rate=16000 frequency=550' | Select-Object -Last 1
        if($Sent){
            if($Decoded){throw "Sender heard its own test burst in $Log"}
            $Senders++
            continue
        }
        if(!$Decoded){throw "Missing decoded 550 Hz test signal in $Log"}
        $Seat=$Decoded.Matches[0].Groups[1].Value
        if($Seat -eq '1' -or !(Select-String -LiteralPath $Log -Pattern "TD voice test mixer source=1 listener=$Seat " -Quiet)){
            throw "Signal decoded but audio mixer did not confirm consumption in $Log"
        }
        Write-Host $Decoded.Line
        $Seat
    }
    if($Senders -ne 1 -or @($Listeners | Sort-Object -Unique).Count -ne $Clients){throw 'Incorrect number of unique senders or listeners'}
    Write-Host "TD voice synthetic signal verified at $Clients listeners"
}
if($Night){
    $Plans=foreach($Log in $Records){
        if(Select-String -LiteralPath $Log -Pattern 'TD night FAIL|Fatal error|Ensure condition failed' -Quiet){throw "After Dark failure in $Log"}
        $Pass=Select-String -LiteralPath $Log -Pattern 'TD night PASS seat=(\d+)' | Select-Object -Last 1
        $Match=Select-String -LiteralPath $Log -Pattern 'TD night agreed seat=(\d+) (.*)' | Select-Object -Last 1
        if(!$Pass -or !$Match -or $Pass.Matches[0].Groups[1].Value -ne $Match.Matches[0].Groups[1].Value){throw "Incomplete After Dark check in $Log"}
        Write-Host $Match.Line
        [pscustomobject]@{Seat=$Match.Matches[0].Groups[1].Value;Plan=$Match.Matches[0].Groups[2].Value}
    }
    if(@($Plans.Plan|Sort-Object -Unique).Count -ne 1 -or (($Plans.Seat|Sort-Object -Unique) -join ',') -ne ((0..$Clients) -join ',')){throw 'Mismatch in replicated night state or roster'}
}elseif($Pop){
    $Seats=foreach($Log in $Records){
        if(Select-String -LiteralPath $Log -Pattern 'TD pop FAIL|Fatal error|Ensure condition failed' -Quiet){throw "Pop failure in $Log"}
        $Pass=Select-String -LiteralPath $Log -Pattern 'TD pop PASS seat=(\d+) players=(\d+) seen=7 rewards=1' | Select-Object -Last 1
        if(!$Pass -or [int]$Pass.Matches[0].Groups[2].Value -ne ($Clients+1)){throw "Missing Pop results in $Log"}
        Write-Host $Pass.Line
        [int]$Pass.Matches[0].Groups[1].Value
    }
    if((($Seats|Sort-Object -Unique) -join ',') -ne ((0..$Clients) -join ',')){throw 'Missing Pop participant'}
}elseif($Energy){
    $Seats=foreach($Log in $Records){
        if(Select-String -LiteralPath $Log -Pattern 'TD energy FAIL|Fatal error|Ensure condition failed' -Quiet){throw "Energy module failure in $Log"}
        $Pass=Select-String -LiteralPath $Log -Pattern 'TD energy PASS seat=(\d+) players=(\d+) seen=127 rewards=1 chapter=11' | Select-Object -Last 1
        if(!$Pass -or [int]$Pass.Matches[0].Groups[2].Value -ne ($Clients+1)){throw "Missing Energy Module results in $Log"}
        if(@(Select-String -LiteralPath $Log -Pattern 'TD isolated profile reload=1').Count -ne 1){throw "Missing or repeated payment in $Log"}
        Write-Host $Pass.Line
        [int]$Pass.Matches[0].Groups[1].Value
    }
    if((($Seats|Sort-Object -Unique) -join ',') -ne ((0..$Clients) -join ',')){throw 'Missing Energy Module participant'}
    if(@(Select-String -LiteralPath $Records -Pattern 'TD energy guest selected boost regulator').Count -ne 1){throw 'Missing guest circuit selection'}
}elseif($Contracts){
    $Seats=foreach($Log in $Records){
        if(Select-String -LiteralPath $Log -Pattern 'TD contract LAN FAIL|Fatal error|Ensure condition failed' -Quiet){throw "Contract failure in $Log"}
        $Pass=Select-String -LiteralPath $Log -Pattern 'TD contract LAN PASS seat=(\d+) players=(\d+) seen=31 rewards=1' | Select-Object -Last 1
        if(!$Pass -or [int]$Pass.Matches[0].Groups[2].Value -ne ($Clients+1)){throw "No contract results in $Log"}
        if(@(Select-String -LiteralPath $Log -Pattern 'TD isolated profile reload=1').Count -ne 1){throw "Missing or repeated payment in $Log"}
        Write-Host $Pass.Line
        [int]$Pass.Matches[0].Groups[1].Value
    }
    if((($Seats|Sort-Object -Unique) -join ',') -ne ((0..$Clients) -join ',')){throw 'Missing contract participant'}
    if(@(Select-String -LiteralPath $Records -Pattern 'TD contract LAN guest requested shoulder').Count -ne 1){throw 'Missing or duplicate rescue request'}
}elseif($House){
    $Seats=foreach($Log in $Records){
        if(Select-String -LiteralPath $Log -Pattern 'TD house FAIL|Fatal error|Ensure condition failed' -Quiet){throw "House failure in $Log"}
        $Pass=Select-String -LiteralPath $Log -Pattern 'TD house PASS seat=(\d+) players=(\d+) seen=255 rewards=5' | Select-Object -Last 1
        if(!$Pass -or [int]$Pass.Matches[0].Groups[2].Value -ne ($Clients+1)){throw "Missing house results in $Log"}
        Write-Host $Pass.Line
        [int]$Pass.Matches[0].Groups[1].Value
    }
    if((($Seats|Sort-Object -Unique) -join ',') -ne ((0..$Clients) -join ',')){throw 'Missing house participant'}
}elseif($Survivors){
    $Seats=foreach($Log in $Records){
        if(Select-String -LiteralPath $Log -Pattern 'TD team FAIL|Fatal error' -Quiet){throw "Failure in $Log"}
        $Pass=Select-String -LiteralPath $Log -Pattern 'TD team PASS seat=(\d+)\b' | Select-Object -Last 1
        if(!$Pass){throw "Survivor check did not finish in $Log"}
        Write-Host $Pass.Line
        [int]$Pass.Matches[0].Groups[1].Value
    }
    if((($Seats | Sort-Object -Unique) -join ',') -ne ((0..$Clients) -join ',')){throw 'Duplicate or missing survivor seat'}
}elseif($Guest){
    foreach($I in 0,1){
        $Log=$Records[$I]
        if(Select-String -LiteralPath $Log -Pattern 'TD net FAIL|Fatal error' -Quiet){throw "Failure in $Log"}
        $Expected="TD guest PASS seat=$I calls="+(3*$I)+" mask=1 items=45"
        if(!(Select-String -LiteralPath $Log -Pattern $Expected -Quiet)){throw "Guest interaction not confirmed in $Log"}
    }
    $Actions=(Select-String -LiteralPath $Records[1] -Pattern 'TD guest [WE] #\d+ action=(\w+)').Matches | ForEach-Object {$_.Groups[1].Value}
    if(($Actions -join ',') -ne 'ladder,pickup,deposit'){throw 'Unexpected guest interaction sequence'}
    Write-Host 'TD guest validated client ladder, walk through vacuum, pickup and deposit'
}elseif($Reconnect){
    if(!(Select-String -LiteralPath $Records[0] -Pattern 'TD logout players=3' -Quiet)){throw 'Missing disconnect'}
    $Vacated=0
    $Seats=foreach($Log in $Records){
        if(Select-String -LiteralPath $Log -Pattern 'TD net FAIL|Fatal error' -Quiet){throw "Failure in $Log"}
        if(Select-String -LiteralPath $Log -Pattern 'TD reconnect depart seat=3 mask=1 held=2 items=45' -Quiet){
            $Vacated++
            continue
        }
        $Pass=Select-String -LiteralPath $Log -Pattern 'TD reconnect PASS seat=([0-3]) replacement=([01]) mask=3 items=44 round=1\b'|Select-Object -Last 1
        if(!$Pass){throw "Reconnect not confirmed in $Log"}
        $Seat=$Pass.Matches[0].Groups[1].Value
        $IsReplacement=$Pass.Matches[0].Groups[2].Value -eq '1'
        if($IsReplacement -ne ($Log -eq $Records[-1]) -or $IsReplacement -ne ($Seat -eq '3')){throw "Invalid replacement in $Log"}
        $Seat
    }
    if($Vacated -ne 1 -or ($Seats|Sort-Object -Unique).Count -ne 4){throw 'Duplicate or missing player'}
    if(!(Select-String -LiteralPath $Records[0] -Pattern 'TD reconnect lamp=1 charge=59 spares=1' -Quiet)){throw 'Replacement power inventory not verified'}
    Write-Host 'TD reconnect validated four seats, one chip, one dropped nut, no refilled kit and two deliveries'
}elseif($Expedition){
    if(!(Select-String -Path $Records[0] -Pattern 'TD net rescue helper=1 freedSeat=0' -Quiet)){throw 'Rescue failed'}
    $Seats=foreach($Log in $Records){
        $Pass=Select-String -Path $Log -Pattern 'TD net PASS seat=([0-3]) seen=8191 mask=7' | Select-Object -Last 1
        if(!$Pass -or !(Select-String -Path $Log -Pattern 'TD isolated profile reload=1' -Quiet)){throw "Expedition failed in $Log"}
        Write-Host $Pass.Line
        $Pass.Matches[0].Groups[1].Value
    }
    if(($Seats | Sort-Object -Unique).Count -ne 4){throw 'Duplicate seat'}
}else{
    foreach($Log in $Records){
        if(!(Select-String -Path $Log -Pattern 'items=46 held=1 lost=0' -Quiet)){throw "Missing pickup in $Log"}
    }
}
