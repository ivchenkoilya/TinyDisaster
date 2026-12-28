param([string]$Engine="C:\Program Files\Epic Games\UE_5.9\Engine", [switch]$Game, [switch]$Package, [string]$Archive, [switch]$Shipping, [switch]$FileCache)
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
    $Config=if($Shipping){'Shipping'}else{'Development'}
    $Targets=if($Package){'TinyDisasterEditor','TinyDisaster'}elseif($Game){'TinyDisaster'}else{'TinyDisasterEditor'}
    foreach($Target in $Targets){
        $TargetConfig=if($Target -eq 'TinyDisasterEditor'){'Development'}else{$Config}
        & "$Engine\Build\BatchFiles\Build.bat" $Target Win64 $TargetConfig "-Project=$Project" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5 -NoUBA
        if($LASTEXITCODE){throw "$Target compilation failed ($LASTEXITCODE)"}
    }
    if($Package){
        if(!$Archive){
            $OutputName=if($Shipping){'LittleSurvivors'}else{'Release'}
            $Archive=Join-Path (Split-Path $Project) "Saved\$OutputName"
        }
        $Extra=if($Shipping){@('-nodebuginfo','-prereqs')}else{@()}
        if($FileCache){$Extra+=@('-AdditionalCookerOptions=-ddc=(InstalledEnginePak,InstalledLocal) -SkipZenStore -ModelContextProtocolPort=39698')}
        & "$Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -noP4 -installed -platform=Win64 "-clientconfig=$Config" -skipbuild -nocompileeditor -unattended -utf8output -cook -stage -pak -iostore -compressed -archive "-archivedirectory=$Archive" -map=/Game/Maps/LivingRoom @Extra
        if($LASTEXITCODE){throw "Packaging failed ($LASTEXITCODE)"}
    }
} finally {
    if($AliasDrive){& subst.exe $AliasDrive /D}
}
