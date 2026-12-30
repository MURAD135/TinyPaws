param([Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision)
$ErrorActionPreference='Stop'
$dir=Join-Path $PSScriptRoot "..\UserTesting\v0.3.0-alpha.1\$Revision"
if(Test-Path -LiteralPath $dir){throw "Existing candidate, choose a new revision"}
$portable=New-Item -Path "$dir\Portable" -ItemType Directory
Copy-Item -LiteralPath "$PSScriptRoot\..\build\TinyPaws.exe" -Destination $dir
Copy-Item -LiteralPath "$dir\TinyPaws.exe" -Destination $portable
'Portable settings next to TinyPaws.exe' | Set-Content -LiteralPath "$portable\portable.mode" -Encoding ascii
Copy-Item -LiteralPath "$PSScriptRoot\..\START.txt" -Destination $portable
$zip="$dir\TinyPaws-0.3.0-alpha.1-$Revision-win-x64.zip"
Compress-Archive -Path "$portable\*" -DestinationPath $zip -CompressionLevel Optimal
Get-FileHash -LiteralPath @("$dir\TinyPaws.exe",$zip) | ForEach-Object { $_.Hash+'  '+[IO.Path]::GetFileName($_.Path) } | Tee-Object -FilePath "$dir\SHA256SUMS.txt"
(Get-Item -LiteralPath "$dir\TinyPaws.exe",$zip) | Select-Object Name,Length
