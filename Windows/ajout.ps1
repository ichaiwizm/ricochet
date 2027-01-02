#requires -Version 7.3
# Lancé par compte.ps1 sous un compte ordinaire neuf. Ajoute un jeu à Ricochet pendant une partie.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Dossier,
    [Parameter(Mandatory)][ValidatePattern('^S-1-5-21-(\d+-){3}\d+$')][string]$Identite,
    [Parameter(Mandatory)][ValidatePattern('^[1-9]\d*$')][string]$Tache,
    [Parameter(Mandatory)][string]$Reference,
    [Parameter(Mandatory)][ValidatePattern('^[0-9a-f]{64}$')][string]$Archive,
    [Parameter(Mandatory)][ValidatePattern('^[0-9a-f]{64}$')][string]$Recu
)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'
$PSStyle.OutputRendering = 'PlainText'

function Confirmer-Machine {
    if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitProcess -or
        $env:PROCESSOR_ARCHITECTURE -ne 'AMD64' -or $Reference -cne 'refs/tags/controle-ajout-windows-1' -or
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

function Refuser-Lien([string]$chemin) {
    if ([IO.File]::GetAttributes($chemin) -band [IO.FileAttributes]::ReparsePoint) {
        throw "Un lien redirige le chemin attendu — $chemin"
    }
}

Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Drawing.Common
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class Lecteur {
    public struct Cadre { public int x1,y1,x2,y2; }
    public struct Point { public int x,y; }
    [StructLayout(LayoutKind.Sequential)] struct Clavier { public ushort vk, scan; public uint options, temps; public IntPtr extra; }
    [StructLayout(LayoutKind.Explicit,Size=40)] struct Entree {
        [FieldOffset(0)] public uint type;
        [FieldOffset(8)] public Clavier k;
    }
    delegate bool Visiteur(IntPtr h,IntPtr p);
    [DllImport("user32.dll")] static extern bool EnumWindows(Visiteur v,IntPtr p);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h,Visiteur v,IntPtr p);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h,StringBuilder nom,int n);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr GetProp(IntPtr h,string nom);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h,uint msg,IntPtr w,IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll",SetLastError=true)] static extern uint SendInput(uint n,Entree[] e,int taille);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint vk,uint mode);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h,out Cadre r);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h,IntPtr dessin,uint options);
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr c);
    static string Classe(IntPtr h) { var n=new StringBuilder(128); GetClassName(h,n,128); return n.ToString(); }
    public static void Preparer() { SetProcessDpiAwarenessContext((IntPtr)(-4)); }
    // Seulement les fenêtres du processus que ce contrôle a démarré.
    public static IntPtr Fenetre(int pid,string classe) {
        IntPtr trouvee=IntPtr.Zero;
        EnumWindows((h,p)=>{
            uint id; GetWindowThreadProcessId(h,out id);
            if (id==pid && IsWindowVisible(h) && Classe(h)==classe) { trouvee=h; return false; }
            return true;
        },IntPtr.Zero);
        return trouvee;
    }
    public static long Edition(IntPtr h) { return GetProp(h,"Ricochet.Edition").ToInt64(); }
    public static bool Devant(IntPtr h) {
        if (GetForegroundWindow()==h) return true;
        Envoyer(0x12,0,true); SetForegroundWindow(h); Envoyer(0x12,0,false);
        return GetForegroundWindow()==h;
    }
    static void Envoyer(ushort vk,ushort lettre,bool bas) {
        var e=new Entree[1];
        e[0].type=1;
        e[0].k.vk=vk; e[0].k.scan=lettre!=0?lettre:(ushort)MapVirtualKey(vk,0);
        e[0].k.options=(lettre!=0?4u:0u)|(bas?0u:2u);
        if (SendInput(1,e,Marshal.SizeOf(typeof(Entree)))!=1) throw new Exception("Touche refusée par Windows.");
    }
    public static void Touche(ushort vk) { Envoyer(vk,0,true); System.Threading.Thread.Sleep(90); Envoyer(vk,0,false); }
    public static void Combinaison(ushort tenue,ushort vk) { Envoyer(tenue,0,true); Touche(vk); Envoyer(tenue,0,false); }
    public static void Ecrire(string s) { foreach (char c in s) { Envoyer(0,c,true); Envoyer(0,c,false); System.Threading.Thread.Sleep(60); } }
    // Repli si Windows garde une autre fenêtre devant. Le bilan dit lequel des deux chemins a servi.
    public static void Poster(IntPtr h,int vk) {
        PostMessage(h,0x100,(IntPtr)vk,(IntPtr)(1|(int)(MapVirtualKey((uint)vk,0)<<16)));
        System.Threading.Thread.Sleep(90);
        PostMessage(h,0x101,(IntPtr)vk,(IntPtr)unchecked((int)0xc0000001|(int)(MapVirtualKey((uint)vk,0)<<16)));
    }
    public static void PosterTexte(IntPtr h,string s) { foreach (char c in s) PostMessage(h,0x102,(IntPtr)c,(IntPtr)1); }
    public static List<IntPtr> Navigateur(IntPtr h) {
        var v=new List<IntPtr>();
        EnumChildWindows(h,(f,p)=>{ if (Classe(f).StartsWith("Chrome_WidgetWin")) v.Add(f); return true; },IntPtr.Zero);
        return v;
    }
    // Le message de l'installation, jamais une commande qui fabriquerait la carte.
    public static bool Prevenir(IntPtr h) { return PostMessage(h,0x8037,IntPtr.Zero,IntPtr.Zero); }
    public static bool Fermer(IntPtr h) { return PostMessage(h,0x10,IntPtr.Zero,IntPtr.Zero); }
    // La fenêtre se dessine elle-même. Rien n’est lu à l’écran, donc rien d’autre qu’elle ne peut apparaître.
    public static int[] Taille(IntPtr h,int pid) {
        uint id; Cadre r; GetWindowThreadProcessId(h,out id);
        if (id!=pid || !GetClientRect(h,out r) || r.x2<1 || r.y2<1) throw new Exception("Fenêtre illisible.");
        return new[]{r.x2,r.y2};
    }
    // 1 : la zone cliente seule. 2 : avec le contenu composé par la carte graphique.
    public static bool Dessiner(IntPtr h,int pid,IntPtr dessin) { Taille(h,pid); return PrintWindow(h,dessin,1u|2u); }
}
'@

