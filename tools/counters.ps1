# A read-only snapshot of the independently hosted test PID. No vendor device API.
[CmdletBinding()]param(
 [Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision,
 [Parameter(Mandatory)][ValidatePattern('^(soak|duo120)(-[a-z0-9-]+)?$')][string]$Trial,
 [Parameter(Mandatory)][ValidatePattern('^[0-9]{1,2}$')][string]$Sample)
$ErrorActionPreference='Stop'
$base=(Resolve-Path "$PSScriptRoot\..\evidence\a50").Path
$run="$base\$Revision-$Trial"
$log="$run\counters$Sample.json"
if(Test-Path -LiteralPath $log){throw 'Allocate a new sample'}
$p=Get-Process -Name TinyPaws
$exe=(Resolve-Path "$run\TinyPaws.exe").Path
$sha=(Get-FileHash -LiteralPath $exe).Hash
if(@($p).Count -ne 1 -or $p.Path -ne $exe -or ($sha+'  TinyPaws.exe') -cnotin (Get-Content "$base\$Revision-build\inputs.log")){throw 'Not the isolated test'}
$data=Get-CimInstance Win32_PerfFormattedData_PerfProc_Process -Filter "IDProcess=$($p.Id)"
if(!$data){throw 'No performance counter instance'}
$cpu=Get-CimInstance Win32_Processor | Select-Object -First 1
$os=Get-CimInstance Win32_OperatingSystem
$gpu=[ordered]@{source='WDDM PID counters';engineInstances=$null;sumEnginePct=$null;memoryInstances=$null;dedicatedB=$null;sharedB=$null}
$prefix="pid_$($p.Id)_"
try{
 $eng=@(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -Filter "Name LIKE '$prefix%'"|Where-Object {$_.Name.StartsWith($prefix)})
 $gpu.engineInstances=$eng.Count
 if($eng.Count){$gpu.sumEnginePct=($eng | Measure-Object UtilizationPercentage -Sum).Sum}
}catch{$gpu.engineInstances='unavailable'}
try{
 $mem=@(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory -Filter "Name LIKE '$prefix%'"|Where-Object {$_.Name.StartsWith($prefix)})
 $gpu.memoryInstances=$mem.Count
 if($mem.Count){
  $gpu.dedicatedB=($mem | Measure-Object DedicatedUsage -Sum).Sum
  $gpu.sharedB=($mem | Measure-Object SharedUsage -Sum).Sum
 }
}catch{$gpu.memoryInstances='unavailable'}
$tcp=$null
$udp=$null
# A successful query with no matching endpoints is counted separately from a provider error.
try{$tcp=@(Get-CimInstance -Namespace root/StandardCimv2 -ClassName MSFT_NetTCPConnection -Filter "OwningProcess=$($p.Id)").Count}catch{}
try{$udp=@(Get-CimInstance -Namespace root/StandardCimv2 -ClassName MSFT_NetUDPEndpoint -Filter "OwningProcess=$($p.Id)").Count}catch{}
$p.Refresh()
if($p.HasExited -or $p.Path -ne $exe){throw 'Process stopped while reading counters'}
[ordered]@{revision=$Revision;trial=$Trial;sha256=$sha;time=[datetimeoffset]::Now.ToString('o');os=$os.Caption;build=$os.BuildNumber;cpu=$cpu.Name;physical=$cpu.NumberOfCores;logical=$cpu.NumberOfLogicalProcessors;ramMiB=[math]::Round($os.TotalVisibleMemorySize/1024);second=[math]::Round(((Get-Date)-$p.StartTime).TotalSeconds);kernelPlusUserSeconds=$p.TotalProcessorTime.TotalSeconds;WS=$data.WorkingSet;privateWS=$data.WorkingSetPrivate;privateBytes=$data.PrivateBytes;handles=$data.HandleCount;threads=$data.ThreadCount;tcp=$tcp;udp=$udp;gpu=$gpu}|ConvertTo-Json -Depth 3|Tee-Object $log
