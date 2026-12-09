# Installation de Transcours pour Windows 10 / 11.
# Lancé par « INSTALLER.bat ». Internet est nécessaire UNE SEULE FOIS, pendant l'installation.
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Here

function Titre($t) { Write-Host ""; Write-Host "==> $t" -ForegroundColor Green }
function Stop-Erreur($t) {
    Write-Host ""; Write-Host "ERREUR : $t" -ForegroundColor Red
    Write-Host "Rien n'a été abîmé sur ton PC. Corrige le problème puis relance INSTALLER.bat."
    Read-Host "Appuie sur Entrée pour fermer"; exit 1
}

Write-Host "Installation de Transcours" -ForegroundColor Cyan

# Version hors ligne : Python portable, composants et modèles sont déjà dans le dossier.
$PortableW = Join-Path $Here "python\pythonw.exe"
$HorsLigne = (Test-Path $PortableW) -and (Test-Path (Join-Path $Here "modeles\nllb\model.bin"))
if ($HorsLigne) {
    Write-Host "Version hors ligne : aucune connexion internet n'est nécessaire."
    $Pythonw = $PortableW
    Titre "Vérification"
    & (Join-Path $Here "python\python.exe") -c "import faster_whisper, ctranslate2, piper_tts, flask, webview; print('Composants OK')"
    if ($LASTEXITCODE -ne 0) { Stop-Erreur "Un composant est abîmé. Recopie le dossier complet depuis la clé USB." }
} else {
Write-Host "Durée : 10 à 30 minutes selon ta connexion (environ 2 Go à télécharger)."

# 1. Python ---------------------------------------------------------------------------
Titre "1/5 Recherche de Python"
$Py = $null
foreach ($v in @("3.12", "3.11", "3.13")) {
    try {
        $exe = & py "-$v" -c "import sys; print(sys.executable)" 2>$null
        if ($LASTEXITCODE -eq 0 -and $exe) { $Py = $exe.Trim(); break }
    } catch {}
}
if (-not $Py) {
    $local = Join-Path $env:LOCALAPPDATA "Programs\Python\Python312\python.exe"
    if (Test-Path $local) { $Py = $local }
}
if (-not $Py) {
    Titre "Python n'est pas installé : téléchargement de Python 3.12 (programme officiel)"
    $inst = Join-Path $env:TEMP "python-3.12.8-amd64.exe"
    try {
        Invoke-WebRequest "https://www.python.org/ftp/python/3.12.8/python-3.12.8-amd64.exe" -OutFile $inst
    } catch { Stop-Erreur "Téléchargement de Python impossible. Vérifie ta connexion internet." }
    $p = Start-Process $inst -ArgumentList "/quiet InstallAllUsers=0 PrependPath=0 Include_launcher=1 Include_test=0 Include_tcltk=0 Shortcuts=0" -Wait -PassThru
    if ($p.ExitCode -ne 0) { Stop-Erreur "L'installation de Python a échoué (code $($p.ExitCode))." }
    $Py = Join-Path $env:LOCALAPPDATA "Programs\Python\Python312\python.exe"
    if (-not (Test-Path $Py)) { Stop-Erreur "Python est introuvable après son installation." }
}
Write-Host "Python : $Py"

# 2. Environnement isolé (n'affecte aucun autre logiciel) -----------------------------
Titre "2/5 Préparation de l'environnement"
$Venv = Join-Path $Here ".venv"
$VPy = Join-Path $Venv "Scripts\python.exe"
if (-not (Test-Path $VPy)) {
    & $Py -m venv $Venv
    if ($LASTEXITCODE -ne 0) { Stop-Erreur "Impossible de créer l'environnement Python." }
}

# 3. Bibliothèques ------------------------------------------------------------------------
Titre "3/5 Installation des composants (quelques minutes)"
& $VPy -m pip install --upgrade pip --quiet --disable-pip-version-check
& $VPy -m pip install -r (Join-Path $Here "requirements.txt") --disable-pip-version-check
if ($LASTEXITCODE -ne 0) { Stop-Erreur "L'installation des composants a échoué. Vérifie ta connexion internet." }

# 4. Modèles d'IA (une seule fois) ---------------------------------------------------------
Titre "4/5 Téléchargement des modèles d'IA (reconnaissance vocale, traduction, voix françaises)"
$qualites = @("equilibre")
$rep = Read-Host "Installer aussi le mode « Précis » (meilleure reconnaissance, plus lent, 1,5 Go de plus) ? O/N [N]"
if ($rep -match "^[oOyY]") { $qualites += "precis" }
& $VPy (Join-Path $Here "setup_models.py") --qualite @qualites
if ($LASTEXITCODE -ne 0) { Stop-Erreur "Le téléchargement des modèles a échoué. Relance l'installation : elle reprendra où elle s'est arrêtée." }

$Pythonw = Join-Path $Venv "Scripts\pythonw.exe"
}

# 5. Raccourcis ---------------------------------------------------------------------------------
Titre "5/5 Création des raccourcis"
$Shell = New-Object -ComObject WScript.Shell
$targets = @(
    (Join-Path ([Environment]::GetFolderPath("Desktop")) "Transcours.lnk"),
    (Join-Path ([Environment]::GetFolderPath("Programs")) "Transcours.lnk")
)
foreach ($lnkPath in $targets) {
    $lnk = $Shell.CreateShortcut($lnkPath)
    $lnk.TargetPath = $Pythonw
    $lnk.Arguments = '"' + (Join-Path $Here "lancer.pyw") + '"'
    $lnk.WorkingDirectory = $Here
    $lnk.IconLocation = Join-Path $Here "assets\transcours.ico"
    $lnk.Description = "Traduire et doubler mes cours en français"
    $lnk.Save()
}

Write-Host ""
Write-Host "Installation terminée !" -ForegroundColor Green
Write-Host "Ouvre Transcours avec l'icône « Transcours » sur ton bureau."
Write-Host "Le logiciel fonctionne sans internet."
$open = Read-Host "Ouvrir Transcours maintenant ? O/N [O]"
if ($open -notmatch "^[nN]") { Start-Process $Pythonw -ArgumentList ('"' + (Join-Path $Here "lancer.pyw") + '"') -WorkingDirectory $Here }
