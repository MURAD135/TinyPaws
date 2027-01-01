# Prepare an isolated candidate from a fresh Windows source checkout.
# This does not launch the pet, upload an archive, sign files or install anything.
[CmdletBinding()]param([Parameter(Mandatory)][ValidatePattern('^r[1-9][0-9]{0,3}$')][string]$Revision)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$base=Join-Path $root 'evidence\a50'
$proof=Join-Path $base "$Revision-build"
$stage=Join-Path $root "UserTesting\v0.5.0-alpha.1\$Revision"
if((Test-Path -LiteralPath $proof) -or (Test-Path -LiteralPath $stage)){throw 'Use a new revision or fresh checkout'}
foreach($dir in 'build','UserTesting','UserTesting\v0.5.0-alpha.1','evidence','evidence\a50'){
 $path=Join-Path $root $dir
 if((Test-Path -LiteralPath $path) -and (Get-Item -LiteralPath $path -Force).LinkType){throw 'Use a regular local folder'}
}
$null=New-Item -ItemType Directory -Path $proof
Push-Location $root
try{
 foreach($task in 'test','mac-core','app','inspect','display','start-check','scenarios','probe','followup'){
  $output=@(& "$PSScriptRoot\build.ps1" $task)
  $output|Set-Content -LiteralPath "$proof\$task.log" -Encoding utf8
  if($output -match '(warning|error) (C|LNK|RC)[0-9]+|^FAIL\b'){throw "Build diagnostic $task"}
  "PASS $task"
 }
 foreach($f in 'mac-core.exe','TinyPaws.exe','display.exe','start.exe','scenarios.exe','probe.exe','followup.exe'){
  $h=(Get-FileHash -LiteralPath "$root\build\$f").Hash
  "$h  $f"|Add-Content -LiteralPath "$proof\inputs.log" -Encoding ascii
 }
 foreach($f in 'core.png','tabby.png','paw.ico'){
  $h=(Get-FileHash -LiteralPath "$root\art\$f").Hash
  "$h  $f"|Add-Content -LiteralPath "$proof\inputs.log" -Encoding ascii
 }
 $current=(Get-FileHash "$root\build\followup.exe").Hash+'  followup.exe'
 $record=Join-Path $base 'followup-approved.log'
 if(!(Test-Path -LiteralPath $record)){$current|Set-Content -LiteralPath $record -Encoding ascii}
 elseif((Get-Content -Raw -LiteralPath $record).Trim() -cne $current){throw 'Previous follow-up tool differs. Use a fresh checkout'}
 & "$PSScriptRoot\stage.ps1" -Revision $Revision
 & "$PSScriptRoot\verify.ps1" -Revision $Revision | Tee-Object -FilePath "$proof\verify.log"
 "Ready for local checks in UserTesting\v0.5.0-alpha.1\$Revision"
}finally{Pop-Location}
