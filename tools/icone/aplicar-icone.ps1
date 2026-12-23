param([string]$repo = (Resolve-Path "$PSScriptRoot\..\..").Path)
Add-Type -AssemblyName System.Drawing
$s = $PSScriptRoot
$opaco = [System.Drawing.Image]::FromFile("$s\icones\B-1024.png")
$transp = [System.Drawing.Image]::FromFile("$s\icones\B-transp.png")
$utf8 = New-Object Text.UTF8Encoding $false

function Gravar([System.Drawing.Image]$img, [int]$px, [string]$arq, [double]$escala = 1.0, [switch]$redondo, [switch]$semAlfa) {
    $fmt = if ($semAlfa) { [System.Drawing.Imaging.PixelFormat]::Format24bppRgb } else { [System.Drawing.Imaging.PixelFormat]::Format32bppArgb }
    $bmp = New-Object System.Drawing.Bitmap $px, $px, $fmt
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'; $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'
    if (-not $semAlfa) { $g.Clear([System.Drawing.Color]::Transparent) }
    if ($redondo) { $p = New-Object System.Drawing.Drawing2D.GraphicsPath; $p.AddEllipse(0, 0, $px, $px); $g.SetClip($p) }
    $w = $px * $escala; $o = ($px - $w) / 2
    $g.DrawImage($img, [single]$o, [single]$o, [single]$w, [single]$w)
    $g.Dispose()
    New-Item -ItemType Directory -Force (Split-Path $arq) | Out-Null
    $bmp.Save($arq, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
}

# ---------------- Android ----------------
$res = "$repo\Builds\Android\app\src\main\res"
$dens = @{ mdpi = 1.0; hdpi = 1.5; xhdpi = 2.0; xxhdpi = 3.0; xxxhdpi = 4.0 }
foreach ($d in $dens.Keys) {
    $k = $dens[$d]
    Gravar $opaco ([int](48 * $k)) "$res\mipmap-$d\ic_launcher.png"
    Gravar $opaco ([int](48 * $k)) "$res\mipmap-$d\ic_launcher_round.png" -redondo
    # ícone adaptável: 108dp, o desenho fica dentro da zona segura (66dp no centro)
    Gravar $transp ([int](108 * $k)) "$res\mipmap-$d\ic_launcher_foreground.png" 0.6
}
$xml = @'
<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@drawable/ic_launcher_background"/>
    <foreground android:drawable="@mipmap/ic_launcher_foreground"/>
</adaptive-icon>
'@
New-Item -ItemType Directory -Force "$res\mipmap-anydpi-v26", "$res\drawable" | Out-Null
[IO.File]::WriteAllText("$res\mipmap-anydpi-v26\ic_launcher.xml", $xml, $utf8)
[IO.File]::WriteAllText("$res\mipmap-anydpi-v26\ic_launcher_round.xml", $xml, $utf8)
[IO.File]::WriteAllText("$res\drawable\ic_launcher_background.xml", @'
<?xml version="1.0" encoding="utf-8"?>
<shape xmlns:android="http://schemas.android.com/apk/res/android" android:shape="rectangle">
    <gradient android:angle="270" android:startColor="#FF2A2D33" android:endColor="#FF121316"/>
</shape>
'@, $utf8)

# ---------------- iPhone / iPad ----------------
$set = "$repo\Builds\iOS\Pedaleira\Images.xcassets\AppIcon.appiconset"
$json = Get-Content "$set\Contents.json" -Raw | ConvertFrom-Json
foreach ($im in $json.images) {
    if (-not $im.filename) { continue }
    $lado = [double]($im.size -split 'x')[0]
    $esc = [double]($im.scale -replace 'x', '')
    Gravar $opaco ([int][Math]::Round($lado * $esc)) "$set\$($im.filename)" -semAlfa   # a Apple recusa ícone com transparência
}

# ---------------- original no projeto (para o Projucer) ----------------
New-Item -ItemType Directory -Force "$repo\Resources" | Out-Null
Copy-Item "$s\icones\B-1024.png" "$repo\Resources\icone-app.png" -Force
$opaco.Dispose(); $transp.Dispose()
"ok"
