#requires -Version 5.1
# Édition de contrôle 3. Un seul dépôt, acteur, événement, paquet et nom d’étiquette.
[CmdletBinding(DefaultParameterSetName='HorsLigne')]
param(
    [Parameter(Mandatory)][string]$Zip,
    [Parameter(Mandatory)][ValidatePattern('^[0-9a-fA-F]{64}$')][string]$Sha256,
    [Parameter(Mandatory,ParameterSetName='GitHub')][switch]$GitHubActions,
    [Parameter(Mandatory,ParameterSetName='GitHub')][ValidatePattern('^[0-9a-fA-F]{64}$')][string]$Sha256Recu,
    [Parameter(Mandatory,ParameterSetName='GitHub')][ValidatePattern('^[0-9a-fA-F]{64}$')][string]$Sha256Fichiers
)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'

# Contrôle réservé à la création de l’étiquette convenue sur le dépôt de Ricochet.
if (-not $GitHubActions) { throw 'Exécution réservée au contrôle manuel GitHub de cette édition.' }

function Confirmer-JobGitHub {
    if ($env:GITHUB_ACTIONS -cne 'true' -or $env:GITHUB_EVENT_NAME -cne 'push' -or
        $env:RUNNER_ENVIRONMENT -cne 'github-hosted' -or $env:GITHUB_SERVER_URL -cne 'https://github.com' -or
        $env:RUNNER_OS -cne 'Windows' -or $env:RUNNER_ARCH -cne 'X64' -or
        $env:GITHUB_RUN_ID -notmatch '^[0-9]+$' -or $env:RUNNER_TEMP -notmatch '^[a-z]:\\') {
        throw 'Ce mode exige une exécution manuelle sur une machine Windows x64 fournie par GitHub.'
    }
    if ($env:GITHUB_REPOSITORY -cne 'ichaiwizm/ricochet' -or
        $env:GITHUB_ACTOR -cne 'ichaiwizm' -or $env:GITHUB_TRIGGERING_ACTOR -cne 'ichaiwizm' -or
        $env:GITHUB_REF_TYPE -cne 'tag' -or $env:GITHUB_REF -cne 'refs/tags/controle-app-3-2') {
        throw 'Dépôt, acteur ou référence non retenus.'
    }
    $evenement = Get-Content -LiteralPath $env:GITHUB_EVENT_PATH -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($evenement.ref -cne $env:GITHUB_REF -or $evenement.repository.full_name -cne $env:GITHUB_REPOSITORY -or
        $evenement.sender.login -cne $env:GITHUB_ACTOR -or
        $evenement.created -isnot [bool] -or -not $evenement.created -or
        $evenement.deleted -isnot [bool] -or $evenement.deleted -or
        $evenement.forced -isnot [bool] -or $evenement.forced -or
        $evenement.before -cne ('0' * 40) -or $evenement.after -notmatch '^[0-9a-f]{40}$' -or $evenement.after -eq ('0' * 40)) {
        throw 'Seule la création de cette étiquette permet le contrôle.'
    }
    if ($Sha256 -ne '1ee875832093b15e92fae197252f0006c812630ec23f9280c005ce780380d6fe' -or
        $Sha256Recu -ne 'bea2da46a7aea5208021499a633df48362501b7f58b6ab73c9453319062da727' -or
        $Sha256Fichiers -ne '4981a948f494fece2de9fe0beba0bfb03ab15b44bd425a5de7631ca8e79a8753') {
        throw 'Les trois empreintes de cette édition sont requises.'
    }
    $base = [IO.Path]::GetFullPath($env:RUNNER_TEMP).TrimEnd('\') + '\'
    if (-not [IO.Path]::GetFullPath($Zip).StartsWith($base,[StringComparison]::OrdinalIgnoreCase)) {
        throw 'Déposer les trois fichiers dans le dossier temporaire de la machine GitHub.'
    }
}

function Confirmer-Machine {
    if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitProcess -or
        $env:PROCESSOR_ARCHITECTURE -ne 'AMD64') { throw 'Windows x64 et PowerShell 64 bits requis.' }
    # Les machines Windows hébergées par GitHub sont connectées et utilisent
    # un compte administrateur. Elles ne prouvent pas le parcours hors ligne.
    if ($GitHubActions) {
        Confirmer-JobGitHub
        return 'GitHub Actions Windows x64'
    }
    $compte = [Security.Principal.WindowsIdentity]::GetCurrent()
    try {
        $principal = [Security.Principal.WindowsPrincipal]::new($compte)
        if ($compte.IsSystem -or $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
            throw 'Ouvrir une session ordinaire dans la machine virtuelle.'
        }
    } finally { $compte.Dispose() }

    $machine = Get-CimInstance -ClassName Win32_ComputerSystem -Property Manufacturer,Model
    $modele = "$($machine.Manufacturer) / $($machine.Model)"
    if ($modele -notmatch '^(Microsoft Corporation / Virtual Machine|VMware, Inc\. / VMware Virtual Platform|(?:Oracle Corporation|innotek GmbH) / VirtualBox|QEMU / Standard PC \(.+\)|Parallels Software International Inc\. / Parallels Virtual Platform)$') {
        throw 'Machine virtuelle non reconnue. Contrôle interdit sur un poste ordinaire.'
    }
    if ([Net.NetworkInformation.NetworkInterface]::GetIsNetworkAvailable()) {
        throw 'Déconnecter les cartes réseau de la machine virtuelle avant le contrôle.'
    }
    return $modele
}

function Confirmer-ProfilVierge([switch]$AvantInstallation) {
    $absents = @($profil, "$local\Ricochet", "$local\Programs\Ricochet", "$programmes\Ricochet.lnk")
    if ($AvantInstallation) { $absents += @($racine, $lien, $cle, $journal) }
    foreach ($chemin in $absents) {
        if (Test-Path -LiteralPath $chemin) { throw "Profil déjà utilisé. Présence de $chemin" }
    }
    if (Get-Process -Name Ricochet -ErrorAction SilentlyContinue) { throw 'Ricochet est déjà ouvert.' }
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

$machine = Confirmer-Machine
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
if ($GitHubActions) {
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
    Extraire-Installateur $recu $installer
    Executer-Controle $installer '/S'
    $lignes = [IO.File]::ReadAllLines($journal)
    $webview = Confirmer-JournalInstallation $lignes $numero
    $installation = $lignes -join '|'
    Confirmer-Fichiers $attendus
    Confirmer-Inscription
    Executer-Controle $exe '--verifier'
    Confirmer-ProfilVierge
    Executer-Controle $retrait '/S'
    Confirmer-Retrait
    Confirmer-ProfilVierge
} finally {
    [IO.File]::Delete($installer)
    [IO.Directory]::Delete($travail)
}

[ordered]@{
    ok = $true
    machine = $machine
    windows = (Get-CimInstance -ClassName Win32_OperatingSystem -Property Version).Version
    numero = $numero
    sha256Archive = $Sha256
    application = $recu.application
    fichiers = $attendus.Count
    webview2 = $webview
    contenuVerifieAvantActivation = $true
    raccourci = $true
    verification = 0
    desinstallation = $true
} | ConvertTo-Json
