export const prendre = (s) => document.querySelector(s)
const anglais =
  Boolean(prendre('#langue')) &&
  (
    new URL(location.href).searchParams.get('lang') ||
    navigator.languages?.[0] ||
    navigator.language ||
    'fr'
  ).split('-')[0] !== 'fr'
export const t = (fr, en) => (anglais ? en : fr)
if (anglais) {
  document.documentElement.lang = 'en'
  document.title = 'Discover · Ricochet'
  for (const n of document.querySelectorAll('[data-en]')) n.textContent = n.dataset.en
  const langue = prendre('#langue')
  langue.textContent = 'Français'
  langue.href = '?lang=fr'
  langue.lang = 'fr'
  prendre('.onglets').setAttribute('aria-label', 'Collection')
  for (const a of document.querySelectorAll('a[href^="https://ichaiwizm.github.io/"]')) {
    const u = new URL(a.href)
    u.searchParams.set('lang', 'en')
    a.href = u.href
  }
}
for (const bouton of document.querySelectorAll('[data-fermer]')) {
  bouton.addEventListener('click', () => bouton.closest('dialog').close())
}
export const erreurReseau = t(
  'Connexion interrompue. Réessaie dans un instant.',
  'Connection interrupted. Try again shortly.',
)
export const informer = (texte) => {
  prendre('#etat').textContent = texte
}
export function construire(tag, texte, classe) {
  const n = document.createElement(tag)
  if (texte) n.textContent = texte
  if (classe) n.className = classe
  return n
}
export function bouton(texte, action, classe) {
  const b = construire('button', texte, classe)
  b.type = 'button'
  b.addEventListener('click', async () => {
    b.disabled = true
    try {
      await action()
    } catch (e) {
      informer(e.message)
    } finally {
      b.disabled = false
    }
  })
  return b
}
export async function api(route, cle = null, donnees = null, reprise = null) {
  if (!/^[a-z0-9/?&=]+$/.test(route)) throw Error(erreurReseau)
  const headers = { 'Accept-Language': t('fr', 'en') }
  if (cle) headers.Authorization = 'Bearer ' + cle
  if (reprise) headers['X-Ricochet-Reprise'] = reprise
  if (donnees !== null) headers['Content-Type'] = 'application/json'
  let reponse, corps
  try {
    reponse = await fetch('/api/' + route, {
      credentials: 'omit',
      cache: 'no-store',
      redirect: 'error',
      method: donnees === null ? 'GET' : 'POST',
      headers,
      body: donnees === null ? undefined : JSON.stringify(donnees),
      signal: AbortSignal.timeout(18000),
    })
    corps = await reponse.json()
  } catch {
    throw Error(erreurReseau)
  }
  if (!reponse.ok) throw Error(corps.erreur || erreurReseau)
  return corps
}

const libelle = {
  visible: t('En ligne', 'Published'),
  masque: t('Signalé · masqué', 'Reported · hidden'),
  doute: t('À examiner', 'On hold'),
  reserve: t('En attente', 'Waiting'),
  attente: t('En attente', 'Waiting'),
  refuse: t('Correction nécessaire', 'Changes needed'),
  archive: t('Archivé', 'Archived'),
  remplace: t('Version annulée', 'Rolled back'),
  retire: t('Retiré', 'Removed'),
  annule: t('Envoi annulé', 'Submission cancelled'),
}
export function carte(jeu, personnel = false, admin = false) {
  const bloc = construire('article')
  if (jeu.image) {
    const image = construire('img')
    image.alt = ''
    image.src = 'data:image/jpeg;base64,' + jeu.image
    bloc.append(image)
  }
  const fiche = construire('div', null, 'fiche')
  if (personnel) fiche.append(construire('div', libelle[jeu.etat] || '', 'statut ' + jeu.etat))
  const date = new Date(jeu.date * 1000)
  const auteur = [
    jeu.auteur,
    jeu.version && 'v' + jeu.version,
    date.toLocaleDateString(document.documentElement.lang, {
      day: 'numeric',
      month: 'short',
      year: 'numeric',
    }),
  ]
  if (!jeu.titre)
    auteur.push(
      date.toLocaleTimeString(document.documentElement.lang, {
        hour: '2-digit',
        minute: '2-digit',
      }),
    )
  fiche.append(
    construire('h2', jeu.titre || t('Envoi', 'Submission') + ' ' + jeu.ticket.slice(0, 6)),
    construire('span', auteur.filter(Boolean).join(' · '), 'auteur'),
  )
  if (admin && jeu.retard)
    fiche.append(construire('p', 'En attente depuis ' + jeu.retard + ' min', 'retard'))
  if (jeu.description) fiche.append(construire('p', jeu.description))
  if (personnel && jeu.motif && jeu.etat !== 'visible')
    fiche.append(construire('p', jeu.motif, 'motif'))
  if (admin) {
    if (jeu.ms != null)
      fiche.append(
        construire(
          'p',
          (jeu.ms / 1000).toFixed(1) +
            ' s · ' +
            (jeu.vues || 0) +
            ' vues · ' +
            jeu.apiUSD +
            ' $ d’API',
          'auteur',
        ),
      )
    if (jeu.alertes)
      fiche.append(construire('p', 'Signalements · ' + jeu.alertes.split('|').join(', '), 'motif'))
  }
  const actions = construire('div', null, 'actions')
  fiche.append(actions)
  bloc.append(fiche)
  return { bloc, actions }
}

