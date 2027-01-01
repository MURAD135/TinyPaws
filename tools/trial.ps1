param([Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision,
 [Parameter(Mandatory)][ValidateSet('ui','social','energy','games','platforms','group','matrix','footprint','scenarios','soak','duo120','launch','portable')][string]$Trial,
 [ValidatePattern('^[a-z0-9-]+$')][string]$Attempt='first',[switch]$AllowSimulation)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$release=Join-Path $root "UserTesting\v0.5.0-alpha.1\$Revision"
$base=Join-Path $root "evidence\a50"
$inputs=Get-Content "$base\$Revision-build\inputs.log"
$checks=Get-Content "$release\SHA256SUMS.txt"
if(Get-Process TinyPaws -ErrorAction SilentlyContinue){throw 'Active instance. Leave it alone.'}
function Assert-InputFile([string]$File,[string[]]$Records) {
 $record=(Get-FileHash -LiteralPath $File).Hash+'  '+[IO.Path]::GetFileName($File)
 if($record -cnotin $Records){throw 'Unverified input'}
}
$zip=Join-Path $release "TinyPaws-0.5.0-alpha.1-$Revision-win-x64.zip"
Assert-InputFile $zip $checks
Assert-InputFile "$release\TinyPaws.exe" $checks
foreach($name in 'probe','start','scenarios','display'){Assert-InputFile "$root\build\$name.exe" $inputs}
$tag=if($Attempt -eq 'first'){''}else{"-$Attempt"}
$dir=New-Item -ItemType Directory -Path "$base\$Revision-$Trial$tag"
if($Trial -eq 'launch'){$cwd=$release}
else{
 Expand-Archive -LiteralPath $zip -DestinationPath $dir.FullName
 $cwd=$dir.FullName
}
Assert-InputFile "$cwd\TinyPaws.exe" $inputs
Assert-InputFile "$cwd\TinyPaws.exe" $checks
Push-Location $cwd
try {
 & "$root\build\display.exe" | Tee-Object "$dir\display.log"
 $params=@()
 if($Trial -eq 'launch'){$helper='start';$params+= 'standalone'}
 elseif($Trial -eq 'portable'){$helper='probe';$params+='launch-only'}
 else{
  if($Trial -eq 'scenarios'){$helper='scenarios'}else{$helper='probe';$params+=$Trial}
  if($AllowSimulation){$params+='--simulate-display'}
 }
 & "$root\build\$helper.exe" @params | Tee-Object "$dir\$Trial.log"
 $code=$LASTEXITCODE
 "exit=$code" | Tee-Object "$dir\result.log"
 if($code -ne 0){throw "Trial $Trial failed with code $code"}
}finally{Pop-Location}
