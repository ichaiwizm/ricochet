#requires -Version 7.3
# Compte local temporaire sur la seule machine Windows de cette étiquette.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Dossier, [switch]$MiseANiveau)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'

function Confirmer-Tache {
    if (-not [Environment]::Is64BitProcess -or $env:OS -cne 'Windows_NT' -or
        $env:PROCESSOR_ARCHITECTURE -cne 'AMD64' -or $env:GITHUB_ACTIONS -cne 'true' -or
        $env:RUNNER_ENVIRONMENT -cne 'github-hosted' -or $env:GITHUB_SERVER_URL -cne 'https://github.com' -or
        $env:RUNNER_OS -cne 'Windows' -or $env:RUNNER_ARCH -cne 'X64' -or
        $env:GITHUB_RUN_ID -notmatch '^[1-9][0-9]*$' -or $env:GITHUB_RUN_ATTEMPT -cne '1' -or
        $env:GITHUB_EVENT_NAME -cne 'push' -or $env:GITHUB_REPOSITORY -cne 'ichaiwizm/ricochet' -or
        $env:GITHUB_ACTOR -cne 'ichaiwizm' -or $env:GITHUB_TRIGGERING_ACTOR -cne 'ichaiwizm' -or
        $env:GITHUB_REF_TYPE -cne 'tag' -or $env:GITHUB_REF -cne 'refs/tags/controle-jeux-windows-1' -or
        $env:RUNNER_TEMP -notmatch '^[a-z]:\\') { throw 'Exécution non autorisée.' }
    $e = Get-Content -LiteralPath $env:GITHUB_EVENT_PATH -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($e.ref -cne $env:GITHUB_REF -or $e.repository.full_name -cne $env:GITHUB_REPOSITORY -or
        $e.sender.login -cne $env:GITHUB_ACTOR -or $e.before -cne ('0' * 40) -or
        $e.after -cnotmatch '^[0-9a-f]{40}$' -or $e.after -eq ('0' * 40) -or $e.after -cne $env:GITHUB_SHA -or
        $e.created -isnot [bool] -or -not $e.created -or $e.deleted -isnot [bool] -or $e.deleted -or
        $e.forced -isnot [bool] -or $e.forced) { throw 'Création de cette étiquette non confirmée.' }
    $racine = Join-Path ([IO.Path]::GetFullPath($env:RUNNER_TEMP)) 'ricochet'
    if ($Dossier -ne (Join-Path $racine 'paquet') -or $PSScriptRoot -ne (Join-Path $racine 'Windows')) {
        throw 'Dossiers inattendus sur la machine GitHub.'
    }
}

function Confirmer-Copie([string]$Chemin, [string]$Attendu) {
    if ([IO.File]::GetAttributes($Chemin) -band [IO.FileAttributes]::ReparsePoint -or
        (Get-FileHash -LiteralPath $Chemin -Algorithm SHA256).Hash -ne $Attendu) {
        throw 'Les octets présents ne correspondent pas aux fichiers relus.'
    }
}

function Permettre-Lecture([string]$Chemin, $Sid) {
    $droits = Get-Acl -LiteralPath $Chemin
    $droits.AddAccessRule([Security.AccessControl.FileSystemAccessRule]::new($Sid, 'ReadAndExecute', 'Allow'))
    Set-Acl -LiteralPath $Chemin -AclObject $droits
}

