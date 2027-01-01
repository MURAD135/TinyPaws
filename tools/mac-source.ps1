# Generate a source-only, self-contained Apple build kit without moving or modifying any user file.
[CmdletBinding()]param([Parameter(Mandatory)][ValidatePattern('^[a-z0-9-]{1,24}$')][string]$Run)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$dest=New-Item -ItemType Directory -Path "$root\build\mac-$Run"
$zip="$dest\TinyPaws-macOS-0.5.0-alpha.1-source.zip"
$entries=@('src/poses.hpp','src/gait.hpp','src/model.hpp','src/together.hpp','src/pacing.hpp','src/gesture.hpp',
 'src/actions.hpp','src/games.hpp','tests/behavior50.hpp','macos/Desktop.hpp','macos/SharedTests.cpp','macos/TinyPaws.mm',
 'macos/Info.plist','macos/Build.command','macos/README.md','macos/Resources/Menu.png',
 'macos/Resources/en.lproj/Localizable.strings','macos/Resources/ar.lproj/Localizable.strings')
for($k=0;$k -lt 5;$k++){
 for($j=0;$j -lt 29;$j++){$entries+="macos/Resources/p$k-$j.png"}
 $entries+="macos/Resources/toy$k.png"
}
foreach($unit in 16,32,128,256,512){
 foreach($factor in '', '@2x'){$entries+='macos/Icon.iconset/icon_'+$unit+'x'+$unit+$factor+'.png'}
}
$manifest=[Collections.Generic.List[string]]::new()
$all=New-Item -ItemType Directory -Path "$dest\staged"
foreach($relative in $entries){
 $item=Get-Item -LiteralPath "$root\$relative"
 if($item.LinkType -or $item.Length -gt 1MB){throw "Unexpected Mac input $relative"}
 $to=Join-Path $all $relative
 [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
 if($relative.EndsWith('.png')){
  $bytes=[IO.File]::ReadAllBytes($item.FullName)
  if([Convert]::ToHexString($bytes,0,8) -ne '89504E470D0A1A0A'){throw 'Not PNG'}
  $width=[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($bytes,16))
  $height=[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($bytes,20))
  if($bytes[24] -ne 8 -or $bytes[25] -ne 6){throw "8-bit RGBA required $relative"}
  if($relative -match 'Resources/p([0-4])-\d+\.png'){
   $unit=if($Matches[1] -eq '0'){128}elseif($Matches[1] -eq '1'){112}else{96}
   if($width -ne 10*$unit -or $height -ne $unit){throw "Atlas size $relative"}
  }elseif($relative -match 'toy\d'){if($width -ne 864 -or $height -ne 72){throw "Toy size $relative"}}
  elseif($relative -match 'icon_(\d+)x\d+(@2x)?'){if($width -ne $height -or $width -ne [int]$Matches[1]*(1+[int][bool]$Matches[2])){throw 'ICNS dimension'}}
  elseif($width -ne 64 -or $height -ne 64){throw 'Menu image'}
  [IO.File]::WriteAllBytes($to,$bytes)
 }else{
  $s=[IO.File]::ReadAllText($item.FullName).Replace([string][char]13,'')
  if($s -match '(?i)C:\\Users\\|BEGIN .{0,20}PRIVATE KEY|#include <windows.h>'){throw "Unexpected private or platform input $relative"}
  [IO.File]::WriteAllText($to,$s,[Text.UTF8Encoding]::new($false))
 }
 $manifest.Add((Get-FileHash -LiteralPath $to).Hash.ToLowerInvariant()+'  '+$relative)
}
[xml]$plist=Get-Content -Raw "$all\macos\Info.plist"
if($plist.plist.dict.key -cnotcontains 'LSUIElement' -or $plist.plist.dict.string -cnotcontains 'TinyPaws' -or
   $plist.plist.dict.string -cnotcontains 'local.tinypaws.preview050' -or
   $plist.plist.dict.string -cnotcontains 'TinyPaws 0.5.0-alpha.1 · Created & Developed by Murad Adnan Khayoon · إنشاء وتطوير مراد عدنان خيون' -or
   $plist.plist.dict.string -cnotcontains 'Copyright © 2026 Murad Adnan Khayoon.'){throw 'Mac bundle metadata'}
$allKeys=@{}
foreach($lang in 'en','ar'){
 $keys=[Collections.Generic.List[string]]::new()
 foreach($s in Get-Content -LiteralPath "$all\macos\Resources\$lang.lproj\Localizable.strings"){
  if($s -cnotmatch '^"(.+)" = "(.+)";$'){throw 'Invalid localization entry'}
  if($keys.Contains($Matches[1])){throw 'Duplicate localized key'}
  $sourceKey=$Matches[1]
  $value=$Matches[2]
  if(([regex]::Matches($sourceKey,'%[a-zA-Z@%]').Value -join ',') -cne ([regex]::Matches($value,'%[a-zA-Z@%]').Value -join ',')){throw "Changed format $sourceKey"}
  if($lang -eq 'en' -and $sourceKey -cne $value){throw "Mismatch in English key $sourceKey"}
  $keys.Add($sourceKey)
 }
 $allKeys[$lang]=$keys
}
if($allKeys['ar'].Count -lt 58 -or (Compare-Object $allKeys['ar'] $allKeys['en'] -CaseSensitive)){throw 'Unequal keys'}
# Concatenated literals are compiled as one string by Objective-C++.
$native=[IO.File]::ReadAllText("$all\macos\TinyPaws.mm") -creplace '"\s+@"',''
foreach($key in $allKeys.en){
 if(!$native.Contains(('@"'+$key+'"'))){throw "Unreferenced key $key"}
}
foreach($token in [regex]::Matches($native,'(?:\bt\(|local\((?:_rtl|ar|YES|NO), )@"([^"]+)"')){
 if(!$allKeys.en.Contains($token.Groups[1].Value)){throw "Untranslated text in $token"}
}
[IO.File]::WriteAllText("$all\MAC-SHA256SUMS.txt",($manifest -join [char]10)+[char]10,[Text.UTF8Encoding]::new($false))
$entries+='MAC-SHA256SUMS.txt'
$bundle=[IO.Compression.ZipFile]::Open($zip,[IO.Compression.ZipArchiveMode]::Create)
try{
 foreach($relative in $entries){
  $entry=$bundle.CreateEntry($relative,[IO.Compression.CompressionLevel]::Optimal)
  $entry.LastWriteTime=[DateTimeOffset]::new(2026,12,30,0,0,0,[TimeSpan]::Zero)
  $entry.ExternalAttributes=if($relative -eq 'macos/Build.command'){0x81ED0000}else{0x81A40000}
  $read=[IO.File]::OpenRead((Join-Path $all $relative))
  try{$write=$entry.Open();try{$read.CopyTo($write)}finally{$write.Dispose()}}finally{$read.Dispose()}
 }
}finally{$bundle.Dispose()}
# ZipArchive on Windows declares a DOS host even for Unix-style modes. Set the creator OS
# on central entries only. Validate the directory structure and every payload afterwards.
$payload=[IO.File]::ReadAllBytes($zip)
$e=$payload.Length-22
if([BitConverter]::ToUInt32($payload,$e) -ne 0x06054b50 -or [BitConverter]::ToUInt16($payload,$e+10) -ne $entries.Count){throw 'ZIP directory'}
$p=[BitConverter]::ToUInt32($payload,$e+16)
for($i=0;$i -lt $entries.Count;$i++){
 if([BitConverter]::ToUInt32($payload,$p) -ne 0x02014b50){throw 'ZIP central entry'}
 $payload[$p+5]=3
 $p+=46+[BitConverter]::ToUInt16($payload,$p+28)+[BitConverter]::ToUInt16($payload,$p+30)+[BitConverter]::ToUInt16($payload,$p+32)
}
if($p -ne $e){throw 'Unexpected directory length'}
[IO.File]::WriteAllBytes($zip,$payload)
$unpack=New-Item -ItemType Directory -Path "$dest\unpacked"
[IO.Compression.ZipFile]::ExtractToDirectory($zip,$unpack)
foreach($relative in $entries){
 if((Get-FileHash "$all\$relative").Hash -cne (Get-FileHash "$unpack\$relative").Hash){throw "Mac verification mismatch $relative"}
}
if((Get-ChildItem -File -Recurse $unpack).Count -ne $entries.Count){throw 'Unexpected extra file'}
$bundle=[IO.Compression.ZipFile]::OpenRead($zip)
try{if(($bundle.GetEntry('macos/Build.command').ExternalAttributes -shr 16 -band 511) -ne 493){throw 'Expected executable mode'}}finally{$bundle.Dispose()}
[ordered]@{archive=(Split-Path -Leaf $zip);type='macOS source kit';bytes=(Get-Item $zip).Length;files=$entries.Count;sha256=(Get-FileHash $zip).Hash;
localizedKeys=$allKeys['en'].Count;species=5;frames=1435;toyFrames=60;macOSBuild=$false;macOSLaunch=$false}|ConvertTo-Json|Tee-Object "$dest\mac.json"