function Etape([string]$nom) { [Console]::Out.WriteLine("CONTROLE $nom") }

function Attendre([scriptblock]$Test, [int]$Secondes, [string]$Motif) {
    $temps = [Diagnostics.Stopwatch]::StartNew()
    do {
        if ($jeu.HasExited) { throw "Ricochet s’est fermé." }
        $lu = & $Test
        if ($lu) { return $lu }
        Start-Sleep -Milliseconds 120
    } while ($temps.Elapsed.TotalSeconds -lt $Secondes)
    throw $Motif
}

function Fenetre([string]$classe) { return [Lecteur]::Fenetre($jeu.Id, $classe) }
function Ouvrir-Attendue([string]$classe) {
    return Attendre { $h = Fenetre $classe; if ($h -ne [IntPtr]::Zero) { $h } } 50 "Fenêtre absente : $classe"
}

function Appuyer([IntPtr]$h, [int]$vk) {
    if ([Lecteur]::Devant($h)) { [Lecteur]::Touche($vk); return }
    $script:modes['messages'] = $true
    $cibles = @([Lecteur]::Navigateur($h))
    if (-not $cibles.Count) { $cibles = @($h) }
    [Lecteur]::Poster($cibles[-1], $vk)
}

function Chercher([string]$mot) {
    $h = Ouvrir-Attendue 'Ricochet.Galerie'
    if ([Lecteur]::Devant($h)) {
        [Lecteur]::Combinaison(0x11, 0x46)
        Start-Sleep -Milliseconds 400
        [Lecteur]::Ecrire($mot)
    } else {
        $script:modes['messages'] = $true
        [Lecteur]::Poster($h, 0x1b); [Lecteur]::Poster($h, 0x1b)
        [Lecteur]::PosterTexte($h, $mot)
    }
    Start-Sleep -Milliseconds 900
    return $h
}

