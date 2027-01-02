#!/usr/bin/env bash
# Refaire le rôdeur : fabriquer.sh [tout|cheveux|corps|tissu|clips|ranger].
set -euo pipefail; cd "$(dirname "$0")"; export OPENBLAS_NUM_THREADS=1; mkdir -p travail sorties; echo '*' > travail/.gitignore
b() { blender -b --python-exit-code 1 -P "$@" | grep -v '^$'; }
livrer() { python3 ranger.py; python3 controler.py travail/pret/rodeur.bin; python3 -c "import shutil,corps as c; c.SORTIE.mkdir(parents=True,exist_ok=True); [shutil.copy2(f'travail/pret/{n}',c.SORTIE/n) for n in ('rodeur.json','rodeur.bin')]"; echo LIVRÉ; }
case "${1:-tout}" in
  tout) python3 forme.py; python3 patron.py; b patron_grille.py; b vetement.py -- 90; python3 cheveux.py; b reduire.py; python3 bouger.py & w=$!; wait $w; livrer;;
  cheveux) python3 cheveux.py; b reduire.py; python3 bouger.py; livrer;;
  corps) python3 forme.py; python3 cheveux.py; b reduire.py; livrer;;
  tissu) python3 patron.py; b patron_grille.py; b vetement.py -- 90; b reduire.py; livrer;;
  clips) python3 bouger.py; livrer;;
  pieces) b reduire.py; livrer;;
  ranger) livrer;;
esac
