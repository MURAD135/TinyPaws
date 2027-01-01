[CmdletBinding()]param([Parameter(Mandatory)][ValidatePattern('^[a-z0-9-]+$')][string]$Run)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$destination=New-Item -ItemType Directory "$root\evidence\a50\raster-$Run"
$bin="$root\build\raster.exe"
$identity=(Get-FileHash $bin).Hash
$frames=(Get-FileHash "$root\art\core.png").Hash
if(($frames+'  core.png') -cnotin (Get-Content "$root\evidence\a50\r3-build\inputs.log")){throw 'Unexpected common image'}
@("$identity  raster.exe","$frames  core.png")|Set-Content "$destination\identity.log"
$failures=@()
$results=@()
foreach($n in 96,160){
 $sum=$null
 foreach($pass in 1,2){
  $list=if($pass -eq 1){0,1,2,3}else{3,2,1,0}
  foreach($engine in $list){
   if((Get-FileHash $bin).Hash -cne $identity){throw 'Raster helper changed'}
   $label="size-$n-pass-$pass-engine-$engine"
   $log=& $bin $engine $n |Tee-Object "$destination\$label.log"
   $code=$LASTEXITCODE
   $ok=($code -eq 0 -and $log -ccontains 'frames=52 mismatchedPixels=0 mismatchedAlpha=0' -and
    $log[-1] -cmatch "^engine=$engine n=$n samples=52000 checksum=(\d+) ")
   if(!$ok){$failures+=$label;$log|Select-Object -Last 2;continue}
   if(!$sum){$sum=$Matches[1]}
   if($Matches[1] -cne $sum){$failures+=$label;continue}
   $values=[ordered]@{pass=$pass}
   foreach($part in $log[-1].Split(' ')){ $key,$value=$part.Split('=');$values[$key]=$value }
   $results+=[pscustomobject]$values
   "$label p99_us="+$values.p99_us
  }
 }
}
$results|Export-Csv "$destination\results.csv" -Encoding utf8
if($failures.Count -or $results.Count -ne 16){throw "Mismatch retained $failures"}
"PASS 16 independent launches with exact image and sample checksums"
