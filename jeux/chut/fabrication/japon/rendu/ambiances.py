"""Lumières et papier. Plusieurs mondes peuvent partager une ambiance."""
from pathlib import Path
from dataclasses import dataclass, replace
from nuancier import constantes, constantes_effets

ESSAI = None  # des effets à essayer dans l'afficheur, à la place de ceux de la fiche

@dataclass(frozen=True)
class Ambiance:
    numero: int
    soleil: tuple
    encre: tuple
    ombre: tuple
    papier: tuple
    meteo: str
    depart: tuple

def rgb(code):
    return tuple(x/255. for x in bytes.fromhex(code))

PLUIE = Ambiance(0,(-.52,-.65),(.2000,.13725,.22745),(.60392,.52549,.72157),
                 (.9647,.9333,.8863),'pluie',(-11.,-11.))
ILE = Ambiance(1,(-1.34,-.88),rgb('2E2A44'),rgb('8C8BC0'),rgb('F8EFE5'),'sec',(-7.,-8.))
SOIR = Ambiance(2,(-1.68,.78),rgb('2C2746'),rgb('7F82BE'),rgb('E3E0EE'),'neige',(-12.5,-15.))
COMETE = Ambiance(3,(-2.8,-.8),rgb('3A3566'),rgb('7C7FC9'),rgb('FCE9DA'),'cycle',(-12.,-10.))
AMBIANCES = (PLUIE, ILE, SOIR, COMETE)

def choisir(plan):
    # L’afficheur installé garde sa fiche hors du dépôt. Lors de la fabrication,
    # c’est le même catalogue que pour l’app, y compris pour un montage déplacé.
    from plans import promenades
    fiche = promenades().get(Path(plan.__file__).parent.name)
    if fiche is not None:
        air = {a.numero: a for a in AMBIANCES}[fiche['ambiance']]
        if 'soleil' in fiche:
            return replace(air, soleil=tuple(fiche['soleil']))
        return air
    # Les lots en préparation peuvent encore n’avoir qu’un plan.
    if hasattr(plan,'CYCLE'): return COMETE
    if hasattr(plan,'PHARE'): return ILE
    if hasattr(plan,'Z_RAIL'): return SOIR
    return PLUIE

def effets(plan):
    """Ce que le lieu demande en plus, ou ce qu'on essaie."""
    from plans import promenades
    return ESSAI or (promenades().get(Path(plan.__file__).parent.name, {}).get('effets') if plan else None) or {}

def couleurs(ambiance=None, plan=None):
    """Constantes de compilation, y compris les pentes des cartes d'ombre."""
    def vec(v): return 'vec3('+','.join(repr(float(x)) for x in v)+')'
    def teintes(a):
        return dict(JSoleil=(*a.soleil,1.),JEncre=a.encre,JLilas=a.ombre,JPapier=a.papier)
    if ambiance is not None:
        from plans import promenades
        fiche = promenades().get(Path(plan.__file__).parent.name, {}) if plan else {}
        return constantes(fiche.get('palette'))+constantes_effets(effets(plan), getattr(plan, 'Z_EAU', 0.))+f'const int JPClimat={ambiance.numero};\n'+''.join(
            f'const vec3 {k}={vec(v)};\n' for k,v in teintes(ambiance).items())
    sortie='''constant int JPVariante [[function_constant(31)]];
constant int JPClimat = is_function_constant_defined(JPVariante) ? JPVariante : 0;
'''
    sortie += constantes(metal=True) + constantes_effets(metal=True)
    for k in teintes(PLUIE):
        valeur = vec(teintes(PLUIE)[k])
        for a in reversed(AMBIANCES[1:]):
            valeur = f'(JPClimat=={a.numero} ? {vec(teintes(a)[k])} : {valeur})'
        if k == 'JSoleil':
            valeur = f'(is_function_constant_defined(JPSun) ? JPSun : {valeur})'
        sortie += f'#define {k} {valeur}\n'
    return sortie
