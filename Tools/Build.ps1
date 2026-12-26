param([string]$Engine="C:\Program Files\Epic Games\UE_5.9\Engine", [switch]$Game, [switch]$Package, [string]$Archive)
$ErrorActionPreference='Stop'
$Root = (Resolve-Path "$PSScriptRoot\..").Path
$Base = Split-Path -Parent $Root
$AliasDrive=$null
$Project=Join-Path $Root 'TinyDisaster.uproject'
if ($Root -match '[^\x00-\x7f]'){
    # cl.exe can corrupt non-ASCII paths embedded in response files.
    $Existing=(& subst.exe) | Where-Object {$_.EndsWith("=> $Base",[StringComparison]::OrdinalIgnoreCase)} | Select-Object -First 1
    if($Existing){ $AliasPath=$Existing.Substring(0,2) }
    else{
        $AliasPath=@('T:','V:','Y:','Z:') | Where-Object {!(Test-Path "$_\")} | Select-Object -First 1
        if(!$AliasPath){ throw 'No free drive letter. Use an ASCII checkout path.' }
        & subst.exe $AliasPath $Base
        if($LASTEXITCODE){throw 'Cannot map the project parent directory'}
        $AliasDrive=$AliasPath
    }
    $Project="$AliasPath\$(Split-Path -Leaf $Root)\TinyDisaster.uproject"
}
try{
    $Targets=if($Package){'TinyDisasterEditor','TinyDisaster'}elseif($Game){'TinyDisaster'}else{'TinyDisasterEditor'}
    foreach($Target in $Targets){
        & "$Engine\Build\BatchFiles\Build.bat" $Target Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5 -NoUBA
        if($LASTEXITCODE){throw "$Target compilation failed ($LASTEXITCODE)"}
    }
    if($Package){
        if(!$Archive){$Archive=Join-Path (Split-Path $Project) 'Saved\Release'}
        & "$Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -noP4 -installed -platform=Win64 -clientconfig=Development -skipbuild -nocompileeditor -unattended -utf8output -cook -stage -pak -iostore -compressed -archive "-archivedirectory=$Archive" -map=/Game/Maps/LivingRoom
        if($LASTEXITCODE){throw "Packaging failed ($LASTEXITCODE)"}
    }
} finally {
    if($AliasDrive){& subst.exe $AliasDrive /D}
}
