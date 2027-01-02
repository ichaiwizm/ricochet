# Installe Ricochet comme un joueur, puis joue les activités demandées. Python de la machine, aucun ajout.
param([string]$Installateur, [string]$Images, [string]$Application, [string]$Commandes, [string[]]$Activites)
$ErrorActionPreference = 'Stop'
$depart = Get-Date
$p = Start-Process -FilePath $Installateur -ArgumentList '/S' -PassThru
if (-not $p.WaitForExit(600000)) { $p.Kill(); throw 'Installation trop longue' }
if ($p.ExitCode) { throw "Installation refusée, code $($p.ExitCode)" }
$exe = Join-Path $env:LOCALAPPDATA 'Programs\RicochetPublic\Application\Ricochet.exe'
$somme = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
if ($somme -ne $Application) { throw "Ricochet.exe installé différent : $somme" }
python -B (Join-Path $PSScriptRoot 'commandes.py') $exe $Commandes
if ($LASTEXITCODE -and $env:REPETITION -ne '1') { exit 1 }
"Installé en $([int]((Get-Date) - $depart).TotalSeconds) s."
"Écran : $((Get-CimInstance Win32_VideoController | ForEach-Object { "$($_.Name) $($_.CurrentHorizontalResolution)x$($_.CurrentVerticalResolution)" }) -join ', ')"
# La fenêtre noire de la machine ne doit pas couvrir le jeu.
$shell = New-Object -ComObject Shell.Application; $shell.MinimizeAll(); Start-Sleep 1
python -B (Join-Path $PSScriptRoot 'jouer.py') $exe $Images @Activites
$code = $LASTEXITCODE
"Arrêts brutaux notés par Windows :"
$notes = @(Get-WinEvent -FilterHashtable @{ LogName = 'Application'; StartTime = $depart; Level = 2 } -ErrorAction SilentlyContinue |
    Where-Object { $_.ProviderName -in 'Application Error', 'Application Hang', 'Windows Error Reporting' -and $_.Message -match 'Ricochet|msedgewebview2' })
if ($notes.Count) {
    # Le programme et le code seulement, jamais le texte libre du journal.
    foreach ($n in $notes) {
        $programme = [regex]::Match($n.Message, '(?i)\b(Ricochet|msedgewebview2)\.exe\b').Value
        $code_arret = [regex]::Match($n.Message, '(?i)\b0x[0-9a-f]{8}\b').Value
        "$($n.ProviderName) $programme $code_arret"
    }
    $code = 1
} else { 'aucun' }
exit $code
