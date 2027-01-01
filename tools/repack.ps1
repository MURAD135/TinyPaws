# Recompress the generated PNG data stream without changing a single filtered scanline.
# Run only on the local 1600 x 3360 RGBA atlas made by paint.cpp. PowerShell 7.2+.
$ErrorActionPreference='Stop'
$file=(Resolve-Path "$PSScriptRoot\..\art\core.png").Path
$png=[IO.File]::ReadAllBytes($file)
function Read-Number([int]$i){[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($png,$i))}
function Write-Number([int]$n){$out.Write([BitConverter]::GetBytes([Net.IPAddress]::HostToNetworkOrder($n)),0,4)}
if((Read-Number 16) -ne 1600 -or (Read-Number 20) -ne 3360 -or $png[24] -ne 8 -or $png[25] -ne 6){throw 'Unexpected atlas format'}
$inputData=[IO.MemoryStream]::new()
$start=0
for($i=8;$i -lt $png.Length;$i+=12+$n){
 $n=Read-Number $i
 if($n -lt 0 -or $i+12+$n -gt $png.Length){throw 'Invalid chunk'}
 $kind=[Text.Encoding]::ASCII.GetString($png,$i+4,4)
 if($kind -eq 'IDAT'){
  if(!$start){$start=$i}
  $inputData.Write($png,$i+8,$n)
 }elseif($start){break}
}
if(!$start -or $kind -ne 'IEND' -or $i+12 -ne $png.Length){throw 'Unexpected chunk order'}
function Expand-Lines([IO.MemoryStream]$stream){
 $stream.Position=0
 $reader=[IO.Compression.ZLibStream]::new($stream,[IO.Compression.CompressionMode]::Decompress,$true)
 $lines=[byte[]]::new((1600*4+1)*3360)
 $p=0
 try{
  while($p -lt $lines.Length){
   $read=$reader.Read($lines,$p,$lines.Length-$p)
   if(!$read){throw 'Truncated scanlines'}
   $p+=$read
  }
  if($reader.ReadByte() -ne -1){throw 'Unexpected extra data'}
 }finally{$reader.Dispose()}
 return ,$lines
}
$lines=Expand-Lines $inputData
$raw=[IO.MemoryStream]::new()
$writer=[IO.Compression.ZLibStream]::new($raw,[IO.Compression.CompressionLevel]::SmallestSize,$true)
try{$writer.Write($lines,0,$lines.Length)}finally{$writer.Dispose()}
$hash=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($lines))
if($hash -cne [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData((Expand-Lines $raw)))){throw 'Scanline mismatch'}
$out=[IO.MemoryStream]::new()
$out.Write($png,0,$start)
Write-Number $raw.Length
$out.Write($png,$start+4,4)
$raw.WriteTo($out)
$table=[uint32[]]::new(256)
for($j=0;$j -lt 256;$j++){
 $crc=[uint32]$j
 for($bit=0;$bit -lt 8;$bit++){
  if($crc -band 1){$crc=($crc -shr 1) -bxor 0xedb88320u}else{$crc=$crc -shr 1}
 }
 $table[$j]=$crc
}
$data=$out.GetBuffer()
$crc=0xffffffffu
for($j=$start+4;$j -lt $out.Length;$j++){$crc=$table[($crc -bxor $data[$j]) -band 255] -bxor ($crc -shr 8)}
Write-Number ([BitConverter]::ToInt32([BitConverter]::GetBytes([uint32]($crc -bxor 0xffffffffu)),0))
$out.Write($png,$i,12)
if($out.Length -lt $png.Length){[IO.File]::WriteAllBytes($file,$out.ToArray())}
"Verified scanlines SHA256=$hash original=$($png.Length) packed=$($out.Length)"
