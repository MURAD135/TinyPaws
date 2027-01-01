# Match every RGB scanline to the Win32 client. Keep all input frames as captured.
param([Parameter(Mandatory)][ValidatePattern('^r[0-9]+$')][string]$Revision,[switch]$Stage,
 [ValidatePattern('^[a-z0-9-]{1,24}$')][string]$Attempt='first',[switch]$Separate)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$root=(Resolve-Path "$PSScriptRoot\..").Path
$in=Join-Path $root "evidence\a50\$Revision-ui"
if($Attempt -cne 'first'){$in+="-$Attempt"}
$dest=Join-Path $root 'store\Listing\Captures'
if($Separate){$dest=Join-Path $root "build\listing-$Revision-$Attempt"}
$expected=(Get-Content "$root\evidence\a50\$Revision-build\inputs.log"|Where-Object {$_ -cmatch '^[0-9A-F]{64}  TinyPaws\.exe$'})
if(!$expected -or (Get-Content "$in\result.log" -Raw).Trim() -cne 'exit=0'){throw 'Unverified native capture session'}
if(Test-Path "$in\TinyPaws.exe"){
 if(((Get-FileHash "$in\TinyPaws.exe").Hash+'  TinyPaws.exe') -cne $expected){throw 'Wrong native capture binary'}
}elseif($Stage){throw 'Staging requires the original test folder with the native executable'}
$buttons=@(& "$PSScriptRoot\check-ui.ps1" -Directory $in)
if($buttons.Count -ne 20 -or $buttons.accepted -contains $false){throw 'Missing button pixels'}
function Get-CropHash([string]$File,[bool]$Listing) {
 $image=[Drawing.Bitmap]::new($File)
 try {
  if($Listing){
   if($image.Width -ne 1600 -or $image.Height -ne 1000){throw 'Invalid listing dimensions'}
   $rect=[Drawing.Rectangle]::new(500,125,600,750)
  }else{
   if($image.Width -ne 600 -or $image.Height -ne 750){throw 'Expected 150 percent native client'}
   $rect=[Drawing.Rectangle]::new(0,0,600,750)
  }
  $lock=$image.LockBits($rect,[Drawing.Imaging.ImageLockMode]::ReadOnly,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
  try{
   $buf=[byte[]]::new(600*750*3)
   for($y=0;$y -lt 750;$y++){
    [Runtime.InteropServices.Marshal]::Copy([IntPtr]::Add($lock.Scan0,$lock.Stride*$y),$buf,1800*$y,1800)
   }
   [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($buf))
  }finally{$image.UnlockBits($lock)}
 }finally{$image.Dispose()}
}
$frames=@{'dark-gallery'='01-gallery';'light'='02-settings';'dark-behavior'='03-behavior';'light-focus'='04-focus';'dark-about'='05-about'}
$items=@()
foreach($locale in 'ar-SA','en-US'){
 $lang=$locale.Substring(0,2)
 foreach($mode in 'light','dark'){
  foreach($suffix in '','-about','-focus','-behavior','-gallery'){
   $tag=$mode+$suffix
   $source="$in\$lang-$tag.png"
   $shot="$in\listing-$lang-$tag.png"
   $hash=Get-CropHash $source $false
   if($hash -cne (Get-CropHash $shot $true)){throw "Listing pixels differ $lang-$tag"}
   if($frames.ContainsKey($tag)){
    $items+=[pscustomobject]@{language=$locale;file=$frames[$tag]+'.png';origin="listing-$lang-$tag.png";hash=(Get-FileHash $shot).Hash;clientRGB=$hash}
   }
  }
 }
}
if($items.Count -ne 10){throw 'Unexpected number of bilingual images'}
if($Stage){
 $null=New-Item -ItemType Directory $dest
 foreach($locale in 'ar-SA','en-US'){$null=New-Item -ItemType Directory "$dest\$locale"}
 foreach($item in $items){Copy-Item -LiteralPath "$in\$($item.origin)" -Destination "$dest\$($item.language)\$($item.file)"}
}
if(@(Get-ChildItem -File -Recurse -Force $dest).Count -ne $items.Count){throw 'Unreviewed listing files'}
foreach($item in $items){if((Get-FileHash "$dest\$($item.language)\$($item.file)").Hash -cne $item.hash){throw 'Unexpected listing file'}}
[ordered]@{revision=$Revision;native=$expected;RGBmatches=20;clientSize='600x750';previewSize='1600x1000';selected=$items}|ConvertTo-Json -Depth 4
