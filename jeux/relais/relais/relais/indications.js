import { collection } from './album.js';
import { course, tournee } from './parcours.js';

// Ne jamais superposer le menu de la page à celui de Ricochet.
// Les seuls mots dans l’image sont le geste disponible et le chemin à suivre.
export function presenter({toile, phases, action, visite}) {
  const cadre = document.getElementById('gestes');
  const clavier = () => window.ricochetEntrees;
  const lettre = c => clavier()?.libelle?.('Key'+c) || c;
  // Garder les positions physiques jusqu’au dessin, même quand la disposition
  // change pendant une indication. Une lettre déjà affichée ne sert jamais de clé.
  function libelle(cle) {
    if (!cle || !/^[A-Z]$/.test(cle)) return cle || '';
    const t = lettre(cle);
    if (t === cle && (cle === 'W' || cle === 'A') && !clavier()?.lettres?.()) {
      return cle === 'W' ? 'Z / W' : 'Q / A';
    }
    return t;
  }
  const lignes = [];
  function boite(classe,parent = cadre) {
    const b = document.createElement('div');
    b.className = classe;
    parent.append(b);
    return b;
  }
  function bouton(parent, nom, titre, touche, classe = '') {
    const b = document.createElement('button');
    b.type = 'button'; b.className = classe;
    const k = document.createElement('kbd'), texte = document.createElement('span');
    b.append(k,texte);
    function ecrire(label, cle = touche) {
      touche = cle;
      const t = libelle(cle);
      if (texte.textContent !== label) texte.textContent = label;
      if (k.textContent !== t) k.textContent = t;
      k.hidden = !t;
    }
    b.addEventListener('pointerdown', e => e.preventDefault());
    b.addEventListener('click', () => {
      action(b.dataset.action || nom);
      toile.focus({preventScroll:true});
    });
    ecrire(titre);
    lignes.push(() => ecrire(texte.textContent));
    parent.append(b);
    return {b,ecrire};
  }
  const route=boite('route');
  const invitation=boite('invitation',route);
  const pisteAide=bouton(invitation,'agir','','','principal');
  const but=boite('but');
  const etape=boite('escale',but);
  const temps=boite('chrono',but);
  const timbres=boite('timbres',but);
  const gain=boite('gain',but);
  const bilan=boite('bilan',route);
  const titre=boite('titre',bilan);
  const resultat=boite('resultat',bilan);
  const album=collection(boite('album',bilan),tournee);
  const suite=boite('suite',bilan);
  const suivant=bouton(suite,'rejouer','Repartir','E','principal');
  const revoir=bouton(suite,'revoir','Observer Alma','');
  const table = boite('table');
  const choix = boite('choix',table);
  const index = phases.map((p,i) => bouton(choix,'instant-'+i,p.titre,''));
  const defilement = boite('defilement',table);
  const lire = bouton(defilement,'agir','Pause','');
  const piste = document.createElement('input');
  piste.type = 'range'; piste.min = '0'; piste.max = '1000'; piste.step = '1';
  piste.setAttribute('aria-label','Position dans le geste');
  piste.addEventListener('input', () => action('chercher',piste.valueAsNumber/1000));
  piste.addEventListener('change', () => toile.focus({preventScroll:true}));
  defilement.append(piste);
  const instant = bouton(defilement,'appui','Appui','');
  const vitesse = bouton(defilement,'ralentir','Ralenti','');
  const moins = bouton(defilement,'moins','−','');
  moins.b.setAttribute('aria-label','Éloigner la vue');
  const plus = bouton(defilement,'plus','+','');
  plus.b.setAttribute('aria-label','Rapprocher la vue');
  if (!visite) bouton(defilement,'revoir','Retour au départ','','principal');
  const maj = () => lignes.forEach(f=>f());
  addEventListener('ricochet-clavier',maj);
  const secondes=n=>n.toFixed(2).replace('.',',')+' s';
  const bonus='−'+String(course.bonus).replace('.',',')+' s';
  const total=course.timbres.length;
  const mots={
    depart:['Suis Alma','W'],
    poste:['','E'],
    versGauche:['←  Décale-toi à gauche','A'], versDroite:['Décale-toi à droite  →','D'],
    ventGauche:['Vent vers la gauche · compense','D'],
    ventDroite:['Vent vers la droite · compense','A'],
    avance:['Continue tout droit',''],
    merci:['Alma  ·  Bien joué !',''],
    suivre:['Rattrape Alma et livre le courrier',''],
    attraper:['Attraper le timbre  ·  '+bonus,'E'],
    saut:['Franchir','Espace','sauter'],
    pont:['Saute ou prends une passerelle',''],
    glisse:['Glisser sous la toile','E'],
    livrer:['Livrer le courrier','E'],
    elan:['Reprends ton élan',''],
    tourner:['Retourne-toi vers le phare',''],
    droite:['Rejoins Alma à droite',''], gauche:['Rejoins Alma à gauche',''],
  };
  function afficher(e) {
    const reprise=e.phase==='reprise', fini=e.phase==='fin';
    if (route.hidden!==reprise) {
      document.documentElement.dataset.reprise=String(reprise);
      route.hidden=reprise;
    }
    table.hidden=!reprise;
    but.hidden=e.phase!=='course';
    if(reprise) {
      index.forEach(({b},i)=>b.setAttribute('aria-pressed',String(e.index===i)));
      lire.ecrire(e.fixe?'Lecture':'Pause');
      instant.ecrire(e.montre?'Remise':'Appui');
      vitesse.b.setAttribute('aria-pressed',String(e.lent));
      if(document.activeElement!==piste) piste.value=Math.round(e.curseur*1000);
      return;
    }
    invitation.hidden=!e.info;
    bilan.hidden=!fini;
    const lieu=tournee[e.etape];
    const suivantLieu=tournee[e.etape+1];
    if(fini) {
      album(e.album,e.etape);
      revoir.b.hidden=!!suivantLieu;
      suivant.ecrire(suivantLieu?'Continuer · '+suivantLieu.nom:'Refaire la tournée');
      const medal=e.total<=course.or?'Or':e.total<=course.argent?'Argent':'Bronze';
      titre.textContent=suivantLieu?lieu.nom+' · livré !':'Tournée terminée · '+medal;
      const collection=e.album.toString(2).split('1').length-1;
      resultat.textContent=suivantLieu
        ? secondes(e.score)+' · '+e.pris.size+' / '+total+' timbres\n'+suivantLieu.but
        : secondes(e.total)+' · '+(e.recordBattu?'Nouveau record !':'Record '+secondes(e.record))+
          '\n'+e.timbres+(e.timbres>1?' timbres':' timbre')+' cette fois · Album '+collection+' / '+total*tournee.length+
          '\n'+(e.total>course.argent?'Argent en '+course.argent+' s':e.total>course.or?'Or en '+course.or+' s':collection===12?'Album complet !':'Trouve les timbres manquants');
    }
    if(!but.hidden) {
      etape.textContent=(e.etape+1)+' / '+tournee.length+'  ·  '+lieu.nom;
      temps.textContent=secondes(e.total+Math.max(0,e.chrono-e.pris.size*course.bonus));
      timbres.textContent='✉  '+e.pris.size+' / '+total;
      gain.hidden=!e.flash;
      gain.textContent=bonus;
    }
    if(e.info) {
      mots.depart[0]=lieu.nom+'  ·  '+(e.etape?lieu.but:'Suis Alma');
      mots.poste=[e.poste?.nom,'E'];
      mots.suivre=[lieu.but,''];
      mots.livrer=['Livrer '+lieu.colis,'E'];
      const [texte,touche,nom]=mots[e.info];
      const b=pisteAide.b;
      b.dataset.action=nom||'agir';
      b.disabled=!touche || ['versGauche','versDroite','ventGauche','ventDroite'].includes(e.info);
      pisteAide.ecrire(texte,touche);
    }
  }
  return {afficher,detruire(){removeEventListener('ricochet-clavier',maj);}};
}
