param([string]$Ffmpeg=(Join-Path $PSScriptRoot '..\CursoWebM\ffmpeg.exe'),[string]$OutputDirectory=$PSScriptRoot,[switch]$Hybrid)
$ErrorActionPreference='Stop'
[Threading.Thread]::CurrentThread.CurrentCulture = [Globalization.CultureInfo]::InvariantCulture
$Ffmpeg=(Resolve-Path -LiteralPath $Ffmpeg).Path
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$work=Join-Path ([IO.Path]::GetTempPath()) ('converfree-benchmark-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
$rows=New-Object System.Collections.Generic.List[object]
function Run-FFmpeg([string[]]$arguments) {
 & $Ffmpeg -hide_banner -loglevel error -nostdin -y @arguments
 if ($LASTEXITCODE -ne 0) { throw "FFmpeg error $LASTEXITCODE" }
}
try {
 $profiles=@(
 @{Name='Mínimo';W=1280;H=720;Fps=15;Crf=41;Audio=28},
 @{Name='Equilibrado';W=1920;H=1080;Fps=24;Crf=35;Audio=40},
 @{Name='Detalle';W=0;H=0;Fps=30;Crf=30;Audio=56})
 foreach ($scene in @('diapositivas','pantalla')) {
  $inputPath=Join-Path $work ($scene+'.mp4')
  if ($scene -eq 'diapositivas') {
   $video="color=c=0x14233b:s=1280x720:r=30:d=15,drawbox=x=60:y=60:w=1160:h=600:color=0xf4f6fa:t=fill,drawbox=x=100:y=150:w=12:h=400:color=0x3174d8:t=fill,drawtext=font=Arial:text='CURSO DE DISENO':fontsize=60:fontcolor=0x14233b:x=150:y=110,drawtext=font=Arial:text='1. Principios visuales':fontsize=36:fontcolor=0x24364f:x=150:y=245,drawtext=font=Arial:text='2. Ejemplos y practica':fontsize=36:fontcolor=0x24364f:x=150:y=325,drawtext=font=Arial:text='3. Proyecto final':fontsize=36:fontcolor=0x24364f:x=150:y=405"
  } else {
   $video="testsrc2=s=1280x720:r=30:d=15,drawbox=x=0:y=0:w=1280:h=92:color=0x14233b:t=fill,drawtext=font=Arial:text='LECCION 02 - DEMOSTRACION DE PANTALLA':fontsize=34:fontcolor=white:x=35:y=28,drawbox=x=45:y=140:w=420:h=470:color=0xf4f6fa@0.92:t=fill,drawtext=font=Arial:text='Herramientas':fontsize=36:fontcolor=0x14233b:x=75:y=175,drawtext=font=Arial:text='Seleccionar / editar / exportar':fontsize=23:fontcolor=0x14233b:x=75:y=250"
  }
  Write-Host "Generating $scene..."
  Run-FFmpeg @('-f','lavfi','-i',$video,'-f','lavfi','-i','sine=frequency=440:sample_rate=48000:duration=15','-c:v','libx264','-preset','medium','-crf','23','-pix_fmt','yuv420p','-c:a','aac','-b:a','128k','-shortest',$inputPath)
  $inputBytes=(Get-Item -LiteralPath $inputPath).Length
  $modes=@('CPU'); if ($Hybrid) { $modes+= 'Hibrido' }
  foreach ($mode in $modes) { foreach ($p in $profiles) {
   $output=Join-Path $work ($scene+'-'+$mode+'-'+$p.Name+'.webm')
   if ($p.W -eq 0) { $filter='scale=trunc(iw/2)*2:trunc(ih/2)*2' }
   else { $filter="scale=w='min(iw,$($p.W))':h='min(ih,$($p.H))':force_original_aspect_ratio=decrease:force_divisible_by=2" }
   $inputArgs=@(); if ($mode -eq 'Hibrido') { $inputArgs=@('-hwaccel','cuda','-hwaccel_output_format','cuda'); $filter=$filter.Replace('scale=','scale_cuda=')+':format=nv12,hwdownload,format=nv12,format=yuv420p' }
   Write-Host "Measuring $scene / $mode / $($p.Name)..."
   $watch=[Diagnostics.Stopwatch]::StartNew()
   Run-FFmpeg ($inputArgs+@('-i',$inputPath,'-map','0:V:0','-map','0:a:0?','-vf',$filter,'-fpsmax',"$($p.Fps)",'-pix_fmt','yuv420p','-c:v','libsvtav1','-preset','8','-crf',"$($p.Crf)",'-c:a','libopus','-b:a',"$($p.Audio)k",'-ac','1','-f','webm',$output))
   $watch.Stop()
   $outBytes=(Get-Item -LiteralPath $output).Length
   $rows.Add([pscustomobject]@{escena=$scene;perfil=$p.Name;modo=$mode;encoder='libsvtav1';entrada_bytes=$inputBytes;salida_bytes=$outBytes;reduccion_pct=[math]::Round(100*(1-$outBytes/$inputBytes),2);segundos=[math]::Round($watch.Elapsed.TotalSeconds,2)})
  }}
 }
 $rows | Export-Csv -LiteralPath (Join-Path $OutputDirectory 'resultados.csv') -NoTypeInformation -Encoding UTF8
 $rows | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath (Join-Path $OutputDirectory 'resultados.json') -Encoding UTF8
 Write-Host "Results written to $OutputDirectory"
} finally { Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue }
