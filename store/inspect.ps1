# Offline receipt check for the validation layout only. Never registers the package.
[CmdletBinding()]param(
 [Parameter(Mandatory)][string]$Package,
 [Parameter(Mandatory)][string]$Receipt,
 [string]$PriDump)
$ErrorActionPreference='Stop'
$inputFile=Get-Item -LiteralPath $Package
$review=Get-Content -Raw -LiteralPath $Receipt |ConvertFrom-Json
if($inputFile.LinkType -or $inputFile.Length -ge 15MB -or $inputFile.Length -ne $review.packageBytes -or
 $inputFile.Name -cne $review.package -or $review.kind -cne 'validation-only' -or $review.signed -ne $false -or
 $review.installed -ne $false -or $review.certified -ne $false -or $review.published -ne $false -or
 (Get-FileHash -LiteralPath $inputFile.FullName).Hash -cne $review.msixSha256){throw 'Package receipt mismatch'}
function Read-XmlEntry([IO.Compression.ZipArchiveEntry]$Entry){
 if(!$Entry -or $Entry.Length -gt 1048576){throw 'Unexpected manifest size'}
 $stream=$Entry.Open()
 try{
  $settings=[Xml.XmlReaderSettings]::new()
  $settings.DtdProcessing=[Xml.DtdProcessing]::Prohibit
  $reader=[Xml.XmlReader]::Create($stream,$settings)
  try{
   $doc=[Xml.XmlDocument]::new()
   $doc.XmlResolver=$null
   $doc.Load($reader)
   $doc
  }finally{$reader.Dispose()}
 }finally{$stream.Dispose()}
}
$assets=Get-ChildItem -LiteralPath "$PSScriptRoot\Assets" -File -Force
if($assets.Count -ne 15 -or @($assets|Where-Object {$_.Name -cnotmatch '^(StoreLogo|Square150x150Logo|Square44x44Logo)\.scale-(100|125|150|200|400)\.png$' -or $_.LinkType}).Count){throw 'Invalid asset set'}
$allow=@('AppxManifest.xml','TinyPaws.exe','resources.pri')+@($assets|ForEach-Object {'Assets/'+$_.Name})
$archive=[IO.Compression.ZipFile]::OpenRead($inputFile.FullName)
$blocks=0
$verified=0
try{
 $all=@($archive.Entries|ForEach-Object {$_.FullName})
 if($all.Count -ne 20 -or (Compare-Object ($allow+@('AppxBlockMap.xml','[Content_Types].xml')) $all -CaseSensitive) -or
  ($archive.Entries|Measure-Object Length -Sum).Sum -gt 15MB){throw 'MSIX member mismatch'}
 $manifest=Read-XmlEntry $archive.GetEntry('AppxManifest.xml')
 $pkg=$manifest.Package
 if($pkg.Identity.Name -cne 'TinyPaws.ValidationOnly' -or $pkg.Identity.Publisher -cne 'CN=Local Layout Check' -or
  $pkg.Identity.Version -cne '1.0.501.0' -or $pkg.Identity.ProcessorArchitecture -cne 'x64' -or
  $pkg.Applications.ChildNodes.Count -ne 1 -or $pkg.Applications.Application.Executable -cne 'TinyPaws.exe' -or
  $pkg.Applications.Application.EntryPoint -cne 'Windows.FullTrustApplication' -or
  $pkg.Dependencies.TargetDeviceFamily.Name -cne 'Windows.Desktop' -or
  $pkg.Capabilities.ChildNodes.Count -ne 1 -or $pkg.Capabilities.FirstChild.GetAttribute('Name') -cne 'runFullTrust' -or
  ($pkg.Resources.Resource.Language -join ',') -cne 'en-US,ar-SA'){throw 'Unreviewed manifest'}
 $map=Read-XmlEntry $archive.GetEntry('AppxBlockMap.xml')
 $files=@($map.BlockMap.File)
 if($map.BlockMap.HashMethod -cne 'http://www.w3.org/2001/04/xmlenc#sha256' -or
    $files.Count -ne $allow.Count -or (Compare-Object $allow @($files|ForEach-Object {$_.GetAttribute('Name').Replace('\','/')}) -CaseSensitive)){
  throw 'Unexpected block map'
 }
 foreach($file in $files){
  $name=$file.GetAttribute('Name').Replace('\','/')
  $entry=$archive.GetEntry($name)
  $size=$entry.Length
  if([long]$file.GetAttribute('Size') -ne $size -or $size -le 0 -or $size -ge 5MB -or
     @($file.Block).Count -ne [math]::Ceiling($size/65536)){throw "Size or block count mismatch $name"}
  $source=$entry.Open()
  $hash=[Security.Cryptography.IncrementalHash]::CreateHash([Security.Cryptography.HashAlgorithmName]::SHA256)
  try {
   foreach($item in $file.Block){
    $n=[int][math]::Min([long]65536,$size)
    $buf=[byte[]]::new($n)
    $read=0
    while($read -lt $n){
     $count=$source.Read($buf,$read,$n-$read)
     if(!$count){throw 'Short read'}
     $read+=$count
    }
    if([Convert]::ToBase64String([Security.Cryptography.SHA256]::HashData($buf)) -cne $item.GetAttribute('Hash')){throw "Block mismatch $name"}
    $hash.AppendData($buf)
    $size-=$n
    $blocks++
   }
   if($size -ne 0 -or $source.ReadByte() -ne -1){throw "Trailing bytes $name"}
   $digest=[Convert]::ToHexString($hash.GetHashAndReset())
   if($name -ceq 'TinyPaws.exe' -and $digest -cne $review.exeSha256){throw 'EXE mismatch'}
   if($name.StartsWith('Assets/') -and $digest -cne (Get-FileHash -LiteralPath "$PSScriptRoot\$name").Hash){throw 'Image mismatch'}
   $verified++
  }finally{$source.Dispose();$hash.Dispose()}
 }
}finally{$archive.Dispose()}
$strings=0
if($PriDump){
 [xml]$dump=Get-Content -Raw -LiteralPath $PriDump
 $texts=@($dump.SelectNodes('//*[local-name()="NamedResource" and @name="AppDescription"]//*[local-name()="Value"]')|ForEach-Object {$_.InnerText})
 if($texts.Count -ne 2){throw 'Expected two package language strings'}
 foreach($culture in 'en-US','ar-SA'){
  [xml]$table=Get-Content -Raw -LiteralPath "$PSScriptRoot\Strings\$culture\Resources.resw"
  $str=$table.SelectSingleNode('/root/data[@name="AppDescription"]/value').InnerText
  if(!$str -or $str -cnotin $texts){throw "Wrong localized description $culture"}
  $strings++
 }
}
[ordered]@{type='Validation layout only';msixSha256=$review.msixSha256;exeSha256=$review.exeSha256;
 members=$all.Count;verifiedBlockMapFiles=$verified;verifiedBlocks=$blocks;assetHashes=$assets.Count;verifiedPriDescriptions=$strings;
 signed=$false;installed=$false;published=$false}|ConvertTo-Json
