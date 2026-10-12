$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$outDir=$PSScriptRoot
$slope=.766044443118978
function Poly($coords,$fill,$line=$edge) {
  [System.Drawing.PointF[]]$pts=@($coords|ForEach-Object{[System.Drawing.PointF]::new([single]$_[0],[single]$_[1])})
  if($null -ne $fill){$g.FillPolygon($fill,$pts)}
  if($null -ne $line){$g.DrawPolygon($line,$pts)}
}
function Prism($x,$y,$half,$height) {
  $dy=$half*$slope
  Poly @(@(($x-$half),$y),@($x,($y+$dy)),@($x,($y+$dy-$height)),@(($x-$half),($y-$height))) $face
  Poly @(@($x,($y+$dy)),@(($x+$half),$y),@(($x+$half),($y-$height)),@($x,($y+$dy-$height))) $shadow
  Poly @(@($x,($y-$dy-$height)),@(($x+$half),($y-$height)),@($x,($y+$dy-$height)),@(($x-$half),($y-$height))) $top
}
$specs=@(
 @{Name='Map-01-Compact'; Start=@(170,480); Deltas=@(@(250,-1),@(200,1),@(245,-1),@(175,1),@(180,-1),@(280,1)); Court=@(850,620,220); Entrance=@(795,1010)},
 @{Name='Map-02-Wide'; Start=@(130,500); Deltas=@(@(300,-1),@(220,1),@(300,-1),@(450,1)); Court=@(835,628,225); Entrance=@(800,1015)},
 @{Name='Map-03-Asymmetric'; Start=@(200,460); Deltas=@(@(300,-1),@(285,1),@(245,-1),@(450,1)); Court=@(900,620,220); Entrance=@(860,1075)}
)
$records=@()
foreach($spec in $specs){
 $bmp=[System.Drawing.Bitmap]::new(1672,941)
 $g=[System.Drawing.Graphics]::FromImage($bmp)
 $g.SmoothingMode=[System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
 $g.Clear([System.Drawing.Color]::FromArgb(8,11,17))
 $edge=[System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(114,127,146),2)
 $thin=[System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(40,46,58),1)
 $gold=[System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(150,133,103),3)
 $floor=[System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(24,29,39))
 $face=[System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(38,44,57))
 $shadow=[System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(24,31,44))
 $top=[System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(63,70,83))
 $motif=[System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(132,117,91))
 $points=[System.Collections.Generic.List[object]]::new()
 $px=[double]$spec.Start[0]; $py=[double]$spec.Start[1]; $points.Add(@($px,$py))
 foreach($d in $spec.Deltas){$px+=$d[0];$py+=$d[0]*$slope*$d[1];$points.Add(@($px,$py))}
 $boundary=@($points.ToArray())+@(@(1540,733),@(1350,820),@($spec.Entrance[1],941),@($spec.Entrance[0],941),@(445,839),@(170,725),@(100,590))
 Poly $boundary $floor
 $clip=[System.Drawing.Drawing2D.GraphicsPath]::new()
 [System.Drawing.PointF[]]$cp=@($boundary|ForEach-Object{[System.Drawing.PointF]::new([single]$_[0],[single]$_[1])})
 $clip.AddPolygon($cp);$g.SetClip($clip)
 for($q=-1600;$q -le 1600;$q+=52){
  $g.DrawLine($thin,[single]0,[single](620+$q-835*$slope),[single]1672,[single](620+$q+(1672-835)*$slope))
  $g.DrawLine($thin,[single]0,[single](620+$q+835*$slope),[single]1672,[single](620+$q-(1672-835)*$slope))
 }
 $g.ResetClip()
 for($i=0;$i -lt $points.Count-1;$i++){
  $a=$points[$i];$b=$points[$i+1];$h=155
  Poly @(@($a[0],$a[1]),@($b[0],$b[1]),@($b[0],($b[1]-$h)),@($a[0],($a[1]-$h))) $face
  Poly @(@($a[0],($a[1]-$h)),@($b[0],($b[1]-$h)),@($b[0],($b[1]-$h-8)),@($a[0],($a[1]-$h-8))) $top
 }
 foreach($p in $points){
  Prism $p[0] $p[1] 29 9
  Prism $p[0] ($p[1]-9) 22 176
  Prism $p[0] ($p[1]-185) 28 8
 }
 $cx=$spec.Court[0];$cy=$spec.Court[1];$hw=$spec.Court[2]
 foreach($w in @($hw,($hw-13),($hw-34))){
  $hh=$w*$slope
  [System.Drawing.PointF[]]$dp=@([System.Drawing.PointF]::new($cx,($cy-$hh)),[System.Drawing.PointF]::new(($cx+$w),$cy),[System.Drawing.PointF]::new($cx,($cy+$hh)),[System.Drawing.PointF]::new(($cx-$w),$cy))
  if($w -eq $hw){$g.FillPolygon($shadow,$dp)};$g.DrawPolygon($gold,$dp)
 }
 $g.FillRectangle($motif,([single]$cx-6),([single]$cy-55),12,155)
 $g.FillRectangle($motif,([single]$cx-36),([single]$cy-5),72,10)
 foreach($dx in @(-36,0,36)){
  $g.FillRectangle($motif,([single]$cx+$dx-5),([single]$cy-61),10,64)
  Poly @(@(($cx+$dx),($cy-83)),@(($cx+$dx+13),($cy-58)),@(($cx+$dx-13),($cy-58))) $motif $null
 }
 $path=Join-Path $outDir ($spec.Name+'-Guide.png')
 $bmp.Save($path,[System.Drawing.Imaging.ImageFormat]::Png)
 $records+=@{name=$spec.Name;wall_ground_points=$points.ToArray();court_center=@($cx,$cy);court_half_width=$hw;ground_slope=$slope;stairs=0;pillars=$points.Count;pillar_rule='Only wall corners and endpoints; no freestanding floor pillars';native_target=@(896,504)}
 $g.Dispose();$bmp.Dispose();$clip.Dispose();$edge.Dispose();$thin.Dispose();$gold.Dispose();$floor.Dispose();$face.Dispose();$shadow.Dispose();$top.Dispose();$motif.Dispose()
}
$records|ConvertTo-Json -Depth 10|Set-Content -LiteralPath (Join-Path $outDir 'StepFree-Guide-Geometry.json') -Encoding utf8
