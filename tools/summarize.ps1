param([Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision,[switch]$Cadenced,[switch]$Repeat,[switch]$Pair,
 [ValidatePattern('^[a-z0-9-]{1,24}$')][string]$Attempt='first')
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$name=if($Pair){'duo120'}else{'soak'}
$minSeconds=if($Pair){7200}else{1800}
$minCount=if($Pair){719}else{179}
$expected=if($Pair){'two-autonomous'}else{'autonomous'}
$folder=Join-Path $root "evidence\a50\$Revision-$name"
if($Attempt -cne 'first'){
 if($Cadenced -or $Repeat){throw 'Choose exactly one trial suffix'}
 $folder+="-$Attempt"
}
if($Cadenced){$folder+='-cadenced'}
if($Repeat){if(!$Cadenced){throw 'Repeat requires timed sampler'};$folder+='-repeat'}
$hash=(Get-FileHash -LiteralPath "$root\UserTesting\v0.5.0-alpha.1\$Revision\TinyPaws.exe").Hash
if((Get-FileHash "$folder\TinyPaws.exe").Hash -cne $hash){throw 'Soak executable differs'}
$log=Get-Content "$folder\$name.log" -Raw
$rows=@(Import-Csv "$folder\endurance.csv")
if($Pair -and $log -notmatch 'PASS pair retained through extended trial'){throw 'Pair lost'}
if($rows.Count -lt $minCount -or $log -notmatch 'PASS coverage' -or $log -notmatch 'PASS process exit' -or $log -notmatch 'PASS renderer' -or $log -notmatch 'exit=0' -or $log -match 'FAIL'){throw 'Incomplete run'}
if($log -notmatch "endurance samples=$($rows.Count) wall="){throw 'Log length mismatch'}
$poses=@('Walk','Run','Idle','Sit','Sleeping','Wake','Jump','Land','Fall','Carry','Happy','Play','Yawn','Stretch','Groom','Sniff','Bat','Pivot','Crouch','Dizzy','Shaken','Settle','Bow','Peer','Nuzzle','Nest','Listen','Eat','Tuck','Hop','Wiggle','Reach','ShakeOff')
$header=Get-Content -Raw "$root\src\poses.hpp"
$enums=([regex]::Match($header,'(?s)enum Pose\s*\{(.*?)\bCount\b')).Groups[1].Value.Split(',',[StringSplitOptions]::RemoveEmptyEntries) | ForEach-Object { $_.Trim() } | Where-Object {$_}
if(($poses -join ',') -cne ($enums -join ',')){throw 'Pose identities do not match'}
$prev=0.0
$worst=0.0
$cpu=0.0
$range=@{}
foreach($r in $rows){
 $elapsed=[double]$r.elapsed_s
 $delta=[double]$r.dt_s
 if($r.case -cne $expected -or $elapsed -le $prev -or $delta -le 0 -or $delta -gt 20 -or
    [math]::Abs($elapsed-$prev-$delta) -gt 0.001 -or [int]$r.drawErrors -ne 0 -or [int]$r.pose -notin (0..($poses.Count-1)) -or
    [int64]$r.pws_B -le 0 -or [int64]$r.pws_B -gt 20MB -or [int64]$r.pws_B -gt [int64]$r.ws_B -or
    [int]$r.updates -lt 0 -or [int]$r.timerSignals -lt 0 -or [double]$r.cpu_pct -lt 0 -or [double]$r.cpu_pct -gt 100){throw "Invalid sample near $prev"}
 $worst=[math]::Max($worst,$delta)
 $prev=$elapsed
 $cpu+=[double]$r.cpu_pct*$delta
}
if($prev -lt $minSeconds){throw 'Duration short'}
foreach($k in 'ws_B','pws_B','private_B','threads','handles','gdi','user','cpu_pct'){
 $nums=@($rows | ForEach-Object {[double]$_.$k})
 $stats=$nums | Measure-Object -Minimum -Maximum
 $range[$k]=[ordered]@{start=$nums[0];minimum=$stats.Minimum;maximum=$stats.Maximum;end=$nums[-1]}
}
$totals=@{}
foreach($k in 'updates','timerSignals','ioRead_B','ioWrite_B','drawErrors'){
 $totals[$k]=($rows | Measure-Object $k -Sum).Sum
}
if($totals.updates -lt 100){throw 'No progress'}
[ordered]@{revision=$Revision;sha256=$hash;durationSeconds=$prev;worstGapSeconds=$worst;samples=$rows.Count;weightedCpuPct=$cpu/$prev;range=$range;total=$totals;sampledPoses=($rows | Group-Object pose | Select-Object Name,Count)} | ConvertTo-Json -Depth 4
