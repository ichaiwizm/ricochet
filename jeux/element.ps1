# Place d'un bouton ou d'un texte d'une fenêtre, lue par l'accessibilité de Windows comme un lecteur d'écran.
param([long]$Fenetre, [string]$Motif, [int]$Delai = 60, [string]$Voulu = 'Button')
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
try { $racine = [Windows.Automation.AutomationElement]::FromHandle([IntPtr]$Fenetre) } catch { 'VU fenêtre disparue'; exit 1 }
$fin = [DateTime]::UtcNow.AddSeconds($Delai); $vus = @()
do {
    $vus = @()
    try {
        foreach ($e in $racine.FindAll([Windows.Automation.TreeScope]::Descendants, [Windows.Automation.Condition]::TrueCondition)) {
            $nom = $e.Current.Name; $genre = $e.Current.ControlType.ProgrammaticName -replace '^ControlType\.', ''
            if (-not $nom) { continue }
            $vus += "$genre=$nom"
            if (($genre -eq $Voulu -or $Voulu -eq 'Tout' -or ($Voulu -eq 'Button' -and $genre -in 'Hyperlink', 'MenuItem', 'ListItem')) -and $nom.Trim() -match $Motif) {
                $r = $e.Current.BoundingRectangle
                if (-not $r.IsEmpty -and $r.Width -gt 1) { "TROUVE $([int]($r.X + $r.Width / 2)) $([int]($r.Y + $r.Height / 2))"; exit 0 }
            }
        }
    } catch { $vus += "erreur=$($_.Exception.Message)" }
    Start-Sleep -Milliseconds 400
} while ([DateTime]::UtcNow -lt $fin)
$vus | Select-Object -Unique -First 40 | ForEach-Object { "VU $_" }
exit 1
