param([Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision,[Parameter(Mandatory)][ValidatePattern('^[a-z0-9-]+$')][string]$Run)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$dir="$root\evidence\a50\$Revision-compare-$Run"
$new=(Get-Content "$root\evidence\a50\$Revision-build\inputs.log"|Where-Object {$_ -cmatch '^[0-9A-F]{64}  TinyPaws\.exe$'}).Substring(0,64)
$old='4459473E4C9064FBF5E7856A74837D76556F10A9604C0647F288BF7486A9292D'
$trials=@('old1','new1','new2','old2','old3','new3')
$labels='sleep,sit,walk,run,interaction,panel_open,panel_closed,paused,hidden'
$rows=Import-Csv "$dir\results.csv"
if($rows.Count -ne 54){throw 'Expected all 54 intervals'}
foreach($name in $trials){
 $identity=(Get-Content "$dir\$name\identity.log" -Raw).Trim().Split(' ')
 $expected=if($name.StartsWith('old')){$old}else{$new}
 if($identity.Count -ne 3 -or $identity[0] -cne $name -or $identity[2] -cne $expected){throw "Run identity $name"}
 $matrix=Get-Content -Raw "$dir\$name\matrix.log"
 if($matrix -match 'FAIL' -or $matrix -notmatch 'PASS process exit' -or $matrix -notmatch 'PASS every interaction acknowledged' -or $matrix -notmatch 'PASS no timer'){throw "Incomplete matrix $name"}
 $raw=Import-Csv "$dir\$name\samples.csv"
 $actual=@($rows|Where-Object test -ceq $name)
 if(($actual.case -join ',') -cne $labels -or ($raw.case -join ',') -cne $labels){throw "Missing rows for $name"}
 for($i=0;$i -lt 9;$i++){
  $a=$actual[$i]
  $b=$raw[$i]
  if($a.seconds -cne $b.dt_s -or $a.cpu_pct -cne $b.cpu_pct -or $a.pws_B -cne $b.pws_B -or $a.ws_B -cne $b.ws_B -or
     $a.private_B -cne $b.private_B -or $a.updates -cne $b.updates -or $a.signals -cne $b.timerSignals -or
     $a.writes -cne $b.ioWrite_B -or $a.load -cne $b.systemBusy_pct -or [int]$b.drawErrors -or [double]$a.seconds -lt 12 -or
     [double]$a.cpu_pct -lt 0 -or [int64]$a.pws_B -le 0 -or [int64]$a.pws_B -gt [int64]$a.ws_B){throw "Mismatch at $name/$i"}
 }
}
function Get-Triplet([object[]]$Samples,[string]$Column,[double]$Unit=1.0){
 $v=@($Samples|ForEach-Object {[double]$_.$Column / $Unit}|Sort-Object)
 if($v.Count -ne 3){throw 'Triplet required'}
 [ordered]@{min=$v[0];median=$v[1];max=$v[2]}
}
$summary=foreach($case in $labels.Split(',')){
 $data=[ordered]@{case=$case}
 foreach($tag in 'old','new'){
  $s=@($rows|Where-Object {$_.case -ceq $case -and $_.test.StartsWith($tag)})
  $timing=@()
  foreach($r in $s){
   $metric=Select-String -LiteralPath "$dir\$($r.test)\matrix.log" -Pattern "^interval_ms case=$case n=([0-9]+) p50=([\d.]+) p95=([\d.]+) p99=([\d.]+) max=([\d.]+)"
   if($metric){$timing+=[pscustomobject]@{p95=[double]$metric.Matches[0].Groups[3].Value}}
  }
  $data[$tag]=[ordered]@{cpu=Get-Triplet $s cpu_pct;pwsMiB=Get-Triplet $s pws_B 1MB;system=Get-Triplet $s load;updates=Get-Triplet $s updates;signals=Get-Triplet $s signals;writeBytes=Get-Triplet $s writes;p95ms=if($timing.Count){Get-Triplet $timing p95}}
 }
 $data.deltaPwsKiB=1024*($data.new.pwsMiB.median-$data.old.pwsMiB.median)
 $data.deltaCpuPoints=$data.new.cpu.median-$data.old.cpu.median
 $data
}
$summary |ConvertTo-Json -Depth 8
