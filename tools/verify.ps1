param([Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision)
$ErrorActionPreference='Stop'
$dir=(Resolve-Path "$PSScriptRoot\..\UserTesting\v0.5.0-alpha.1\$Revision").Path
$target=(New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ('TinyPaws-verify-'+[guid]::NewGuid().ToString('N')))).FullName
$zip="TinyPaws-0.5.0-alpha.1-$Revision-win-x64.zip"
$names=@('TinyPaws.exe',$zip)
$lines=Get-Content -LiteralPath "$dir\SHA256SUMS.txt"
if($lines.Count -ne 2){throw 'Expect two entries'}
for($i=0;$i -lt 2;$i++){
 $h=(Get-FileHash -LiteralPath (Join-Path $dir $names[$i])).Hash
 if(($h+'  '+$names[$i]) -cne $lines[$i]){throw 'Package mismatch'}
 $lines[$i]
}
if((Get-Item "$dir\TinyPaws.exe").Length -ge 5MB -or (Get-Item "$dir\$zip").Length -ge 15MB){throw 'Size gate'}
$archive=[IO.Compression.ZipFile]::OpenRead("$dir\$zip")
try{
 $list=$archive.Entries | ForEach-Object { $_.FullName } | Sort-Object
 if(($list -join ',') -cne 'portable.mode,START.txt,TinyPaws.exe'){throw 'Unexpected members'}
 if(($archive.Entries | Measure-Object Length -Sum).Sum -ge 15MB){throw 'Uncompressed size'}
}finally{$archive.Dispose()}
Expand-Archive -LiteralPath "$dir\$zip" -DestinationPath $target
$binary=Get-Item -LiteralPath "$target\TinyPaws.exe"
if((Get-FileHash $binary.FullName).Hash -ne $lines[0].Substring(0,64)){throw 'Extracted payload differs'}
$meta=$binary.VersionInfo
if($meta.ProductName -cne 'TinyPaws' -or $meta.CompanyName -cne 'Murad Adnan Khayoon' -or
 $meta.ProductVersion -cne '0.5.0-alpha.1' -or $meta.LegalCopyright -cne 'Copyright © 2026 Murad Adnan Khayoon.' -or
 $meta.Comments -cne 'Created & Developed by Murad Adnan Khayoon | إنشاء وتطوير مراد عدنان خيون' -or !$meta.IsPreRelease){throw 'Mismatch in credits or prerelease version'}
$meta | Format-List ProductName,CompanyName,FileVersion,Comments,LegalCopyright,IsPreRelease
$bytes=[IO.File]::ReadAllBytes($binary.FullName)
if([BitConverter]::ToUInt16($bytes,[BitConverter]::ToInt32($bytes,60)+4) -ne 0x8664){throw 'x64 required'}
'PASS SHA-256, archive allowlist, extracted x64, size and credits'
