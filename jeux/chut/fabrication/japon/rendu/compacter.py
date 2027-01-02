"""Enveloppe zlib indépendante des données que lit Metal."""
import sys
sys.dont_write_bytecode=True
import zlib,struct,os
from pathlib import Path
from monde import Monde
from tempfile import NamedTemporaryFile

def compacter(source,cible):
    m=Monde(source).controler()
    cible=Path(cible)
    cible.parent.mkdir(parents=True,exist_ok=True)
    with NamedTemporaryFile(dir=cible.parent,delete=False) as f:
        f.write(struct.pack('<8sQ',b'JPZLIB1',len(m.memoire)))
        c=zlib.compressobj(3)
        for k in range(0,len(m.memoire),1<<20):
            f.write(c.compress(m.memoire[k:k+(1<<20)]))
        f.write(c.flush())
        taille=f.tell()
        f.seek(16)
        d=zlib.decompressobj()
        pos=0
        while bloc:=f.read(1<<18):
            brut=d.decompress(bloc)
            if brut!=m.memoire[pos:pos+len(brut)].tobytes():
                raise ValueError('Le monde décompressé diffère du fichier de départ')
            pos+=len(brut)
        if not d.eof or pos!=len(m.memoire): raise ValueError('Flux tronqué')
    os.replace(f.name,cible)
    print(f'{cible} — {taille:,} octets, identique après décompression')

if __name__=='__main__': compacter(*sys.argv[1:])
