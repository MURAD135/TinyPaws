# Local MSIX builder. Never registers, installs, signs, publishes, or changes trust.
[CmdletBinding()]
param(
 [Parameter(Mandatory)][ValidatePattern('^r[1-9][0-9]*$')][string]$Revision,
 [Parameter(Mandatory)][ValidatePattern('^[a-z0-9-]{1,32}$')][string]$Run,
 [switch]$UsePartnerIdentity,
 [string]$IdentityFile
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$kitRoot=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Windows Kits\10\bin'
$kit=Get-ChildItem -LiteralPath $kitRoot -Directory | Where-Object {
 $_.Name -match '^10\.0\.\d+\.\d+$' -and (Test-Path "$($_.FullName)\x64\makeappx.exe") -and (Test-Path "$($_.FullName)\x64\makepri.exe")
} | Sort-Object {[Version]$_.Name} -Descending | Select-Object -First 1
if(!$kit){throw 'Install the Windows SDK packaging tools first'}
$bin=Join-Path $kit.FullName x64
$release=Join-Path $root "UserTesting\v0.5.0-alpha.1\$Revision"
$exe=Get-Item -LiteralPath "$release\TinyPaws.exe"
$hash=(Get-FileHash -LiteralPath $exe.FullName).Hash
if($exe.LinkType -or $exe.VersionInfo.ProductVersion -cne '0.5.0-alpha.1' -or
   ($hash+'  TinyPaws.exe') -cnotin (Get-Content "$release\SHA256SUMS.txt") -or
   ($hash+'  TinyPaws.exe') -cnotin (Get-Content "$root\evidence\a50\$Revision-build\inputs.log")){throw 'Unverified package input'}
[xml]$manifest=Get-Content -LiteralPath "$PSScriptRoot\AppxManifest.xml" -Raw
$identity=$manifest.Package.Identity
$properties=$manifest.Package.Properties
$kind='validation-only'
if($UsePartnerIdentity){
 if(!$IdentityFile){throw 'Missing Partner Center identity file'}
 $item=Get-Item -LiteralPath $IdentityFile
 if($item.LinkType -or $item.Length -gt 8192){throw 'Unexpected identity file'}
 $partner=Get-Content -Raw -LiteralPath $item.FullName |ConvertFrom-Json -AsHashtable
 if(($partner.Keys|Sort-Object) -join ',' -cne 'DisplayName,Name,Publisher,PublisherDisplayName,Version'){throw 'Expected exactly five public identity fields'}
 foreach($value in $partner.Values){if($value -isnot [string] -or [string]::IsNullOrWhiteSpace($value) -or
       $value -match '[\x00-\x1F<>]|(?i)example|placeholder|validationonly|local layout check|replace.me'){throw 'Invalid identity value'}}
 if($partner.DisplayName -cne 'TinyPaws' -or $partner.Name -notmatch '^[A-Za-z0-9.-]{3,50}$' -or
    $partner.Publisher -notmatch '^CN=.{2,300}$' -or $partner.PublisherDisplayName.Length -gt 256 -or
    $partner.Version -notmatch '^[1-9]\d{0,4}\.\d{1,5}\.\d{1,5}\.0$' -or
    @($partner.Version.Split('.')|Where-Object {[int]$_ -gt 65535}).Count){throw 'Check the reserved name, public identity and numeric Store version'}
 $identity.Name=$partner.Name
 $identity.Publisher=$partner.Publisher
 $identity.Version=$partner.Version
 $properties.PublisherDisplayName=$partner.PublisherDisplayName
 $kind='partner-review'
}elseif($IdentityFile){throw 'Partner data requires explicit UsePartnerIdentity'}
elseif($identity.Name -cne 'TinyPaws.ValidationOnly' -or $identity.Publisher -cne 'CN=Local Layout Check' -or
       $properties.PublisherDisplayName -cne 'Local layout check'){throw 'Local test identity must be distinct'}
$target=New-Item -ItemType Directory -Path "$root\build\store-$Revision-$Run"
$layout=New-Item -ItemType Directory -Path "$target\layout"
$art=New-Item -ItemType Directory -Path "$layout\Assets"
$pack=Join-Path $target.FullName "TinyPaws-0.5.0-alpha.1-$Revision-x64-$kind.msix"
function Invoke-PackageTool([string]$Tool,[string]$Step,[string[]]$Arguments){
 $log=& (Join-Path $bin $Tool) @Arguments 2>&1
 $code=$LASTEXITCODE
 ($log|ForEach-Object {([string]$_).Replace([string][char]0,'')}) |Set-Content -Encoding utf8 "$target\$Step.log"
 if($code){Get-Content "$target\$Step.log" -Tail 15; throw "SDK failure in $Step ($code)"}
}
$manifest.Save("$layout\AppxManifest.xml")
Copy-Item -LiteralPath $exe.FullName -Destination "$layout\TinyPaws.exe"
foreach($unit in @{StoreLogo=50;Square44x44Logo=44;Square150x150Logo=150}.GetEnumerator()){
 foreach($scale in 100,125,150,200,400){
  $asset=Get-Item -LiteralPath "$PSScriptRoot\Assets\$($unit.Key).scale-$scale.png"
  $raw=[IO.File]::ReadAllBytes($asset.FullName)
  $size=[int][Math]::Floor(($unit.Value*$scale+50)/100)
  if($asset.LinkType -or [Convert]::ToHexString($raw,0,8) -cne '89504E470D0A1A0A' -or
    [Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($raw,16)) -ne $size -or
    [Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($raw,20)) -ne $size){throw 'Logo verification failed'}
  Copy-Item -LiteralPath $asset.FullName -Destination $art
 }
}
foreach($locale in 'en-US','ar-SA'){
 $folder=New-Item -ItemType Directory -Path "$target\resources\Strings\$locale"
 Copy-Item -LiteralPath "$PSScriptRoot\Strings\$locale\Resources.resw" -Destination $folder
}
# MakePRI receives only the two string tables and the 15 reviewed visual assets.
Copy-Item -LiteralPath "$layout\Assets" -Destination "$target\resources" -Recurse
Invoke-PackageTool makepri.exe create-config @('createconfig','/cf',"$target\priconfig.xml",'/dq','en-US')
[xml]$config=Get-Content -Raw "$target\priconfig.xml"
foreach($node in @($config.SelectNodes('//packaging'))){[void]$node.ParentNode.RemoveChild($node)}
$config.Save("$target\priconfig.xml")
Invoke-PackageTool makepri.exe index @('new','/pr',"$target\resources",'/cf',"$target\priconfig.xml",'/mn',"$layout\AppxManifest.xml",'/of',"$layout\resources.pri")
Invoke-PackageTool makepri.exe dump @('dump','/if',"$layout\resources.pri",'/of',"$target\resources.xml",'/dt','detailed')
$pri=Get-Content "$target\resources.xml" -Raw
foreach($key in 'AppDescription','ar-SA','en-US','StoreLogo','Square44x44Logo','Square150x150Logo'){
 if(!$pri.Contains($key,[StringComparison]::OrdinalIgnoreCase)){throw "Missing resource $key"}
}
Invoke-PackageTool makeappx.exe pack @('pack','/d',$layout.FullName,'/p',$pack,'/h','SHA256')
Invoke-PackageTool makeappx.exe unpack @('unpack','/p',$pack,'/d',"$target\checked")
$archive=[IO.Compression.ZipFile]::OpenRead($pack)
try{
 $expected=@(Get-ChildItem -LiteralPath $layout -File -Recurse|ForEach-Object {[IO.Path]::GetRelativePath($layout.FullName,$_.FullName).Replace('\','/')})
 $actual=@($archive.Entries|ForEach-Object {$_.FullName.Replace('\','/')})
 $delta=Compare-Object -ReferenceObject ($expected+@('AppxBlockMap.xml','[Content_Types].xml')) -DifferenceObject $actual -CaseSensitive
 if($delta){$delta; throw 'Unexpected MSIX member'}
}finally{$archive.Dispose()}
foreach($key in $expected){
 if((Get-FileHash -LiteralPath "$layout\$key").Hash -cne (Get-FileHash -LiteralPath "$target\checked\$key").Hash){throw "Unpack mismatch $key"}
}
[xml]$checked=Get-Content "$target\checked\AppxManifest.xml" -Raw
$app=$checked.Package.Applications.Application
if($app.Executable -cne 'TinyPaws.exe' -or $app.EntryPoint -cne 'Windows.FullTrustApplication' -or
   $checked.Package.Identity.ProcessorArchitecture -cne 'x64' -or
   $checked.Package.Identity.Name -cne $identity.Name -or $checked.Package.Identity.Publisher -cne $identity.Publisher -or
   $checked.Package.Identity.Version -cne $identity.Version -or
   $checked.Package.Properties.PublisherDisplayName -cne $properties.PublisherDisplayName -or
   $checked.Package.Capabilities.ChildNodes.Count -ne 1 -or
   $checked.Package.Capabilities.FirstChild.GetAttribute('Name') -cne 'runFullTrust'){throw 'Unexpected identity, application or capabilities'}
[ordered]@{sdk=$kit.Name;kind=$kind;package=[IO.Path]::GetFileName($pack);exeSha256=$hash;msixSha256=(Get-FileHash $pack).Hash;
  packageBytes=(Get-Item $pack).Length;version=$identity.Version;members=$actual.Count;assets=15;locales=@('en-US','ar-SA');capability='runFullTrust';
  signed=$false;installed=$false;certified=$false;published=$false}|ConvertTo-Json|Tee-Object "$target\review.json"
