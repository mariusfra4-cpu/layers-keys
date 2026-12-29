$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force C:\cp | Out-Null
Set-Location $PSScriptRoot
$env:CGO_ENABLED = '0'
go vet .; if ($LASTEXITCODE) { throw 'vet' }
go build -trimpath -ldflags '-s -w -H=windowsgui' -o nsis\JBChordPilot.exe .; if ($LASTEXITCODE) { throw 'build' }
$env:JBCP_TEST = '1'
$exe = "$PSScriptRoot\nsis\JBChordPilot.exe"
$r = [ordered]@{}
$p = Start-Process $exe -PassThru
Start-Sleep 12
$r.enMarche = -not $p.HasExited
$p.Refresh(); $r.fenetre = $p.MainWindowTitle
$inst = Get-Content "$env:APPDATA\JB ChordPilot\instance.json" | ConvertFrom-Json
$u = "http://$($inst.Addr)"; $h = @{ 'X-Token' = $inst.Token }
function Api($m, $path, $b) { Invoke-RestMethod -Method $m -Uri "$u$path" -Headers $h -Body $b -SkipHttpErrorCheck }
function Snap($n) {
  Add-Type -AssemblyName System.Windows.Forms, System.Drawing
  $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
  [System.Drawing.Graphics]::FromImage($bmp).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
  $bmp.Save("C:\cp\$n.png"); $bmp
}
# la licence : fermé au départ, puis l'essai de 3 jours ouvre le logiciel
$r.licenceFermee = (Invoke-WebRequest "$u/api/library" -Headers $h -SkipHttpErrorCheck).StatusCode -eq 402
[void](Snap 'licence'); [void](Api POST '/api/licence/essai' 'true')
$r.essai = (Api GET '/api/licence' $null).state
[void](Api POST '/api/test/eval' '"location.reload()"'); Start-Sleep 4
# l'interface dessinée contient beaucoup plus de jaune que l'écran d'accueil : on l'attend, 40 s au plus
$t0 = Get-Date
do {
  $bmp = Snap 'fenetre'
  $gold = 0; for ($x = 0; $x -lt $bmp.Width; $x += 4) { for ($y = 0; $y -lt $bmp.Height; $y += 4) { $c = $bmp.GetPixel($x, $y); if ($c.R -gt 235 -and $c.G -gt 175 -and $c.G -lt 200 -and $c.B -lt 50) { $gold++ } } }
  if ($gold -le 50) { Start-Sleep 1 }
} while ($gold -le 50 -and ((Get-Date) - $t0).TotalSeconds -lt 40)
$r.attente = [int]((Get-Date) - $t0).TotalSeconds
$r.pixelsJaunes = $gold
$r.ecoute = "$(node essai\ecoute.mjs $u $inst.Token 2>&1)"; [void](Snap 'ecoute')
$r.webview2 = [bool](Get-Process msedgewebview2 -ErrorAction SilentlyContinue)
$r.midi = (Api GET '/api/midi' $null | ConvertTo-Json -Compress)
Add-Type 'using System;using System.Runtime.InteropServices;public class W{[StructLayout(LayoutKind.Sequential)]public struct R{public int l,t,r,b;}[DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out R r);}'
function Rect { $q = New-Object W+R; [void][W]::GetWindowRect($p.MainWindowHandle, [ref]$q); "$($q.l),$($q.t),$($q.r),$($q.b)" }
$r.avant = Rect; [void](Api POST '/api/fullscreen' 'true'); Start-Sleep 1; $r.plein = Rect; [void](Api POST '/api/fullscreen' 'false'); Start-Sleep 1; $r.apres = Rect
$f = Api POST '/api/export' '{"name":"Culte","data":{"format":"jb-chordpilot","version":1,"profile":{"id":"a","name":"Culte","songs":[]}}}'
$r.export = "$f"; $r.exportExiste = Test-Path -LiteralPath "$f"
$x = Api POST '/api/export' '{"name":"Adoration","kind":"musicxml","data":"<score-partwise/>"}'
$r.partition = "$x"; $r.partitionOk = (Get-Content -Raw -LiteralPath "$x") -eq '<score-partwise/>'
$q = Start-Process $exe -ArgumentList "`"$f`"" -PassThru; Start-Sleep 3
$r.uneSeuleInstance = $q.HasExited
[void](Snap 'fichier-recu')
$t = Api POST '/api/team' 'true'; $r.groupe = "$($t.urls)"
if ($t.urls) { $r.pageGroupe = (Invoke-WebRequest @($t.urls)[0] -SkipHttpErrorCheck).StatusCode }
$r.sansJeton = (Invoke-WebRequest "$u/api/library" -SkipHttpErrorCheck).StatusCode
$r.encoreEnMarche = -not $p.HasExited
[void]$p.CloseMainWindow(); Start-Sleep 3; $r.fermeture = $p.HasExited; if (-not $p.HasExited) { $p.Kill() }
# l'installateur livré : installation, ouverture d'un fichier .jbpilot, mise à jour, désinstallation
$setup = "$PSScriptRoot\nsis\JB-ChordPilot-Setup-1.0.0.exe"; $d = "$env:ProgramFiles\JB ChordPilot"; $lib = "$env:APPDATA\JB ChordPilot\library.json"
$r.instCode = (Start-Process $setup -ArgumentList '/S' -Wait -PassThru).ExitCode
$r.instExe = Test-Path "$d\JBChordPilot.exe"; $r.raccourci = Test-Path "$env:PUBLIC\Desktop\JB ChordPilot.lnk"
Set-Content $lib '{"test":1}'
Start-Process "$f"; Start-Sleep 8
$a = Get-Process JBChordPilot -ErrorAction SilentlyContinue
$r.doubleClic = [bool]($a -and $a.Path -like "$d*"); [void](Snap 'double-clic')
$r.majCode = (Start-Process $setup -ArgumentList '/S' -Wait -PassThru).ExitCode
Start-Process "$d\Desinstaller.exe" -ArgumentList '/S' -Wait; Start-Sleep 6
$r.desinstalle = -not (Test-Path "$d\JBChordPilot.exe"); $r.chantsGardes = (Test-Path $lib) -and (Test-Path -LiteralPath "$f")
$j = $r | ConvertTo-Json -Compress
$j | Tee-Object C:\cp\resultat.txt
"::notice title=Essai JB ChordPilot::$j"
if (-not ($r.enMarche -and $r.licenceFermee -and $r.essai -eq 'demo' -and $r.webview2 -and $r.pixelsJaunes -gt 50 -and $r.exportExiste -and $r.uneSeuleInstance -and $r.fermeture -and $r.instExe -and $r.raccourci -and $r.doubleClic -and $r.desinstalle -and $r.chantsGardes -and $r.ecoute -like 'Ab 1:maj9 4:maj9 6:m9 5:9sus 1:maj9*')) { throw 'essai incomplet' }
