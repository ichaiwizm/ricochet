import {
  prendre,
  api,
  t,
  bouton,
  carte,
  construire,
  informer,
  jouer,
  chargerListe,
} from './commun.mjs'

const nomCle = 'ricochet.cle.v1'
const valide = (s) => typeof s === 'string' && /^[A-Za-z0-9_-]{43}$/.test(s)
const lireCle = () => localStorage.getItem(nomCle)
function compte() {
  try {
    const avant = lireCle()
    if (valide(avant)) return avant
    const valeur = btoa(String.fromCharCode(...crypto.getRandomValues(new Uint8Array(32))))
      .replaceAll('+', '-')
      .replaceAll('/', '_')
      .replaceAll('=', '')
    localStorage.setItem(nomCle, valeur)
    if (lireCle() === valeur) return valeur
  } catch {}
  throw Error(
    t(
      'Autorise le stockage de ce site pour garder ton compte.',
      'Allow storage for this site to keep your account.',
    ),
  )
}
prendre('#sauver').onclick = () => {
  try {
    const blob = URL.createObjectURL(new Blob([compte()], { type: 'text/plain' }))
    const a = construire('a')
    a.href = blob
    a.download = 'ricochet-cle-privee.txt'
    a.click()
    setTimeout(() => URL.revokeObjectURL(blob), 10000)
    informer(
      t(
        'Garde ce fichier pour toi. Il donne accès à ton compte.',
        'Keep this file private. It grants access to your account.',
      ),
    )
  } catch (e) {
    informer(e.message)
  }
}
prendre('#restaurer').onclick = () => prendre('#cle').click()
prendre('#cle').onchange = async (e) => {
  const f = e.target.files[0]
  if (!f) return
  e.target.value = ''
  try {
    const k = f.size <= 64 ? (await f.text()).trim() : ''
    if (!valide(k)) throw Error(t('Cette clé ne convient pas.', 'Invalid key.'))
    if (
      valide(lireCle()) &&
      k !== lireCle() &&
      !confirm(
        t(
          'La clé actuelle sera remplacée. As-tu gardé une copie ?',
          'The current key will be replaced. Did you save a copy?',
        ),
      )
    )
      return
    localStorage.setItem(nomCle, k)
    await selectionner(true)
  } catch (e) {
    informer(e.message)
  }
}

let personnel = false,
  cible = null,
  relance = 0,
  temporisateur
const envoi = prendre('#envoi'),
  creation = prendre('#creation'),
  fichier = prendre('#fichier')
const options = prendre('#profil'),
  signaler = prendre('#signaler'),
  alerte = prendre('#alerte')
