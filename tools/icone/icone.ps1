param([string]$saida = "$PSScriptRoot\icones", [int]$tam = 1024, [string]$so = "", [switch]$transparente, [string]$nomeSaida = "")
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force $saida | Out-Null

function Cor($hex, $a = 255) { $c = [System.Drawing.ColorTranslator]::FromHtml($hex); [System.Drawing.Color]::FromArgb($a, $c.R, $c.G, $c.B) }
function Ret($x, $y, $w, $h) { New-Object System.Drawing.RectangleF ([single]$x), ([single]$y), ([single]$w), ([single]$h) }
function Arred($r, $raio) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = $raio * 2
    $p.AddArc($r.X, $r.Y, $d, $d, 180, 90); $p.AddArc($r.Right - $d, $r.Y, $d, $d, 270, 90)
    $p.AddArc($r.Right - $d, $r.Bottom - $d, $d, $d, 0, 90); $p.AddArc($r.X, $r.Bottom - $d, $d, $d, 90, 90)
    $p.CloseFigure(); $p
}
function Gradiente($r, $c1, $c2, $ang = 90) { New-Object System.Drawing.Drawing2D.LinearGradientBrush $r, $c1, $c2, ([single]$ang) }
function Novo() {
    $bmp = New-Object System.Drawing.Bitmap 1024, 1024
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'; $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'
    # fundo: quadrado escuro com leve gradiente (o sistema recorta o formato)
    $fundo = Ret 0 0 1024 1024
    if (-not $transparente) { $g.FillRectangle((Gradiente $fundo (Cor '#2a2d33') (Cor '#121316') 90), $fundo) }
    @($bmp, $g)
}
function Brilho($g, $cx, $cy, $raio, $cor) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $p.AddEllipse([single]($cx - $raio), [single]($cy - $raio), [single]($raio * 2), [single]($raio * 2))
    $b = New-Object System.Drawing.Drawing2D.PathGradientBrush $p
    $b.CenterColor = $cor; $b.SurroundColors = @([System.Drawing.Color]::FromArgb(0, $cor.R, $cor.G, $cor.B))
    $g.FillPath($b, $p)
}
function Chave($g, $cx, $cy, $r) {
    # chave de pisar: base sextavada metálica + domo
    $pts = @(); for ($i = 0; $i -lt 6; $i++) { $a = [Math]::PI / 3 * $i + [Math]::PI / 6; $pts += New-Object System.Drawing.PointF ([single]($cx + $r * [Math]::Cos($a))), ([single]($cy + $r * [Math]::Sin($a))) }
    $g.FillPolygon((Gradiente (Ret ($cx - $r) ($cy - $r) ($r * 2) ($r * 2)) (Cor '#e9ecef') (Cor '#6c7179') 60), $pts)
    $g.DrawPolygon((New-Object System.Drawing.Pen (Cor '#3a3d42'), ([single]($r * 0.05))), $pts)
    $d = $r * 1.2
    $g.FillEllipse((Gradiente (Ret ($cx - $d / 2) ($cy - $d / 2) $d $d) (Cor '#ffffff') (Cor '#8d939b') 50), [single]($cx - $d / 2), [single]($cy - $d / 2), [single]$d, [single]$d)
    $d2 = $d * 0.62
    $g.FillEllipse((Gradiente (Ret ($cx - $d2 / 2) ($cy - $d2 / 2) $d2 $d2) (Cor '#9aa0a8') (Cor '#f4f6f8') 50), [single]($cx - $d2 / 2), [single]($cy - $d2 / 2), [single]$d2, [single]$d2)
}
function Knob($g, $cx, $cy, $r, $angGraus, $corCorpo = '#2b2e33') {
    $g.FillEllipse((Gradiente (Ret ($cx - $r) ($cy - $r) ($r * 2) ($r * 2)) (Cor '#4a4e55') (Cor '#141518') 70), [single]($cx - $r), [single]($cy - $r), [single]($r * 2), [single]($r * 2))
    $ri = $r * 0.8
    $g.FillEllipse((Gradiente (Ret ($cx - $ri) ($cy - $ri) ($ri * 2) ($ri * 2)) (Cor '#5a5f67') (Cor $corCorpo) 70), [single]($cx - $ri), [single]($cy - $ri), [single]($ri * 2), [single]($ri * 2))
    $a = ($angGraus - 90) * [Math]::PI / 180
    $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::White), ([single]($r * 0.16)); $pen.StartCap = 'Round'; $pen.EndCap = 'Round'
    $g.DrawLine($pen, [single]($cx + [Math]::Cos($a) * $r * 0.2), [single]($cy + [Math]::Sin($a) * $r * 0.2), [single]($cx + [Math]::Cos($a) * $r * 0.72), [single]($cy + [Math]::Sin($a) * $r * 0.72))
}
function Led($g, $cx, $cy, $r) {
    Brilho $g $cx $cy ($r * 3.2) (Cor '#ff3b30' 170)
    $g.FillEllipse((Gradiente (Ret ($cx - $r) ($cy - $r) ($r * 2) ($r * 2)) (Cor '#ffb3ad') (Cor '#e0211a') 60), [single]($cx - $r), [single]($cy - $r), [single]($r * 2), [single]($r * 2))
}
function Salvar($bmp, $g, $nome) {
    $g.Dispose()
    if ($tam -ne 1024) { $b2 = New-Object System.Drawing.Bitmap $tam, $tam; $g2 = [System.Drawing.Graphics]::FromImage($b2); $g2.InterpolationMode = 'HighQualityBicubic'; $g2.SmoothingMode = 'AntiAlias'; $g2.PixelOffsetMode = 'HighQuality'; $g2.DrawImage($bmp, 0, 0, $tam, $tam); $g2.Dispose(); $bmp.Dispose(); $bmp = $b2 }
    if ($nomeSaida) { $nome = $nomeSaida }; $bmp.Save("$saida\$nome.png", [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
}

# ---------- Opção A: a chave de pisar com anel laranja aceso ----------
if (-not $so -or $so -eq 'A') {
    $bmp, $g = Novo
    Brilho $g 512 540 470 (Cor '#ffb347' 90)
    $pen = New-Object System.Drawing.Pen (Cor '#ffb347'), 34
    $g.DrawEllipse($pen, 222, 250, 580, 580)
    $pen2 = New-Object System.Drawing.Pen (Cor '#ffd08a' 200), 8
    $g.DrawEllipse($pen2, 252, 280, 520, 520)
    Chave $g 512 540 210
    Led $g 512 168 44
    Salvar $bmp $g 'A'
}

# ---------- Opção B: um pedal laranja inteiro (knobs, LED e chave) ----------
if (-not $so -or $so -eq 'B') {
    $bmp, $g = Novo
    $corpo = Ret 222 112 580 800
    $sombra = Arred (Ret 236 140 580 800) 70
    $g.FillPath((New-Object System.Drawing.SolidBrush (Cor '#000000' 120)), $sombra)
    $g.FillPath((Gradiente $corpo (Cor '#ffbd59') (Cor '#e07b12') 90), (Arred $corpo 70))
    $g.DrawPath((New-Object System.Drawing.Pen (Cor '#fff1d6' 150), 8), (Arred (Ret 232 122 560 780) 62))
    foreach ($p in @(@(262, 152), @(762, 152), @(262, 872), @(762, 872))) { $g.FillEllipse((New-Object System.Drawing.SolidBrush (Cor '#7a3f06' 200)), [single]($p[0] - 14), [single]($p[1] - 14), 28, 28) }
    Knob $g 372 330 92 -125
    Knob $g 652 330 92 40
    Led $g 512 200 30
    # onda sonora no meio do pedal
    $pts = @(); for ($i = 0; $i -le 60; $i++) { $x = 300 + $i * 7.06; $amp = 46 * [Math]::Sin($i / 60 * [Math]::PI); $pts += New-Object System.Drawing.PointF ([single]$x), ([single](520 + $amp * [Math]::Sin($i * 0.62))) }
    $pw = New-Object System.Drawing.Pen (Cor '#4a2404'), 16; $pw.LineJoin = 'Round'; $pw.StartCap = 'Round'; $pw.EndCap = 'Round'
    $g.DrawCurve($pw, $pts)
    Chave $g 512 750 110
    Salvar $bmp $g 'B'
}

# ---------- Opção C: knob grande com arco laranja (como os knobs do app) ----------
if (-not $so -or $so -eq 'C') {
    $bmp, $g = Novo
    Brilho $g 512 530 460 (Cor '#ffb347' 60)
    $trilho = New-Object System.Drawing.Pen (Cor '#3a3d43'), 58; $trilho.StartCap = 'Round'; $trilho.EndCap = 'Round'
    $g.DrawArc($trilho, 172, 192, 680, 680, 135, 270)
    $arco = New-Object System.Drawing.Pen (Cor '#ffb347'), 58; $arco.StartCap = 'Round'; $arco.EndCap = 'Round'
    $g.DrawArc($arco, 172, 192, 680, 680, 135, 200)
    # marcas da escala
    for ($i = 0; $i -le 10; $i++) { $a = (135 + 27 * $i) * [Math]::PI / 180; $pm = New-Object System.Drawing.Pen (Cor '#c9cdd3' 180), 10; $pm.StartCap = 'Round'; $pm.EndCap = 'Round'
        $g.DrawLine($pm, [single](512 + [Math]::Cos($a) * 270), [single](532 + [Math]::Sin($a) * 270), [single](512 + [Math]::Cos($a) * 292), [single](532 + [Math]::Sin($a) * 292)) }
    Knob $g 512 532 240 65
    Led $g 512 900 26
    Salvar $bmp $g 'C'
}
