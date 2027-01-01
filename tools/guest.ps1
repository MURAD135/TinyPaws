param([Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision,[Parameter(Mandatory)][ValidatePattern('^[a-z0-9-]+$')][string]$Run)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$src=Join-Path $root "UserTesting\v0.5.0-alpha.1\$Revision"
$dir=Join-Path $root "evidence\guest-alpha50-$Run"
if(Test-Path -LiteralPath $dir){throw 'New folder required'}
$inputDir=New-Item -ItemType Directory -Path "$dir\input"
$out=New-Item -ItemType Directory -Path "$dir\output"
$zip=Get-Item "$src\*.zip"
Copy-Item -LiteralPath $zip.FullName -Destination "$inputDir\candidate.zip"
$hash=(Get-FileHash "$src\TinyPaws.exe").Hash
$archive=(Get-FileHash $zip).Hash
$probe=(Get-FileHash "$root\build\probe.exe").Hash
Copy-Item -LiteralPath "$root\build\probe.exe" -Destination $inputDir
$records=Get-Content "$src\SHA256SUMS.txt"
if(($hash+'  TinyPaws.exe') -cnotin $records -or ($archive+'  '+$zip.Name) -cnotin $records -or
 ($probe+'  probe.exe') -cnotin (Get-Content "$root\evidence\a50\$Revision-build\inputs.log")){throw 'Wrong input'}
# Only the two verified inputs cross into this disposable instance.
# Launch checks are explicit wsb exec commands after verifying guest identity.
if((Get-FileHash "$inputDir\candidate.zip").Hash -cne $archive -or (Get-FileHash "$inputDir\probe.exe").Hash -cne $probe){throw 'Copy mismatch'}
$inXml=[Security.SecurityElement]::Escape($inputDir.FullName)
$outXml=[Security.SecurityElement]::Escape($out.FullName)
$config="<Configuration><VGpu>Disable</VGpu><Networking>Disable</Networking><ClipboardRedirection>Disable</ClipboardRedirection><AudioInput>Disable</AudioInput><VideoInput>Disable</VideoInput><PrinterRedirection>Disable</PrinterRedirection><MappedFolders><MappedFolder><HostFolder>$inXml</HostFolder><SandboxFolder>C:\TPin</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder><MappedFolder><HostFolder>$outXml</HostFolder><SandboxFolder>C:\TPout</SandboxFolder><ReadOnly>false</ReadOnly></MappedFolder></MappedFolders></Configuration>"
$config | Set-Content "$dir\config.xml"
Get-FileHash "$inputDir\*" | ForEach-Object { $_.Hash+'  '+[IO.Path]::GetFileName($_.Path) } | Set-Content "$dir\inputs.txt"
wsb.exe start --config $config --raw | Tee-Object -FilePath "$dir\session.json"
if($LASTEXITCODE){throw 'Could not start test guest'}
$sessionId=(Get-Content -LiteralPath "$dir\session.json" -Raw | ConvertFrom-Json).Id
if($sessionId -notmatch '^[a-f0-9]{8}(-[a-f0-9]{4}){3}-[a-f0-9]{12}$'){throw 'Invalid guest identity'}
$connection=Start-Process -WindowStyle Hidden -FilePath wsb.exe -ArgumentList "connect --id $sessionId --raw" -PassThru -RedirectStandardOutput "$dir\connect.log" -RedirectStandardError "$dir\connect-error.log"
"Test connection $($connection.Id)"
