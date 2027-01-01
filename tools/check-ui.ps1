# Reject an empty or textless primary button in captured native clients.
[CmdletBinding()]param([Parameter(Mandatory)][string]$Directory)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$path=Get-Item -LiteralPath $Directory
if(!$path.PSIsContainer -or $path.LinkType){throw 'Expected an ordinary fixture folder'}
$rejected=@()
$observed=foreach($lang in 'ar','en'){
 foreach($theme in 'light','dark'){
  foreach($page in '','-about','-gallery','-behavior','-focus'){
   $name="$lang-$theme$page.png"
   $item=Get-Item -LiteralPath (Join-Path $path $name)
   if($item.LinkType -or $item.Length -gt 4MB){throw 'Review fixture'}
   $bmp=[Drawing.Bitmap]::new($item.FullName)
   try{
    $w=$bmp.Width
    $h=$bmp.Height
    if($w -lt 288 -or $w -gt 3200 -or $h -lt 360 -or $h -gt 4000 -or [Math]::Abs($w*1.25-$h) -gt 2){throw 'Unexpected settings proportions'}
    $left=if($page -ceq '-about'){84}elseif($lang -ceq 'ar'){20}else{204}
    $width=if($page -ceq '-about'){232}else{176}
    $x1=[int](($left+.2*$width)*$w/400)
    $x2=[int](($left+.8*$width)*$w/400)
    $y1=[int](451.6*$h/500)
    $y2=[int](474.4*$h/500)
    $dark=$theme -ceq 'dark'
    $ink=0
    $field=0
    $samples=($y2-$y1)*($x2-$x1)
    for($row=$y1;$row -lt $y2;$row++){
     for($col=$x1;$col -lt $x2;$col++){
      $pixel=$bmp.GetPixel($col,$row)
      if($dark){
       if($pixel.G -lt 90){$ink++}
       if($pixel.R -eq 255 -and $pixel.G -eq 181 -and $pixel.B -eq 110){$field++}
      }else{
       if($pixel.G -gt 185){$ink++}
       if($pixel.R -eq 150 -and $pixel.G -eq 59 -and $pixel.B -eq 13){$field++}
      }
     }
    }
    $ok=$ink -ge 8 -and $ink -lt $samples/2 -and $field -gt $samples/2
    if(!$ok){$rejected+=$name}
    [pscustomobject]@{name=$name;ink=$ink;accent=$field;sample=$samples;accepted=$ok}
   }finally{$bmp.Dispose()}
  }
 }
}
$observed
if($observed.Count -ne 20 -or $rejected.Count){throw "Incomplete or empty button regions $rejected"}