const partie = prendre('#partie')
let attenteJeu = 0
export function annulerLecture() {
  attenteJeu++
  if (partie.open) partie.close()
  prendre('#cadre').replaceChildren()
  prendre('#nom-jeu').textContent = ''
}
partie.addEventListener('close', () => {
  attenteJeu++
  prendre('#cadre').replaceChildren()
  prendre('#nom-jeu').textContent = ''
})
export async function jouer(jeu, admin = null) {
  const essai = ++attenteJeu
  const contenu = await api(admin ? 'admin/' + jeu.ticket + '/apercu' : 'jeux/' + jeu.ticket, admin)
  if (essai !== attenteJeu) return
  if (contenu.jeu?.format !== 2)
    throw Error(t('Version de jeu non prise en charge.', 'Game version not supported.'))
  const cadre = construire('iframe')
  cadre.setAttribute('sandbox', 'allow-scripts')
  cadre.referrerPolicy = 'no-referrer'
  cadre.title = jeu.titre
  prendre('#nom-jeu').textContent = jeu.titre
  let recu = false
  function quitter() {
    removeEventListener('message', reagir)
    clearTimeout(delai)
  }
  function reagir(e) {
    if (
      e.origin !== 'null' ||
      !cadre.contentWindow ||
      e.source !== cadre.contentWindow ||
      !partie.open
    )
      return
    if (e.data === 'lecteur' && !recu) {
      recu = true
      clearTimeout(delai)
      // L’origine opaque du cadre ne peut être nommée. Seul l’objet public
      // du jeu est envoyé à la fenêtre que nous venons de créer.
      cadre.contentWindow.postMessage(contenu.jeu, '*')
      cadre.focus()
    } else if (e.data === 'quitter' || e.data === 'erreur') {
      partie.close()
      if (e.data === 'erreur') informer(t('Le jeu ne démarre pas.', 'The game could not start.'))
    }
  }
  const delai = setTimeout(() => {
    if (!recu) {
      partie.close()
      informer(erreurReseau)
    }
  }, 12000)
  addEventListener('message', reagir)
  partie.addEventListener('close', quitter, { once: true })
  partie.showModal()
  cadre.src = '/lecteur'
  prendre('#cadre').replaceChildren(cadre)
}

export function chargerListe(chercher, ajouter, vide, apres = () => {}) {
  let page = null,
    num = 0
  const suite = prendre('#suite'),
    liste = prendre('#liste')
  async function afficher(plus = false) {
    const courant = ++num
    const avant = plus ? page : null
    if (!plus) liste.replaceChildren()
    suite.hidden = true
    informer('')
    try {
      const resultat = await chercher(avant)
      if (courant !== num) return false
      page = resultat.suite
      for (const ligne of resultat.elements) liste.append(ajouter(ligne))
      if (!liste.childElementCount) liste.append(vide())
      suite.hidden = !page
      apres(plus, resultat)
      return true
    } catch (e) {
      if (courant === num) informer(e.message)
      return false
    }
  }
  suite.onclick = () => afficher(true)
  prendre('#actualiser').onclick = () => afficher()
  return {
    afficher,
    vider() {
      num++
      page = null
      liste.replaceChildren()
      suite.hidden = true
      informer('')
    },
  }
}
