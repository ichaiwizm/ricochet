#requires -Version 7.3
# Compte local temporaire sur la seule machine Windows de cette étiquette.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Dossier)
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
        $env:GITHUB_REF_TYPE -cne 'tag' -or $env:GITHUB_REF -cne 'refs/tags/controle-ajout-windows-2' -or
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
$scriptFils = Join-Path $PSScriptRoot 'ajout.ps1'
$sources = @{
    'Ricochet-essai-ajout.zip'='298dc045e9dfa19d9ca11530be2a59c10f67836b3553a283e966fc92c5aec5b8'
    'recu.json'='c5ff4daa42037a18a44cf3f4477f1e564c7f886877e9b3da78898d5329e97438'
}
$lecture = @((Split-Path -Parent $Dossier), $PSScriptRoot, $Dossier)
foreach ($chemin in $lecture) {
    if ([IO.File]::GetAttributes($chemin) -band [IO.FileAttributes]::ReparsePoint) { throw 'Lien inattendu.' }
}
foreach ($entree in $sources.GetEnumerator()) {
    $fichier = Join-Path $Dossier $entree.Key
    Confirmer-Copie $fichier $entree.Value
    $lecture += $fichier
}
Confirmer-Copie $scriptFils '0c7d52dcbc160036ac47250020b37503e00e5c6c4ff14340c7e3e82e059361b8'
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
    # Le parent ne lance jamais l’application. Windows charge le profil et l’environnement du nouveau compte.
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
                            '-Reference',$env:GITHUB_REF,'-Archive',$sources['Ricochet-essai-ajout.zip'],'-Recu',$sources['recu.json'])) { $demarrage.ArgumentList.Add($argument) }
    Write-Output 'Compte temporaire créé. Lancement de PowerShell sous sa propre identité.'
    $processus = [Diagnostics.Process]::Start($demarrage)
    $sortie = $processus.StandardOutput.ReadToEndAsync()
    $erreur = $processus.StandardError.ReadToEndAsync()
    if (-not $processus.WaitForExit(480000)) { throw 'Délai du contrôle dépassé.' }
    $texte = $sortie.GetAwaiter().GetResult()
    $diagnostic = $erreur.GetAwaiter().GetResult()
    if ($processus.ExitCode -ne 0) {
        # Seuls des numéros de ligne et les mots de cette liste passent dans le journal.
        $numero = [regex]::Match($diagnostic,'ajout\.ps1:(\d+)').Groups[1].Value
        $etape = [regex]::Matches($texte,'(?m)^CONTROLE ([A-Z0-9_]+)\s*$') | Select-Object -Last 1
        $phase = if ($etape) { $etape.Groups[1].Value } else { 'DEMARRAGE' }
        $ouiNon = @('oui','non')
        $permis = [ordered]@{
            MOTIF = @('RICOCHET_FERME','FENETRE_GALERIE','GALERIE_OCCUPEE','FENETRE_JEU','NAVIGATEUR_JEU','TITRE_JEU','BOUTON_JEU','BOUTON_QUITTER',
                      'BOUTON_REPRENDRE','VOITURE_IMMOBILE','RECHERCHE_NON_RECUE','JEU_DEJA_PRESENT','MESSAGE_REFUSE','PARTIE_DERANGEE',
                      'FERMETURE_JEU','EDITION_51','EDITION_52','PERLE_MANQUEE','COMPTEUR_ABSENT','PAUSE_NON_FIGEE','REPRISE_ABSENTE',
                      'MOTEUR_CHANGE','PROCESSUS_CHANGE','FERMETURE','AUTRE_ERREUR')
            RICOCHET_OUVERT = $ouiNon; TOUCHES = @('aucune','clavier','messages','les-deux')
            FENETRE_GALERIE = $ouiNon; GALERIE_REPOND = $ouiNon; FENETRE_JEU = $ouiNon; NAVIGATEUR = $ouiNon; MESSAGE_ERREUR = $ouiNon; PREMIER_PLAN = $ouiNon
            EDITION = @('51','52','autre'); CHAMP = @('absent','vide','attendu','autre')
            TITRE = $ouiNon; BOUTON_SON = $ouiNon; BOUTON_REPRENDRE = $ouiNon; COMPTEUR = $ouiNon; LECTURE = @('incomplete')
        }
        foreach ($lu in [regex]::Matches($texte,'(?m)^DIAGNOSTIC ([A-Z_]+) ([A-Za-z0-9_-]{1,24})\r?$')) {
            $cle = $lu.Groups[1].Value
            $valeur = $lu.Groups[2].Value
            if (($cle -ceq 'APPEL' -and $valeur -cmatch '^[0-9]{1,4}$') -or ($permis.Contains($cle) -and $permis[$cle] -ccontains $valeur)) {
                Write-Output "$cle $valeur"
            }
        }
        throw "Échec sous compte ordinaire à la phase $phase, ligne $numero, code $($processus.ExitCode)."
    }
    $bilan = ($texte -replace '(?m)^CONTROLE [A-Z0-9_]+\r?\n','') | ConvertFrom-Json
    foreach ($preuve in 'standard','profilNeuf','carteAbsente','partieAvantAjout','ajoutPendantPartie','partieIntacte',
                        'cartePresente','jeuAjouteOuvert','actionSuivie','pauseFigee','repriseSuivie',
                        'memeProcessus','moteurInchange','fermeture') {
        if ($bilan.$preuve -isnot [bool] -or -not $bilan.$preuve) { throw "Preuve manquante : $preuve" }
    }
    if ($bilan.application -cne '099403b8bf09ce2ff87a75f5ab544bbd35d13f4a02e31b463bdf054c9d5dd3bb' -or $bilan.numeros[0] -ne 51 -or $bilan.numeros[1] -ne 52) {
        throw 'Le bilan ne décrit pas les deux éditions relues.'
    }
} finally {
    if ($null -ne $processus) { $processus.Dispose() }
    $secret.Dispose()
    if ($null -ne $compte) {
        Remove-LocalUser -SID $compte.SID
        if (Get-LocalUser | Where-Object { $_.SID -eq $compte.SID }) { throw 'Compte temporaire encore présent.' }
        Write-Output 'Compte créé pour cette tâche retiré.'
    }
}
# Petites vues de la seule fenêtre de Ricochet, en lignes courtes. Aucun autre fichier n’est conservé.
foreach ($vue in $bilan.vues.PSObject.Properties) {
    Write-Output "VUE $($vue.Name)"
    $vue.Value -split '(.{180})' | Where-Object { $_ } | ForEach-Object { Write-Output "| $_" }
}
$bilan.PSObject.Properties.Remove('vues')
$bilan | ConvertTo-Json
