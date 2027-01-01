#requires -Version 7.3
# Ce lecteur est lancé par compte.ps1 après validation de la tâche et des empreintes.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Dossier,
    [Parameter(Mandatory)][ValidatePattern('^S-1-5-21-(\d+-){3}\d+$')][string]$Identite,
    [Parameter(Mandatory)][ValidatePattern('^[1-9]\d*$')][string]$Tache,
    [Parameter(Mandatory)][string]$Reference
)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'
$PSStyle.OutputRendering = 'PlainText'
$Zip = Join-Path $Dossier 'Ricochet-Public-4-Windows-x64.zip'
$Sha256 = 'c629164bd80ff6cfea9e091ac5650474e1f0ef8b00a33c7035cb37b53e9a2a2d'
$Sha256Recu = '3646b20db520cb7edabc16fcc1f16a361469d3168bd930a7714b5cc86b3f4191'
$Sha256Fichiers = '4022fb5760bcc462b1b80cbf8548e96a044c9c56d0264c9e0dd35310909342c6'

function Confirmer-Machine {
    if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitProcess -or
        $env:PROCESSOR_ARCHITECTURE -ne 'AMD64' -or $Reference -cne 'refs/tags/controle-app-4-1' -or
        $PSScriptRoot -notmatch '^[a-z]:\\.+\\ricochet\\Windows$' -or
        $Dossier -ne (Join-Path (Split-Path -Parent $PSScriptRoot) 'paquet')) { throw 'Contexte incorrect.' }
    $compte = [Security.Principal.WindowsIdentity]::GetCurrent()
    try {
        $principal = [Security.Principal.WindowsPrincipal]::new($compte)
        if ($compte.User.Value -cne $Identite -or $compte.IsSystem -or
            $compte.Name -notmatch '^[^\\]+\\Rico[0-9a-f]{12}$' -or
            $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
            throw 'Le profil ne correspond pas au compte temporaire ordinaire attendu.'
        }
    } finally { $compte.Dispose() }
    Confirmer-CompteStandard
    $maison = [Environment]::GetFolderPath('UserProfile')
    $inscrit = (Get-ItemProperty -LiteralPath "HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\ProfileList\$Identite").ProfileImagePath
    if ($maison -ne [Environment]::ExpandEnvironmentVariables($inscrit) -or
        (Split-Path -Leaf $maison) -ne [Environment]::UserName -or $env:USERPROFILE -ne $maison) {
        throw 'Dossier personnel inattendu.'
    }
    foreach ($genre in 'LocalApplicationData','ApplicationData','Programs') {
        $chemin = [Environment]::GetFolderPath($genre, 'Create')
        if (-not $chemin.StartsWith(($maison + '\'), [StringComparison]::OrdinalIgnoreCase)) {
            throw 'Les dossiers ne sont pas dans le profil neuf.'
        }
    }
    $localNeuf = [Environment]::GetFolderPath('LocalApplicationData')
    if ($env:LOCALAPPDATA -ne $localNeuf) { throw 'Dossier local incorrect.' }
    $temporaire = Join-Path $localNeuf 'Temp'
    [void][IO.Directory]::CreateDirectory($temporaire)
    Refuser-Lien $temporaire
    $env:TEMP = $temporaire
    $env:TMP = $temporaire
    if ([IO.Path]::GetTempPath().TrimEnd('\') -ne $temporaire) { throw 'Dossier temporaire incorrect.' }
    return 'GitHub Actions Windows x64, compte local standard neuf'
}

function Confirmer-ProfilVierge([switch]$AvantInstallation, [switch]$ApresParcours) {
    $absents = @("$local\Ricochet", "$local\Programs\Ricochet", "$programmes\Ricochet.lnk")
    if (-not $ApresParcours) { $absents += $profil }
    if ($AvantInstallation) { $absents += @($racine, $lien, $cle, $journal) }
    foreach ($chemin in $absents) {
        if (Test-Path -LiteralPath $chemin) { throw "Profil déjà utilisé. Présence de $chemin" }
    }
    if (Get-Process -Name Ricochet -ErrorAction SilentlyContinue) { throw 'Ricochet est déjà ouvert.' }
}

function Confirmer-CompteStandard {
    # Un administrateur sous contrôle de compte utilisateur peut avoir lancé
    # PowerShell sans élévation. Dans ce cas, le groupe reste associé au compte.
    $groupes = & "$env:SystemRoot\System32\whoami.exe" /groups /fo csv /nh
    if ($LASTEXITCODE -ne 0 -or -not (Compte-Ordinaire $groupes)) {
        throw 'Ce contrôle exige un compte Utilisateurs sans appartenance au groupe Administrateurs.'
    }
}

function Compte-Ordinaire([string[]]$lignes) {
    return ($null -ne $lignes) -and -not ($lignes -match '"S-1-5-32-544"') -and
           [bool]($lignes -match '"S-1-5-32-545"')
}


function Ouvrir-Galerie {
    Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
public static class GaleriePublique {
    [StructLayout(LayoutKind.Sequential)] struct Cadre { public int x1,y1,x2,y2; }
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h,StringBuilder nom,int n);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h,StringBuilder nom,int n);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h,out Cadre cadre);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h,uint msg,IntPtr w,IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeout(IntPtr h,uint msg,IntPtr w,IntPtr l,uint options,uint ms,out IntPtr rep);
    public static bool Lire(Process p,bool fermer) {
        p.Refresh();
        var h=p.MainWindowHandle;
        uint id;
        var nom=new StringBuilder(128);
        Cadre cadre;
        if(h==IntPtr.Zero || GetWindowThreadProcessId(h,out id)==0 || id!=p.Id || !IsWindowVisible(h) ||
           GetClassName(h,nom,nom.Capacity)==0 || nom.ToString()!="Ricochet.Galerie" ||
           GetWindowText(h,nom,nom.Capacity)==0 || nom.ToString()!="Ricochet Public" ||
           !GetClientRect(h,out cadre) || cadre.x2-cadre.x1<800 || cadre.y2-cadre.y1<480) return false;
        IntPtr rep;
        if(SendMessageTimeout(h,0,IntPtr.Zero,IntPtr.Zero,2,1500,out rep)==IntPtr.Zero) return false;
        return !fermer || PostMessage(h,0x10,IntPtr.Zero,IntPtr.Zero);
    }
}
'@
    $debut = [Diagnostics.ProcessStartInfo]::new($exe)
    $debut.WorkingDirectory = $application
    $debut.UseShellExecute = $false
    $instance = [Diagnostics.Process]::Start($debut)
    try {
        $vues = 0
        $chrono = [Diagnostics.Stopwatch]::StartNew()
        do {
            if ($instance.WaitForExit(250)) { throw "L’application a quitté avant sa galerie." }
            if ([GaleriePublique]::Lire($instance,$false)) { $vues++ } else { $vues = 0 }
        } while ($vues -lt 5 -and $chrono.Elapsed.TotalSeconds -lt 45)
        if ($vues -lt 5) { throw 'Galerie non observée.' }
        Write-Output 'CONTROLE FERMETURE'
        if (-not [GaleriePublique]::Lire($instance,$true) -or
            -not $instance.WaitForExit(20000) -or $instance.ExitCode -ne 0) { throw 'Fermeture de la copie non confirmée.' }
    } finally { $instance.Dispose() }
}