let invitation = location.hash === '#publier'
function ouvrir() {
  if (prendre('#proposer').disabled) {
    informer(prendre('#interruption').textContent)
    return
  }
  prendre('#erreur-envoi').textContent = ''
  prendre('#droits').checked = false
  creation.showModal()
}
prendre('#proposer').onclick = ouvrir
async function liste(avant) {
  const page = await api(
    (personnel ? 'envois' : 'catalogue') + (avant ? '?avant=' + avant : ''),
    personnel ? compte() : null,
  )
  // Une adresse ne peut nommer qu’une édition déjà acceptée. Même une
  // référence connue repasse le contrôle de visibilité du catalogue.
  if (!personnel) {
    const reference = location.hash.match(/^#jeu-([a-f0-9]{32})$/)?.[1]
    if (reference) {
      if (!avant) {
        let fiche = page.elements.find((jeu) => jeu.ticket === reference)
        if (!fiche) {
          try {
            fiche = await api('catalogue/' + reference)
          } catch {
            informer(t('Ce jeu n’est plus disponible.', 'This game is unavailable.'))
          }
        }
        if (fiche)
          page.elements = [fiche, ...page.elements.filter((jeu) => jeu.ticket !== reference)]
      } else page.elements = page.elements.filter((jeu) => jeu.ticket !== reference)
    }
  }
  return page
}
const collection = chargerListe(
  liste,
  (jeu) => {
    const { bloc, actions } = carte(jeu, personnel)
    if (!personnel || jeu.etat === 'visible')
      actions.append(bouton(t('Jouer', 'Play'), () => jouer(jeu), 'positif'))
    if (!personnel) {
      actions.append(
        bouton(
          t('Signaler', 'Report'),
          () => {
            cible = jeu.ticket
            alerte.reset()
            prendre('#nom-alerte').textContent = jeu.titre
            prendre('#erreur-alerte').textContent = ''
            signaler.showModal()
          },
          'secondaire',
        ),
      )
    } else if (jeu.etat === 'visible') {
      actions.append(
        bouton(t('Mettre à jour', 'Update'), () => {
          ouvrir()
          prendre('#description').value = jeu.description
        }),
      )
      if (jeu.reprise)
        actions.append(
          bouton(
            t('Reprendre la version précédente', 'Restore the previous version'),
            async () => {
              if (
                !confirm(
                  t('Remettre la version précédente en ligne ?', 'Restore the previous version?'),
                )
              )
                return
              await api('envois/' + jeu.ticket + '/reprendre', compte(), {})
              await collection.afficher()
            },
            'secondaire',
          ),
        )
    } else if (['doute', 'refuse'].includes(jeu.etat)) {
      actions.append(bouton(t('Corriger et renvoyer', 'Edit and resubmit'), ouvrir))
    }
    if (personnel && ['visible', 'masque', 'attente', 'doute'].includes(jeu.etat)) {
      const temporaire = ['attente', 'doute'].includes(jeu.etat)
      actions.append(
        bouton(
          temporaire
            ? t('Annuler cet envoi', 'Cancel submission')
            : t('Retirer mon jeu', 'Remove my game'),
          async () => {
            const question = temporaire
              ? t(
                  'Annuler cet envoi avant sa publication ?',
                  'Cancel this submission before publication?',
                )
              : t(
                  'Retirer ce jeu et ses versions de Découvrir ? Les copies téléchargées restent disponibles. Un nouvel envoi nécessitera un autre identifiant.',
                  'Remove this game and its versions from Discover? Downloaded copies remain available. A new submission will need a different game ID.',
                )
            if (!confirm(question)) return
            await api('envois/' + jeu.ticket + '/retirer', compte(), {})
            await collection.afficher()
            informer(
              temporaire
                ? t('Envoi annulé.', 'Submission cancelled.')
                : t(
                    'Ton jeu a été retiré de Découvrir.',
                    'Your game has been removed from Discover.',
                  ),
            )
          },
          'danger',
        ),
      )
    }
    if (personnel && jeu.etat === 'attente') bloc.dataset.attente = 'oui'
    return bloc
  },
  () => {
    const vide = construire('div', null, 'vide')
    vide.append(
      construire(
        'h2',
        personnel
          ? t('Ton premier jeu', 'Your first game')
          : t('La première place est libre', 'Be the first to share a game'),
      ),
    )
    vide.append(
      construire(
        'p',
        t(
          'Une course sur les toits, un labyrinthe ou un défi à un seul bouton ? Décris ton idée à un agent et demande un fichier .ricochet au format 2.',
          'A rooftop race, a maze or a one-button challenge? Describe your idea to an agent and ask for a format 2 .ricochet file.',
        ),
      ),
    )
    const lien = construire('a', t('Commencer par une idée', 'Start with an idea'))
    lien.href =
      'https://ichaiwizm.github.io/ricochet/?lang=' + document.documentElement.lang + '#creation'
    vide.append(lien)
    return vide
  },
  (plus, resultat) => {
    prendre('#proposer').disabled = resultat.ouvert !== true
    prendre('#interruption').hidden = resultat.ouvert === true
    if (invitation && resultat.ouvert) {
      invitation = false
      ouvrir()
    }
    clearTimeout(temporisateur)
    if (!plus && personnel && prendre('[data-attente]') && relance < 16) {
      temporisateur = setTimeout(
        () => {
          if (
            document.visibilityState === 'visible' &&
            !document.querySelector('dialog[open]') &&
            personnel
          ) {
            relance++
            collection.afficher()
          }
        },
        relance < 3 ? 6000 : 16000,
      )
    }
  },
)
function selectionner(valeur) {
  clearTimeout(temporisateur)
  personnel = valeur
  relance = 0
  options.hidden = !valeur
  prendre('#miens').setAttribute('aria-pressed', String(valeur))
  prendre('#tous').setAttribute('aria-pressed', String(!valeur))
  return collection.afficher()
}
prendre('#tous').onclick = () => selectionner(false)
prendre('#miens').onclick = () => selectionner(true)
alerte.onsubmit = async (e) => {
  e.preventDefault()
  const b = alerte.querySelector('.retrait')
  b.disabled = true
  try {
    await api('jeux/' + cible + '/signaler', compte(), { raison: prendre('#raison').value })
    signaler.close()
    await collection.afficher()
    informer(t('Merci, ton signalement est enregistré.', 'Thank you. Your report was recorded.'))
  } catch (e) {
    prendre('#erreur-alerte').textContent = e.message
  } finally {
    b.disabled = false
  }
}

async function charger() {
  const f = fichier.files[0]
  if (!f || f.size > 262144)
    throw Error(
      t(
        'Choisis un fichier .ricochet de 256 Kio au plus.',
        'Choose a .ricochet file up to 256 KiB.',
      ),
    )
  let source, jeu
  try {
    source = new TextDecoder('utf-8', { fatal: true }).decode(await f.arrayBuffer())
    jeu = JSON.parse(source)
  } catch {
    throw Error(t('Le fichier doit contenir du JSON en UTF-8.', 'Use a UTF-8 JSON file.'))
  }
  if (!jeu || jeu.format !== 2)
    throw Error(
      t(
        'La publication accepte le format 2. Le format 3 reste local.',
        'Publishing supports format 2. Format 3 is local only.',
      ),
    )
  const compter = (s) =>
    Array.from(s.matchAll(/"(?:\\.|[^"\\])*"|:/g), (v) => +(v[0] === ':')).reduce(
      (a, b) => a + b,
      0,
    )
  if (compter(source) !== compter(JSON.stringify(jeu)))
    throw Error(t('Retire les champs en double.', 'Remove duplicate fields.'))
  return jeu
}

let reprise = null
envoi.addEventListener('input', () => {
  reprise = null
  prendre('#erreur-envoi').textContent = ''
})
fichier.onchange = async () => {
  const apercu = prendre('#apercu')
  apercu.textContent = ''
  try {
    const jeu = await charger()
    apercu.textContent = [jeu.titre, jeu.auteur, jeu.version].join(' · ')
  } catch (e) {
    prendre('#erreur-envoi').textContent = e.message
  }
}
envoi.onsubmit = async (e) => {
  e.preventDefault()
  const b = prendre('#soumettre')
  b.disabled = true
  try {
    const jeu = await charger()
    const donnees = {
      jeu,
      description: prendre('#description').value.trim(),
      droits: prendre('#droits').checked,
    }
    if (!donnees.droits)
      throw Error(
        t('Confirme les droits sur tes ressources.', 'Confirm that you can share your assets.'),
      )
    reprise ??= crypto.randomUUID().replaceAll('-', '')
    await api('envois', compte(), donnees, reprise)
    reprise = null
    creation.close()
    await selectionner(true)
  } catch (e) {
    prendre('#erreur-envoi').textContent = e.message
  } finally {
    b.disabled = false
  }
}

selectionner(false)
