"""Les gestes sont dans gestes.json, commun à la répétition des pages et au vrai Windows."""
import json
from pathlib import Path
GESTES = json.loads(Path(__file__).with_name('gestes.json').read_text('utf-8'))
