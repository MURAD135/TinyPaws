# Three balanced pairs of independent portable extractions. Never use live settings.
[CmdletBinding()]param(
 [Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision,
 [Parameter(Mandatory)][ValidatePattern('^[a-z0-9-]+$')][string]$Run)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$trial=New-Item -ItemType Directory -Path "$root\evidence\a50\$Revision-compare-$Run"
$old="$root\UserTesting\v0.4.0-alpha.1\r2"
$new="$root\UserTesting\v0.5.0-alpha.1\$Revision"
$probe="$root\build\probe.exe"
$oldZip='18AE035D2A07C7C7D499AB4C399A76299A6425802DDC0215EAC10555ACA6293A'
$oldExe='4459473E4C9064FBF5E7856A74837D76556F10A9604C0647F288BF7486A9292D'
$refer=Get-Content "$root\evidence\a50\$Revision-build\inputs.log"
if(((Get-FileHash "$new\TinyPaws.exe").Hash+'  TinyPaws.exe') -cnotin $refer){throw 'New EXE mismatch'}
$newHashes=Get-Content "$new\SHA256SUMS.txt"
$observations=@()
foreach($name in 'old1','new1','new2','old2','old3','new3'){
 if(Get-Process -Name TinyPaws -ErrorAction SilentlyContinue){throw 'Another instance is running'}
 if(((Get-FileHash $probe).Hash+'  probe.exe') -cnotin $refer){throw 'Unexpected test reader'}
 $isOld=$name.StartsWith('old')
 $zip=if($isOld){"$old\TinyPaws-0.4.0-alpha.1-r2-win-x64.zip"}else{"$new\TinyPaws-0.5.0-alpha.1-$Revision-win-x64.zip"}
 $zipHash=(Get-FileHash -LiteralPath $zip).Hash
 if($isOld){if($zipHash -cne $oldZip){throw 'Old archive differs'}}
 elseif(($zipHash+'  '+[IO.Path]::GetFileName($zip)) -cnotin $newHashes){throw 'New archive differs'}
 $dir=New-Item -ItemType Directory -Path "$trial\$name"
 Expand-Archive -LiteralPath $zip -DestinationPath $dir.FullName
 $exe=(Get-FileHash "$dir\TinyPaws.exe").Hash
 if($isOld){if($exe -cne $oldExe){throw 'Old EXE differs'}}
 elseif(($exe+'  TinyPaws.exe') -cnotin $refer){throw 'New EXE differs'}
 "$name $zipHash $exe" | Tee-Object "$dir\identity.log"
 Push-Location $dir
 try {
  & $probe matrix --simulate-display | Tee-Object matrix.log|Where-Object {$_ -match '^(FAIL|SIMULATED|exit=)'}
  $rc=$LASTEXITCODE
  if($rc -or !(Select-String -Path matrix.log -Pattern '^PASS process exit')){throw "Matrix failed for $name"}
  $rows=Import-Csv samples.csv
  if($rows.Count -ne 9){throw 'Missing measurements'}
  foreach($row in $rows){
   if([int]$row.drawErrors -or [double]$row.dt_s -lt 12){throw 'Invalid sample'}
   $observations+=[pscustomobject]@{test=$name;case=$row.case;seconds=$row.dt_s;cpu_pct=$row.cpu_pct;ws_B=$row.ws_B;pws_B=$row.pws_B;private_B=$row.private_B;updates=$row.updates;signals=$row.timerSignals;writes=$row.ioWrite_B;load=$row.systemBusy_pct}
  }
 }finally{Pop-Location}
}
$observations|Export-Csv -Encoding utf8 -Path "$trial\results.csv"
"PASS three old/new pairs ($($observations.Count) measurements)"
