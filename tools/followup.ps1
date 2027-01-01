[CmdletBinding()]param(
  [Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision,
  [Parameter(Mandatory)][ValidatePattern('^[a-z0-9-]+$')][string]$Run,
  [ValidateSet('panels','motion','all')][string]$Suite='all')
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$base=Join-Path $root 'evidence\a50'
$trial=New-Item -ItemType Directory -Path "$base\$Revision-followup-$Run"
$previous="$root\UserTesting\v0.4.0-alpha.1\r2"
$current="$root\UserTesting\v0.5.0-alpha.1\$Revision"
$probe="$root\build\followup.exe"
$probeHash=(Get-FileHash $probe).Hash
if(($probeHash+'  followup.exe') -cne (Get-Content "$base\followup-approved.log" -Raw).Trim()){throw 'Reader changed'}
$oldZip='18AE035D2A07C7C7D499AB4C399A76299A6425802DDC0215EAC10555ACA6293A'
$oldExe='4459473E4C9064FBF5E7856A74837D76556F10A9604C0647F288BF7486A9292D'
$newZip="TinyPaws-0.5.0-alpha.1-$Revision-win-x64.zip"
$exeHash=(Get-FileHash "$current\TinyPaws.exe").Hash
$zipHash=(Get-FileHash "$current\$newZip").Hash
$records=Get-Content "$current\SHA256SUMS.txt"
if(($exeHash+'  TinyPaws.exe') -cnotin $records -or ($zipHash+'  '+$newZip) -cnotin $records -or
 ($exeHash+'  TinyPaws.exe') -cnotin (Get-Content "$base\$Revision-build\inputs.log")){throw 'Wrong release'}
$tests=@()
if($Suite -ne 'motion'){$tests+=@('panels-prior1','panels-modern1','panels-modern2','panels-prior2')}
if($Suite -ne 'panels'){$tests+=@('motion-prior1','motion-modern1','motion-modern2','motion-prior2')}
$failed=@()
foreach($label in $tests){
 if(Get-Process -Name TinyPaws -ErrorAction SilentlyContinue){throw 'Existing instance. Leave it alone.'}
 $test=$label.Split('-')[0]
 $prior=$label.Contains('prior')
 $kind=if($prior){'prior'}else{'modern'}
 $file=if($prior){"$previous\TinyPaws-0.4.0-alpha.1-r2-win-x64.zip"}else{"$current\$newZip"}
 $expectedZip=if($prior){$oldZip}else{$zipHash}
 $expectedExe=if($prior){$oldExe}else{$exeHash}
 if((Get-FileHash $file).Hash -cne $expectedZip -or (Get-FileHash $probe).Hash -cne $probeHash){throw 'File changed'}
 $out=New-Item -ItemType Directory -Path "$trial\$label"
 Expand-Archive -LiteralPath $file -DestinationPath $out
 if((Get-FileHash "$out\TinyPaws.exe").Hash -cne $expectedExe -or
    ((Get-ChildItem -LiteralPath $out -Force | Sort-Object Name).Name -join ',') -cne 'portable.mode,START.txt,TinyPaws.exe'){
  throw 'Unverified extraction'
 }
 "$label $expectedZip $expectedExe $probeHash" | Set-Content "$out\identity.log"
 Push-Location $out
 try{
  "Start $label"
  & $probe $test $kind --simulate-display | Tee-Object observation.log
  $rc=$LASTEXITCODE
  "exit=$rc" | Set-Content result.log
  if($rc -or !(Select-String -SimpleMatch 'PASS orderly exit' -Path observation.log)){$failed+=$label}
 }finally{Pop-Location}
}
if($failed.Count){throw "Follow-up failures retained $failed"}
"PASS $($tests.Count) retention or motion comparisons"