Confirmer-Tache
$scriptFils = Join-Path $PSScriptRoot 'verifier.ps1'
$sources = @{
    'Ricochet-Public-6.1-Windows-x64.exe'='efd0010c9853c27189c8868bf66efb0a34d8b1274630964a28418f71ad29154f'
    'recu.json'='65615dced7b98af36eb6232b703ee50648c6230e9e482ca99a9e299079c294a9'
    'fichiers.json'='79540c1bfddd8be95260ef8ce1ae7f6b4740f46d92fa06af7750891f9a7fc17d'
}
if ($MiseANiveau) { $sources['Ricochet-Public-6-Windows-x64.exe'] = 'a113baa8a00ee06679b2776fa975026fbd94227cfccab9173480cb4125f163a8' }
$lecture = @((Split-Path -Parent $Dossier), $PSScriptRoot, $Dossier)
foreach ($chemin in $lecture) {
    if ([IO.File]::GetAttributes($chemin) -band [IO.FileAttributes]::ReparsePoint) { throw 'Lien inattendu.' }
}
foreach ($entree in $sources.GetEnumerator()) {
    $fichier = Join-Path $Dossier $entree.Key
    Confirmer-Copie $fichier $entree.Value
    $lecture += $fichier
}
Confirmer-Copie $scriptFils 'd2f362261cb64e64dc51488e500797b5f2fbc080170da2bd93e47ee7525956cc'
$lecture += $scriptFils
$nom = 'Rico' + [guid]::NewGuid().ToString('N').Substring(0,12)
$secret = [Security.SecureString]::new()
$compte = $null
$processus = $null
try {
    # Usage unique en mémoire, aucune valeur dans les arguments, l’environnement ou les journaux.
    foreach ($alphabet in @('ABCDEFGHJKLMNPQRSTUVWXYZ','abcdefghijkmnopqrstuvwxyz','23456789','!%+:-=?@')) {
        for ($i=0; $i -lt 9; $i++) {
            $secret.AppendChar($alphabet[[Security.Cryptography.RandomNumberGenerator]::GetInt32($alphabet.Length)])
        }
    }
    $secret.MakeReadOnly()
    $compte = New-LocalUser -Name $nom -Password $secret -AccountExpires (Get-Date).AddHours(1)
    $utilisateurs = [Security.Principal.SecurityIdentifier]::new('S-1-5-32-545')
    if (-not (Get-LocalGroupMember -SID $utilisateurs | Where-Object { $_.SID -eq $compte.SID })) {
        Add-LocalGroupMember -SID $utilisateurs -Member $compte
    }
    foreach ($chemin in $lecture) { Permettre-Lecture $chemin $compte.SID }
    # Le parent ne lance jamais l’installateur. Windows charge le profil et l’environnement du nouveau compte.
    $demarrage = [Diagnostics.ProcessStartInfo]::new((Join-Path $PSHOME 'pwsh.exe'))
    $demarrage.UserName = $nom
    $demarrage.Domain = [Environment]::MachineName
    $demarrage.Password = $secret
    $demarrage.LoadUserProfile = $true
    $demarrage.UseShellExecute = $false
    $demarrage.WorkingDirectory = $PSScriptRoot
    $demarrage.RedirectStandardOutput = $true
    $demarrage.RedirectStandardError = $true
    foreach ($argument in @('-NoLogo','-NoProfile','-NonInteractive','-File',$scriptFils,
                            '-Identite',$compte.SID.Value,'-Dossier',$Dossier,'-Tache',$env:GITHUB_RUN_ID,
                            '-Reference',$env:GITHUB_REF)) { $demarrage.ArgumentList.Add($argument) }
    if ($MiseANiveau) { $demarrage.ArgumentList.Add('-MiseANiveau') }
    Write-Output 'Compte temporaire créé. Lancement de PowerShell sous sa propre identité.'
    $processus = [Diagnostics.Process]::Start($demarrage)
    $sortie = $processus.StandardOutput.ReadToEndAsync()
    $erreur = $processus.StandardError.ReadToEndAsync()
    if (-not $processus.WaitForExit(1500000)) { throw 'Délai du contrôle dépassé.' }
    $texte = $sortie.GetAwaiter().GetResult()
    $diagnostic = $erreur.GetAwaiter().GetResult()
    if ($processus.ExitCode -ne 0) {
        $numero = [regex]::Match($diagnostic,'verifier\.ps1:(\d+)').Groups[1].Value
        $etape = [regex]::Matches($texte,'(?m)^CONTROLE ([A-Z0-9_]+)\s*$') | Select-Object -Last 1
        $phase = if ($etape) { $etape.Groups[1].Value } else { 'DEMARRAGE' }
        throw "Échec sous compte ordinaire à la phase $phase, ligne $numero, code $($processus.ExitCode)."
    }
    $bilan = ($texte -replace '(?m)^CONTROLE [A-Z0-9_]+\r?\n','') | ConvertFrom-Json
    if ($bilan.ok -ne $true -or $bilan.numero -ne 6 -or $bilan.fichiers -ne 823 -or
        $bilan.contenus -cne 'fe5fadfc755368e904074eb3fdc9c805c0d18ebe75bc05fe274b304bac8d10a8' -or
        $bilan.sha256Installateur -ne $sources['Ricochet-Public-6.1-Windows-x64.exe'] -or
        $bilan.application -ne '7f6903de592927783c0765edf4453c85ae01610df67e796575b9973aabf644f3' -or
        $bilan.standard -ne $true -or $bilan.miseANiveau -ne [bool]$MiseANiveau -or $bilan.administrateur -ne $false -or
        $bilan.webview2 -ne 'WEBVIEW2_PRET' -or -not $bilan.contenuVerifieAvantActivation -or
        -not $bilan.raccourci -or $bilan.verification -ne 0 -or -not $bilan.desinstallation -or
        -not $bilan.galerie -or -not $bilan.fermeture) { throw 'Preuves de contrôle incomplètes.' }
} finally {
    if ($null -ne $processus) { $processus.Dispose() }
    $secret.Dispose()
    if ($null -ne $compte) {
        Remove-LocalUser -SID $compte.SID
        if (Get-LocalUser | Where-Object { $_.SID -eq $compte.SID }) { throw 'Compte temporaire encore présent.' }
        Write-Output 'Compte créé pour cette tâche retiré.'
    }
}
$bilan | ConvertTo-Json
