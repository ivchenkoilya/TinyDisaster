# Isolated Development checks. Never supply a Shipping executable.
param(
    [ValidateSet('TDAdmin','TDNight','TDFauna','TDRunChecks','TDNightPerf','TDHideout','TDGearLab','TDContracts','TDEnergy','TDOrders','TDBotCheck','TDWorkshop','TDAfterglow','TDKeyboard','TDPop','TDRoutine','TDHouse','TDGear','TDChaos','TDVacuum','TDFooting','TDSurvivorCheck','TDSmoke','TDShowcase','TDPerf','TDKitchen','TDKitchenCook','TDKitchenTransit')]
    [string[]]$Scenarios=@('TDGear','TDSurvivorCheck','TDChaos','TDVacuum'),
    [string]$Game,[switch]$FileCache,[switch]$Render,[switch]$Sound,[switch]$English,[switch]$Uncapped,[switch]$Fixed,
    [int]$Width=1600,[int]$Height=900,[int]$Seconds=200,
    [ValidateRange(1024,65535)][int]$McpPort=39695
)
$ErrorActionPreference='Stop'
$Root=(Resolve-Path "$PSScriptRoot\..").Path
$Dir=Join-Path $Root 'Saved\Checks'
New-Item -ItemType Directory -Path $Dir -Force | Out-Null
$Prefix=''
if(!$Game){
    $Game='C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $Prefix='"'+$Root+'\TinyDisaster.uproject" -game '
    if($FileCache){$Prefix+='"-ddc=(InstalledEnginePak,InstalledLocal)" '}
}
$Failures=0
foreach($Case in $Scenarios){
    $Id=(Get-Date -Format 'yyyyMMdd-HHmmssfff')
    $Log="$Dir\$Id-$Case.log"
    $Line=$Prefix+"-TDPlay -$Case -TDMedium -unattended -NoLiveCoding -NoCrashDialog -NoSplash -NoP4 -forcelogflush "+'-abslog="'+$Log+'"'
    $Line+=" -ModelContextProtocolPort=$McpPort"
    if($Case -eq 'TDNightPerf'){$Line+=' -TDPerf'}
    if($Case -eq 'TDKeyboard'){$Line+=' -TDPop'}
    if($Case -eq 'TDOrders'){$Line+=' -TDEnergy'}
    if($Render){$Line+=" -windowed -ResX=$Width -ResY=$Height -ForceRes -RenderOffscreen -ExecCmds=`"DisableAllScreenMessages`""}else{$Line+=' -nullrhi -NoShaderCompile -ExecCmds="t.MaxFPS 60"'}
    if(!$Sound){$Line+=' -nosound'}
    if($English){$Line+=' -TDEnglish'}
    if($Fixed){$Line+=' -UseFixedTimeStep -FPS=30'}
    if($Uncapped){$Line+=' -TDUncapped'}
    Write-Host $Log
    $Process=Start-Process -FilePath $Game -ArgumentList $Line -WindowStyle Hidden -PassThru
    if(!$Process.WaitForExit($Seconds*1000)){
        $Process.Kill()
        Write-Warning "Timeout in $Case"
        $Failures++
    }elseif($Process.ExitCode -ne 0){$Failures++}
    if(Test-Path -LiteralPath $Log){
        $Expected=@{
            TDAdmin='TD admin PASS'
            TDNight='TD night PASS'
            TDNightPerf='TD perf .*section=all'
            TDRunChecks='TD runs PASS'
            TDFauna='TD fauna PASS'
            TDKitchen='TD kitchen PASS'
            TDKitchenCook='TD kitchen cook PASS'
            TDKitchenTransit='TD kitchen transit PASS'
            TDHideout='TD hideout PASS'
            TDGearLab='TD gearlab PASS'
            TDContracts='TD contracts PASS'
            TDEnergy='TD energy PASS'
            TDOrders='TD orders PASS'
            TDRoutine='TD routine PASS'
            TDBotCheck='TD bot PASS'
            TDWorkshop='TD workshop PASS'
            TDAfterglow='TD afterglow PASS'
            TDKeyboard='TD pop PASS'
            TDPop='TD pop PASS'
            TDHouse='TD house PASS'
            TDGear='TD gear PASS'
            TDSurvivorCheck='TD survivor PASS'
            TDShowcase='TD showcase completed'
            TDPerf='TD perf .*section=all'
            TDChaos='TD chaos summary .*pass=1'
            TDVacuum='TD vacuum test PASS'
        }
        if($Expected.ContainsKey($Case) -and !(Select-String -LiteralPath $Log -Pattern $Expected[$Case] -Quiet)){
            Write-Warning "Missing completion marker for $Case"
            $Failures++
        }
        Select-String -LiteralPath $Log -Pattern 'TD (admin|night|fauna|runs|kitchen|hideout|gearlab|contracts|energy|orders|bot|workshop|afterglow|pop|house|routine|gear|surviv|chaos summary|vacuum|perf|footing|sound bank)|Fatal error|Error: |Assertion failed|Ensure condition failed' | Select-Object -Last 25 -ExpandProperty Line
        if(Select-String -LiteralPath $Log -Pattern 'TD .*FAIL|Fatal error|Ensure condition failed|pass=0' -Quiet){$Failures++}
    }else{$Failures++}
}
if($Failures){throw "Failures during run. See logs under $Dir"}