function Valider-Recherche([IntPtr]$h) {
    if ([Lecteur]::Devant($h)) { [Lecteur]::Touche(0x0d) } else { [Lecteur]::Poster($h, 0x0d) }
}

function Lire-Page([IntPtr]$h, [string]$motif, [switch]$Bouton) {
    # « Reprendre » et « Quitter » sont aussi écrits dans la liste des commandes.
    $condition = if ($Bouton) {
        [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::ControlTypeProperty,
                                                    [Windows.Automation.ControlType]::Button)
    } else { [Windows.Automation.Condition]::TrueCondition }
    try {
        $vue = [Windows.Automation.AutomationElement]::FromHandle($h)
        foreach ($e in $vue.FindAll([Windows.Automation.TreeScope]::Descendants, $condition)) {
            if (-not $e.Current.IsOffscreen -and $e.Current.Name -cmatch $motif) { return $e }
        }
    } catch [Windows.Automation.ElementNotAvailableException] { }
    return $null
}
function Element([IntPtr]$h, [string]$motif, [int]$secondes = 45, [switch]$Bouton) {
    return Attendre { Lire-Page $h $motif -Bouton:$Bouton } $secondes "Texte absent de la page : $motif"
}
function Score([IntPtr]$h) {
    $e = Lire-Page $h '^\d{1,5}$'
    if ($null -eq $e) { return -1 }
    return [int]$e.Current.Name
}
function Actionner($bouton) { $bouton.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke() }

function Reprendre-SiPause([IntPtr]$h) {
    $b = Lire-Page $h '^(Reprendre|Resume)$' -Bouton
    if ($null -ne $b) { Actionner $b; Start-Sleep -Milliseconds 400 }
}

function Photographier([IntPtr]$h, [string]$nom) {
    $grande = $null; $dessin = $null; $petite = $null
    $flux = [IO.MemoryStream]::new()
    try {
        $z = [Lecteur]::Taille($h, $jeu.Id)
        $grande = [Drawing.Bitmap]::new($z[0], $z[1])
        $dessin = [Drawing.Graphics]::FromImage($grande)
        $toile = $dessin.GetHdc()
        try { $faite = [Lecteur]::Dessiner($h, $jeu.Id, $toile) } finally { $dessin.ReleaseHdc($toile) }
        if (-not $faite) { throw 'Vue refusée.' }
        $petite = [Drawing.Bitmap]::new($grande, [Drawing.Size]::new(400, [int](400 * $z[1] / $z[0])))
        $petite.Save($flux, [Drawing.Imaging.ImageFormat]::Jpeg)
        $script:vues[$nom] = [Convert]::ToBase64String($flux.ToArray())
    } catch {
        # Une vue refusée par Windows ne change aucun résultat. Le bilan le dit.
        $script:vues[$nom] = 'vue-refusee'
    } finally { foreach ($objet in $dessin, $grande, $petite, $flux) { if ($objet) { $objet.Dispose() } } }
}

