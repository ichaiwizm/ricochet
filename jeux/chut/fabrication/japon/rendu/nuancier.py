"""Paramètres d'une illustration, communs au catalogue, à l'atelier et à Metal."""
import re

# Les champs facultatifs suivent toujours les triplets communs.
# Ne pas dépendre de l'ordre des clés du JSON.
COULEURS = ('encre', 'papier', 'ombre', 'lumiere', 'horizon', 'zenith')
REGLAGES = {
    'dessin': (1.3, 1., 1.5),  # force du trait, douceur des transitions, grain
    'matiere': (1.5, 1., 1.5),  # reflet, lumière de bord, hachures
    'air': (1., 1., 3600.),  # densité de brume, nuit minimale, période jour/nuit en s
}
CHAMPS = (*COULEURS, *REGLAGES)
OPTIONS = {
    'bassin': (1., 1., 1.),  # miroir à z=0, brume basse, intensité des foyers
    'lointain': (1., 1., 1.),  # mer à pied, profondeur en vue haute, chaleur du voile
}
DEBUT_BASSIN = 3 * len(CHAMPS)
# Ce qu'un lieu demande en plus dans sa fiche, trois nombres de 0 à 1 par effet. Sans demande, le calcul
# disparaît à la compilation. Même ordre dans moteur/EffetsMonde.hpp, metal.py le vérifie.
EFFETS = (
    'pieds',     # ombre du soleil tout contre, contact serré, creux sous les avancées
    'fenetres',  # force de la lampe au travers des vitres, croisillons, lumière qui contourne les formes
    'eau',       # matière de l'eau selon son épaisseur, fond réfracté, éclats du soleil
    'ecume',     # ourlet contre la pierre, second ourlet, crêtes
    'reflet',    # formes retournées au niveau de l'eau, brisure par la houle, ciel dans l'eau
    'trait',     # force selon l'angle, arêtes usées, couleur prise à la matière
    'tons',      # bascule franche, largeur du demi-ton, bord d'ombre chaud
)
DEBUT_EFFETS = 45


def utilise_miroir(palette):
    return bool(palette and len(palette) > DEBUT_BASSIN and palette[DEBUT_BASSIN] > 0)


def preparer(palette):
    """Traduire la fiche en triplets RGB et réglages en conservant la précision."""
    if not isinstance(palette, dict) or set(palette) - set(OPTIONS) != set(CHAMPS):
        raise ValueError(f'La palette doit contenir {", ".join(CHAMPS)}')
    valeurs = []
    for nom in COULEURS:
        code = palette[nom]
        if not isinstance(code, str) or not re.fullmatch(r'[0-9a-fA-F]{6}', code):
            raise ValueError(f'Couleur invalide pour {nom}')
        valeurs.extend(x / 255. for x in bytes.fromhex(code))
    for nom, maxi in (*REGLAGES.items(), *OPTIONS.items()):
        if nom not in palette:
            continue
        # Les emplacements de chaque option sont fixes, même en son absence.
        if nom in OPTIONS:
            debut = 3 * (len(CHAMPS) + tuple(OPTIONS).index(nom))
            valeurs.extend([0.] * (debut - len(valeurs)))
        v = palette[nom]
        if not (isinstance(v, list) and len(v) == 3 and
                all(type(x) in (float, int) and 0 <= x <= m for x, m in zip(v, maxi))):
            raise ValueError(f'Réglage invalide pour {nom}')
        valeurs.extend(v)
    return valeurs


def preparer_effets(effets):
    """Relire les effets demandés par un lieu. Un nom inconnu est une erreur, jamais un oubli silencieux."""
    if not isinstance(effets, dict) or not effets or set(effets) - set(EFFETS):
        raise ValueError(f'effets attend un ou plusieurs de {", ".join(EFFETS)}')
    for nom, v in effets.items():
        if not (isinstance(v, list) and len(v) == 3 and all(type(x) in (float, int) and 0 <= x <= 1 for x in v) and any(v)):
            raise ValueError(f'effet {nom}, trois nombres de 0 à 1 attendus')
    return effets


def constantes_effets(effets=None, niveau=0., metal=False):
    """Un triplet par effet, puis le niveau de l'eau en mètres. Zéro quand le lieu ne demande rien."""
    code = []
    for i, nom in enumerate(EFFETS):
        c = 'JPEffet' + nom.capitalize()
        if metal:
            code += [f'constant float3 {c}Choisi [[function_constant({DEBUT_EFFETS+i})]];',
                     f'constant float3 {c}=is_function_constant_defined({c}Choisi) ? {c}Choisi : float3(0.);']
        else:
            code.append(f'const vec3 {c}=vec3({",".join(str(float(x)) for x in (effets or {}).get(nom, (0, 0, 0)))});')
    if metal:
        code += [f'constant float JPNiveauChoisi [[function_constant({DEBUT_EFFETS+len(EFFETS)})]];',
                 'constant float JPNiveau=is_function_constant_defined(JPNiveauChoisi) ? JPNiveauChoisi : 0.;']
    else:
        code.append(f'const float JPNiveau={float(niveau if effets else 0.)};')
    return '\n'.join(code)+'\n'


def constantes(valeurs=None, metal=False):
    """La palette ne change que lors du chargement d'un style."""
    code = []
    if metal:
        code += ['constant float3 JPSun [[function_constant(33)]];']
    for i, nom in enumerate((*CHAMPS, *OPTIONS)):
        nom = 'JP' + nom.capitalize()
        if metal:
            code += [f'constant float3 {nom}Choisi [[function_constant({34+i})]];',
                     f'constant float3 {nom}=is_function_constant_defined({nom}Choisi) ? {nom}Choisi : float3(0.);']
        else:
            v = valeurs[3*i:3*i+3] if valeurs and 3*i < len(valeurs) else (0., 0., 0.)
            code.append(f'const vec3 {nom}=vec3({",".join(str(float(x)) for x in v)});')
    if metal:
        code.append('constant bool JPStyle=is_function_constant_defined(JPEncreChoisi);')
    else:
        code.append('const bool JPStyle=' + ('true;' if valeurs else 'false;'))
    return '\n'.join(code)+'\n'