function Refuser-Lien([string]$chemin) {
    if ([IO.File]::GetAttributes($chemin) -band [IO.FileAttributes]::ReparsePoint) {
        throw "Un lien redirige le chemin attendu — $chemin"
    }
}

function Lire-Inventaire($fichiers, $recu) {
    $attendus = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach ($ligne in $fichiers.PSObject.Properties) {
        $nom = $ligne.Name
        $valeur = $ligne.Value
        if ($nom -cnotmatch '^(Ricochet\.exe|Ricochet\.png|WebView2Loader\.dll|(?:ressources|licences)/.+)$' -or
            $nom -match '(^|/)(\.|/)|[\\:]|/$' -or $valeur.sha256 -notmatch '^[0-9a-f]{64}$' -or
            $valeur.octets -notmatch '^[0-9]+$') { throw "Entrée invalide dans fichiers.json — $nom" }
        $attendus.Add($nom, $valeur)
    }
    if (-not $attendus.ContainsKey('Ricochet.exe') -or $attendus['Ricochet.exe'].sha256 -ne $recu.application) {
        throw "Le reçu et l’inventaire désignent des applications différentes."
    }
    return $attendus
}

function Extraire-Installateur($recu, $destination) {
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $flux = [IO.File]::OpenRead($Zip)
    try {
        if ((Get-FileHash -InputStream $flux -Algorithm SHA256).Hash -ne $Sha256) {
            throw "Le ZIP diffère de l’empreinte fournie."
        }
        $flux.Position = 0
        $archive = [IO.Compression.ZipArchive]::new($flux, [IO.Compression.ZipArchiveMode]::Read)
        try {
            if ($archive.Entries.Count -ne 1 -or $archive.Entries[0].FullName -cne $recu.paquet) {
                throw "Le ZIP doit contenir uniquement l’installateur annoncé, à sa racine."
            }
            [IO.Compression.ZipFileExtensions]::ExtractToFile($archive.Entries[0], $destination)
        } finally { $archive.Dispose() }
    } finally { $flux.Dispose() }
    if ((Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne $recu.sha256) {
        throw "L’installateur extrait diffère du reçu."
    }
}

function Executer-Controle([string]$programme, [string]$option) {
    $demarrage = [Diagnostics.ProcessStartInfo]::new($programme, $option)
    $demarrage.UseShellExecute = $false
    $demarrage.CreateNoWindow = $true
    # Le répertoire courant doit rester hors du dossier que NSIS va retirer.
    $demarrage.WorkingDirectory = $travail
    $processus = [Diagnostics.Process]::Start($demarrage)
    try {
        if (-not $processus.WaitForExit(300000)) { throw "Délai dépassé pour $programme $option" }
        if ($processus.ExitCode -ne 0) { throw "$programme $option a rendu le code $($processus.ExitCode)." }
    } finally { $processus.Dispose() }
}

function Confirmer-Fichiers($attendus) {
    Refuser-Lien $racine
    Refuser-Lien $application
    $ajouts = @('Edition.ini', 'Inventaire.txt', 'Desinstaller.exe')
    $aLire = [Collections.Generic.Stack[string]]::new()
    $aLire.Push($application)
    $vus = 0
    while ($aLire.Count) {
        foreach ($element in Get-ChildItem -LiteralPath ($aLire.Pop()) -Force) {
            if ($element.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Lien inattendu — $element" }
            if ($element.PSIsContainer) { $aLire.Push($element.FullName); continue }
            # Construire le nom depuis le disque, sans ouvrir de chemin issu du JSON.
            $nom = $element.FullName.Substring($application.Length + 1).Replace('\', '/')
            if ($nom -cin $ajouts -and $element.Length -gt 0) { $ajouts = @($ajouts -cne $nom); continue }
            if (-not $attendus.ContainsKey($nom)) { throw "Fichier inattendu — $nom" }
            $valeur = $attendus[$nom]
            if ($element.Length -ne $valeur.octets -or
                (Get-FileHash -LiteralPath $element.FullName -Algorithm SHA256).Hash -ne $valeur.sha256) {
                throw "Taille ou empreinte incorrecte — $nom"
            }
            $vus++
        }
    }
    if ($vus -ne $attendus.Count -or $ajouts.Count) { throw "Des fichiers manquent dans l’installation." }
}

function Confirmer-Inscription {
    $inscription = Get-ItemProperty -LiteralPath $cle
    if ($inscription.DisplayName -cne 'Ricochet Public' -or $inscription.DisplayVersion -ne "$numero" -or
        $inscription.InstallLocation -ne $application -or $inscription.QuietUninstallString -ne ('"' + $retrait + '" /S')) {
        throw "L’inscription dans les applications Windows ne correspond pas au paquet."
    }
    if (-not [IO.File]::Exists($lien)) { throw 'Raccourci du menu Démarrer absent.' }
    $raccourci = (New-Object -ComObject WScript.Shell).CreateShortcut($lien)
    if ($raccourci.TargetPath -ne $exe -or $raccourci.Arguments) { throw 'Raccourci du menu Démarrer incorrect.' }
}

function Confirmer-JournalInstallation([string[]]$lignes, [int]$version) {
    # L’installateur lance lui-même --verifier avant d’activer la copie.
    # Chaque étape est obligatoire. Ne jamais publier le texte libre d’un journal.
    $attendues = @("INSTALLATION $version", 'WEBVIEW2', 'EXTRACTION_TERMINEE',
                   'CONTENU_VERIFIE', "VERSION_ACTIVE $version", 'INSTALLE')
    for ($i = 0; $i -lt [Math]::Max($attendues.Count, $lignes.Count); $i++) {
        $lu = if ($i -lt $lignes.Count) { $lignes[$i] } else { '' }
        $attendue = if ($i -lt $attendues.Count) { $attendues[$i] } else { 'fin' }
        if ($i -eq 1 -and $lu -cin @('WEBVIEW2_PRET', 'WEBVIEW2_ABSENT_OU_ANCIEN')) { continue }
        if ($i -ne 1 -and $i -lt $attendues.Count -and $lu -ceq $attendue) { continue }
        $etape = if ($i -ge $lignes.Count) { 'absente' }
                 elseif ($lu -cin $attendues -or $lu -cin @('WEBVIEW2_PRET', 'WEBVIEW2_ABSENT_OU_ANCIEN',
                         'WEBVIEW2_PREPARATION', 'CONTENU_INVALIDE', 'INSCRIPTION_INCOMPLETE')) { $lu }
                 else { 'inconnue' }
        throw "Installation silencieuse non confirmée par le journal. Ligne $($i+1) attendue $attendue, lue $etape."
    }
    return $lignes[1]
}

function Confirmer-Retrait {
    # Le premier processus NSIS se termine avant la copie temporaire de désinstallation.
    $temps = [Diagnostics.Stopwatch]::StartNew()
    do {
        if (-not (Test-Path -LiteralPath $racine) -and -not (Test-Path -LiteralPath $lien) -and
            -not (Test-Path -LiteralPath $cle)) {
            try {
                $fin = [IO.File]::ReadAllLines($journal) -join '|'
                if ($fin -ceq "$installation|DESINSTALLATION|DESINSTALLE") { return }
            } catch [IO.IOException] { } # Le journal peut être encore ouvert par NSIS.
        }
        Start-Sleep -Milliseconds 250
    } while ($temps.Elapsed.TotalSeconds -lt 60)
    throw 'Désinstallation non confirmée par le journal, le dossier, le raccourci et le registre.'
}

Write-Output 'CONTROLE IDENTITE'
$machine = Confirmer-Machine
Write-Output 'CONTROLE PROFIL_NEUF'
if ($Zip -notmatch '^[a-z]:\\' -or [IO.DriveInfo]::new($Zip.Substring(0, 3)).DriveType -notin @('Fixed','CDRom')) {
    throw 'Fournir le chemin absolu du ZIP sur un disque local ou un DVD de la machine virtuelle.'
}
$local = [Environment]::GetFolderPath('LocalApplicationData')
$programmes = [Environment]::GetFolderPath('Programs')
$racine = Join-Path $local 'Programs\RicochetPublic'
$profil = Join-Path $local 'RicochetPublic'
$application = Join-Path $racine 'Application'
$exe = Join-Path $application 'Ricochet.exe'
$retrait = Join-Path $application 'Desinstaller.exe'
$lien = Join-Path $programmes 'Ricochet Public.lnk'
$cle = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\RicochetPublic'
$journal = Join-Path ([IO.Path]::GetTempPath()) 'RicochetPublic-installation.log'
Confirmer-ProfilVierge -AvantInstallation
Refuser-Lien $local
Refuser-Lien $programmes
$installations = Join-Path $local 'Programs'
if (Test-Path -LiteralPath $installations) { Refuser-Lien $installations }
Refuser-Lien $Zip

$dossier = [IO.Path]::GetDirectoryName($Zip)
& {
    Refuser-Lien $dossier
    foreach ($e in @{'recu.json'=$Sha256Recu; 'fichiers.json'=$Sha256Fichiers}.GetEnumerator()) {
        $source = Join-Path $dossier $e.Key
        Refuser-Lien $source
        if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $e.Value) {
            throw "Empreinte incorrecte pour $($e.Key)."
        }
    }
}
$recu = Get-Content -LiteralPath (Join-Path $dossier 'recu.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$numero = [int]$recu.numero
$nom = "Ricochet-Public-$numero-Windows-x64"
if ($numero -lt 1 -or $numero -gt 65535 -or $recu.archive -cne "$nom.zip" -or $recu.paquet -cne "$nom.exe" -or
    [IO.Path]::GetFileName($Zip) -cne $recu.archive -or $recu.sha256Archive -ne $Sha256) {
    throw "Le reçu ne correspond pas au ZIP et à l’empreinte fournie."
}
$fichiers = Get-Content -LiteralPath (Join-Path $dossier 'fichiers.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$attendus = Lire-Inventaire $fichiers $recu
if ($attendus.Count -ne $recu.fichiers) { throw 'Nombre de fichiers différent du reçu.' }
$travail = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString('N'))
$installer = Join-Path $travail 'Installer.exe'
[void](New-Item -ItemType Directory -Path $travail)
try {
    Write-Output 'CONTROLE EXTRACTION'
    Extraire-Installateur $recu $installer
    Write-Output 'CONTROLE INSTALLATION'
    Executer-Controle $installer '/S'
    Write-Output 'CONTROLE JOURNAL'
    $lignes = [IO.File]::ReadAllLines($journal)
    $webview = Confirmer-JournalInstallation $lignes $numero
    $installation = $lignes -join '|'
    Write-Output 'CONTROLE FICHIERS'
    Confirmer-Fichiers $attendus
    Write-Output 'CONTROLE INSCRIPTION'
    Confirmer-Inscription
    Write-Output 'CONTROLE CATALOGUE'
    Executer-Controle $exe '--verifier'
    Confirmer-ProfilVierge
    if ($webview -cne 'WEBVIEW2_PRET') { throw 'WebView2 indisponible.' }
    Write-Output 'CONTROLE GALERIE'
    Ouvrir-Galerie
    Confirmer-ProfilVierge -ApresParcours
    Confirmer-Fichiers $attendus
    Confirmer-Inscription
    Write-Output 'CONTROLE DESINSTALLATION'
    Executer-Controle $retrait '/S'
    Confirmer-Retrait
    Confirmer-ProfilVierge -ApresParcours
} finally {
    [IO.File]::Delete($installer)
    [IO.Directory]::Delete($travail)
}

[ordered]@{
    ok = $true
    standard = $true
    administrateur = $false
    galerie = $true
    fermeture = $true
    jeuLance = $false
    avertissementNavigateurTeste = $false
    machine = $machine
    windows = [Environment]::OSVersion.Version.ToString()
    numero = $numero
    sha256Archive = $Sha256
    application = $recu.application
    fichiers = $attendus.Count
    webview2 = $webview
    contenuVerifieAvantActivation = $true
    raccourci = $true
    verification = 0
    desinstallation = $true
} | ConvertTo-Json -Compress