function Deposer([string]$nom) {
    # Une édition complète arrive sur le disque, fichier par fichier, sans toucher à l’autre.
    $edition = $attendu.editions.$nom
    $cle = $edition.empreinte
    if ($cle -cnotmatch '^[0-9a-f]{64}$') { throw 'Édition inconnue.' }
    $debut = "$nom/$cle"
    $zip = [IO.Compression.ZipFile]::OpenRead((Join-Path $Dossier 'Ricochet-essai-ajout.zip'))
    $poses = 0
    try {
        foreach ($entree in $zip.Entries) {
            $fiche = $attendu.fichiers.PSObject.Properties[$entree.FullName]
            if ($null -eq $fiche -or $entree.FullName -cnotmatch '^(depart|ajout)/[0-9a-f]{64}(\.json|/[A-Za-z0-9][A-Za-z0-9/._-]*)$' -or
                $entree.FullName.Contains('..')) { throw "Entrée inconnue dans l’archive." }
            if (-not $entree.FullName.StartsWith($debut, [StringComparison]::Ordinal)) { continue }
            $cible = if ($entree.FullName -ceq "$debut.json") { Join-Path $manifestes "$cle.json" }
                     else { Join-Path $versions ($entree.FullName.Substring($nom.Length + 1).Replace('/', '\')) }
            [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($cible))
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entree, $cible, $false)
            if ((Get-FileHash -LiteralPath $cible -Algorithm SHA256).Hash -ne $fiche.Value.sha256) { throw 'Fichier déposé différent.' }
            $poses++
        }
    } finally { $zip.Dispose() }
    if ($poses -ne $edition.fichiers + 1) { throw 'Édition incomplète.' }
    $programme = Join-Path $versions "$cle\Ricochet.exe"
    $verification = Start-Process -FilePath $programme -ArgumentList '--verifier' -WorkingDirectory (Split-Path $programme) -PassThru -Wait
    try { if ($verification.ExitCode -ne 0) { throw "Ricochet refuse cette édition, code $($verification.ExitCode)." } }
    finally { $verification.Dispose() }
    return $programme
}

function Activer([string]$programme) {
    # Comme l’installation : écrire un raccourci à côté, puis remplacer l’ancien d’un seul geste.
    $neuf = Join-Path $programmes 'Ricochet-suivant.lnk'
    $raccourci = (New-Object -ComObject WScript.Shell).CreateShortcut($neuf)
    $raccourci.TargetPath = $programme
    $raccourci.WorkingDirectory = Split-Path $programme
    $raccourci.Save()
    [IO.File]::Move($neuf, $lien, $true)
}

function Temoin {
    $jeu.Refresh()
    if ($jeu.HasExited -or $jeu.Id -ne $pidDepart -or $jeu.StartTime.ToUniversalTime().Ticks -ne $naissance -or
        @(Get-Process -Name Ricochet).Count -ne 1) { throw 'Le processus a changé.' }
}

Etape 'IDENTITE'
$null = Confirmer-Machine
Etape 'PROFIL_NEUF'
$local = [Environment]::GetFolderPath('LocalApplicationData')
$programmes = [Environment]::GetFolderPath('Programs')
$profil = Join-Path $local 'RicochetPublic'
$versions = Join-Path $profil 'Versions'
$manifestes = Join-Path $profil 'Distribution\Manifestes'
$lien = Join-Path $programmes 'Ricochet.lnk'
foreach ($chemin in $profil, $lien, (Join-Path $local 'Ricochet'), (Join-Path $local 'Programs\RicochetPublic')) {
    if (Test-Path -LiteralPath $chemin) { throw 'Le profil a déjà servi.' }
}
if (Get-Process -Name Ricochet -ErrorAction SilentlyContinue) { throw 'Ricochet est déjà ouvert.' }
Refuser-Lien $local
Refuser-Lien $programmes
Etape 'EMPREINTES'
foreach ($paire in @(@('Ricochet-essai-ajout.zip', $Archive), @('recu.json', $Recu))) {
    $source = Join-Path $Dossier $paire[0]
    Refuser-Lien $source
    if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $paire[1]) { throw 'Fichier reçu différent.' }
}
$attendu = Get-Content -LiteralPath (Join-Path $Dossier 'recu.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if ($attendu.archive -cne $Archive) { throw 'Le reçu décrit une autre archive.' }
Etape 'WEBVIEW2'
$cleVue = 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}'
$moteurPages = (Get-ItemProperty -LiteralPath $cleVue).pv
if ($moteurPages -notmatch '^\d+(\.\d+){3}$' -or $moteurPages -eq '0.0.0.0') { throw 'WebView2 absent.' }
Etape 'PREMIERE_EDITION'
[Lecteur]::Preparer()
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$premier = Deposer 'depart'
Activer $premier
if (Test-Path -LiteralPath (Join-Path $versions $attendu.editions.ajout.empreinte)) { throw 'La seconde édition est déjà là.' }
$modes = @{}
$vues = [ordered]@{}
Etape 'OUVERTURE'
$depart = [Diagnostics.ProcessStartInfo]::new($premier)
$depart.WorkingDirectory = Split-Path $premier
$depart.UseShellExecute = $false
# Rend le texte des pages lisible par les outils d’accessibilité. Ne change ni le jeu ni la galerie.
$depart.Environment['WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS'] = '--force-renderer-accessibility'
$jeu = [Diagnostics.Process]::Start($depart)
try {
    $pidDepart = $jeu.Id
    $naissance = $jeu.StartTime.ToUniversalTime().Ticks
    $galerie = Ouvrir-Attendue 'Ricochet.Galerie'
    $null = Attendre { [Lecteur]::Edition($galerie) -eq 51 } 30 "La première édition n’est pas suivie."
    Start-Sleep -Seconds 2
    Photographier $galerie 'galerie-avant'

    Etape 'CARTE_ABSENTE'
    Valider-Recherche (Chercher 'perles')
    Start-Sleep -Seconds 4
    if ((Fenetre 'Ricochet.PageLocale') -ne [IntPtr]::Zero) { throw "Le second jeu s’ouvre avant son ajout." }

    Etape 'PREMIER_JEU'
    # La même recherche ouvre le jeu présent. L’absence précédente n’est donc pas une panne de la recherche.
    Valider-Recherche (Chercher 'braise')
    $page = Ouvrir-Attendue 'Ricochet.PageLocale'
    $null = Element $page '^Col de braise$'
    $null = Element $page '^(Échap|Esc) · Menu$' -Bouton
    Reprendre-SiPause $page
    Appuyer $page 0x20
    $metres = Attendre { $s = Score $page; if ($s -gt 5) { $s } } 20 'La voiture ne part pas.'

    Etape 'AJOUT_PENDANT_LA_PARTIE'
    $second = Deposer 'ajout'
    Activer $second
    if (-not [Lecteur]::Prevenir($galerie)) { throw "La galerie n’a pas reçu le message." }
    Start-Sleep -Seconds 2
    Temoin
    # La course dure moins d’une minute. Son arrivée ouvre le bilan, qui cache le compteur.
    $pendant = Score $page
    if ($pendant -lt $metres -and $null -ne (Lire-Page $page '^(Quitter|Quit)$' -Bouton)) { $pendant = 1000 }
    if ([Lecteur]::Edition($galerie) -ne 51 -or (Fenetre 'Ricochet.PageLocale') -ne $page -or $pendant -lt $metres) {
        throw "L’ajout a dérangé la partie."
    }
    Photographier $page 'partie-pendant-ajout'

    Etape 'RETOUR_A_LA_GALERIE'
    if ($null -eq (Lire-Page $page '^(Reprendre|Resume|Recommencer|Restart|Rejouer)$' -Bouton)) { Appuyer $page 0x1b }
    Actionner (Element $page '^(Quitter|Quit)$' -Bouton)
    $null = Attendre { (Fenetre 'Ricochet.PageLocale') -eq [IntPtr]::Zero } 20 'La partie ne se ferme pas.'
    $null = Attendre { [Lecteur]::Edition($galerie) -eq 52 } 30 "La galerie n’a pas pris la seconde édition."
    Temoin

    Etape 'CARTE_PRESENTE'
    $null = Chercher 'perles'
    Photographier $galerie 'carte-ajoutee'
    Valider-Recherche $galerie
    $page = Ouvrir-Attendue 'Ricochet.PageLocale'
    $null = Element $page '^Perles jumelles$'
    $null = Element $page '^(Échap|Esc) · Menu$' -Bouton

    Etape 'ACTION'
    # Sans geste, rien ne bouge. Un seul appui sur Espace amène Corail sur la première perle.
    $gagne = $false
    foreach ($essai in 1..3) {
        Reprendre-SiPause $page
        Appuyer $page 0x52
        Start-Sleep -Milliseconds 1500
        if ((Score $page) -ne 0) { continue }
        Appuyer $page 0x20
        try { $null = Attendre { (Score $page) -eq 1 } 9 'perle manquée'; $gagne = $true } catch { continue }
        # Préparer la deuxième perle, puis arrêter le temps avant qu’elle arrive.
        Appuyer $page 0x20
        Appuyer $page 0x1b
        $null = Element $page '^(Reprendre|Resume)$' 10 -Bouton
        Start-Sleep -Seconds 5
        break
    }
    if (-not $gagne) { throw "Le geste n’a pas rapporté de perle." }
    Photographier $page 'pause-du-jeu-ajoute'

    Etape 'REPRISE'
    Actionner (Element $page '^(Reprendre|Resume)$' -Bouton)
    # La deuxième perle arrive en deux secondes. Après cinq secondes de pause, le compteur doit encore dire 1.
    $retour = Attendre { $s = Score $page; if ($s -ge 0) { $s + 1 } } 10 'Le compteur ne revient pas.'
    if ($retour -ne 2) { throw 'Le jeu a continué pendant la pause.' }
    $null = Attendre { (Score $page) -eq 2 } 12 'La partie ne reprend pas où elle était.'
    Photographier $page 'jeu-ajoute-repris'
    Appuyer $page 0x1b
    Actionner (Element $page '^(Quitter|Quit)$' -Bouton)
    $null = Attendre { (Fenetre 'Ricochet.PageLocale') -eq [IntPtr]::Zero } 20 'Le jeu ajouté ne se ferme pas.'
    Temoin
    if ([Lecteur]::Edition($galerie) -ne 52) { throw 'La galerie a perdu la seconde édition.' }

    Etape 'MOTEUR'
    $enCours = (Get-FileHash -LiteralPath $jeu.MainModule.FileName -Algorithm SHA256).Hash.ToLowerInvariant()
    $moteurs = foreach ($nom in 'depart', 'ajout') {
        (Get-Content -LiteralPath (Join-Path $versions "$($attendu.editions.$nom.empreinte)\version.json") -Raw | ConvertFrom-Json).moteur
    }
    if ($jeu.MainModule.FileName -ne $premier -or $enCours -cne $attendu.application -or
        $moteurs[0] -cne $moteurs[1] -or $moteurs[0] -cne $enCours) { throw 'Le moteur a changé.' }

    Etape 'FERMETURE'
    if (-not [Lecteur]::Fermer($galerie) -or -not $jeu.WaitForExit(20000) -or $jeu.ExitCode -ne 0) { throw 'Fermeture non confirmée.' }
} finally {
    if (-not $jeu.HasExited) { $jeu.Kill(); $null = $jeu.WaitForExit(10000) }
    $jeu.Dispose()
}

[ordered]@{
    standard = $true; profilNeuf = $true; carteAbsente = $true; partieAvantAjout = ($metres -gt 5)
    ajoutPendantPartie = $true; partieIntacte = $true; cartePresente = $true; jeuAjouteOuvert = $true
    actionSuivie = $true; pauseFigee = $true; repriseSuivie = $true; memeProcessus = $true
    moteurInchange = $true; fermeture = $true
    application = $enCours; numeros = @(51, 52)
    processus = $pidDepart; creation = [DateTime]::new($naissance, 'Utc').ToString('o')
    windows = [Environment]::OSVersion.Version.ToString(); webview2 = $moteurPages
    touches = $(if ($modes.Count) { 'messages de fenêtre pour au moins un appui' } else { 'clavier de Windows' })
    vues = $vues
} | ConvertTo-Json -Compress
