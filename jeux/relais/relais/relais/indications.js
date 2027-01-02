import { collection } from './album.js';
import { course, tournee } from './parcours.js';

// Les mots viennent de langues/, un fichier par langue.
const {t,nombre}=window.ricochetLangue;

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
    const l = lettre(cle);
    if (l === cle && (cle === 'W' || cle === 'A') && !clavier()?.lettres?.()) {
      return cle === 'W' ? 'Z / W' : 'Q / A';
    }
    return l;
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
      const l = libelle(cle);
      if (texte.textContent !== label) texte.textContent = label;
      if (k.textContent !== l) k.textContent = l;
      k.hidden = !l;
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
  const suivant=bouton(suite,'rejouer','','E','principal');
  const revoir=bouton(suite,'revoir',t('bilan.observer'),'');
  const table = boite('table');
  const choix = boite('choix',table);
  const index = phases.map((p,i) => bouton(choix,'instant-'+i,t('visite.'+p.titre),''));
  const defilement = boite('defilement',table);
  const lire = bouton(defilement,'agir',t('visite.pause'),'');
  const piste = document.createElement('input');
  piste.type = 'range'; piste.min = '0'; piste.max = '1000'; piste.step = '1';
  piste.setAttribute('aria-label',t('visite.position'));
  piste.addEventListener('input', () => action('chercher',piste.valueAsNumber/1000));
  piste.addEventListener('change', () => toile.focus({preventScroll:true}));
  defilement.append(piste);
  const instant = bouton(defilement,'appui',t('visite.instantAppui'),'');
  const vitesse = bouton(defilement,'ralentir',t('visite.ralenti'),'');
  const moins = bouton(defilement,'moins','−','');
  moins.b.setAttribute('aria-label',t('visite.eloigner'));
  const plus = bouton(defilement,'plus','+','');
  plus.b.setAttribute('aria-label',t('visite.rapprocher'));
  if (!visite) bouton(defilement,'revoir',t('visite.retour'),'','principal');
  const maj = () => lignes.forEach(f=>f());
  addEventListener('ricochet-clavier',maj);
  const secondes=n=>nombre(n,2)+' s';
  const bonus='−'+nombre(course.bonus,1)+' s';
  const total=course.timbres.length;
  const mots={
    depart:['','W'],
    poste:['','E'],
    versGauche:[t('course.versGauche'),'A'], versDroite:[t('course.versDroite'),'D'],
    ventGauche:[t('course.ventGauche'),'D'],
    ventDroite:[t('course.ventDroite'),'A'],
    avance:[t('course.avance'),''],
    merci:[t('course.merci'),''],
    suivre:['',''],
    attraper:[t('course.attraper',{bonus}),'E'],
    saut:[t('course.saut'),t('course.espace'),'sauter'],
    pont:[t('course.pont'),''],
    glisse:[t('course.glisse'),'E'],
    livrer:['','E'],
    elan:[t('course.elan'),''],
    tourner:[t('course.tourner'),''],
    droite:[t('course.droite'),''], gauche:[t('course.gauche'),''],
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
      lire.ecrire(t(e.fixe?'visite.lecture':'visite.pause'));
      instant.ecrire(t(e.montre?'visite.instantRemise':'visite.instantAppui'));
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
      suivant.ecrire(suivantLieu?t('bilan.continuer',{etape:suivantLieu.nom}):t('bilan.refaire'));
      const medaille=t(e.total<=course.or?'bilan.or':e.total<=course.argent?'bilan.argent':'bilan.bronze');
      titre.textContent=suivantLieu?t('bilan.livre',{etape:lieu.nom}):t('bilan.fini',{medaille});
      const collection=e.album.toString(2).split('1').length-1;
      resultat.textContent=suivantLieu
        ? secondes(e.score)+' · '+t('bilan.timbres',{n:e.pris.size,total})+'\n'+suivantLieu.but
        : secondes(e.total)+' · '+(e.recordBattu?t('bilan.nouveau'):t('bilan.record',{temps:secondes(e.record)}))+
          '\n'+t('bilan.total',{n:e.timbres,album:collection,total:total*tournee.length})+
          '\n'+(e.total>course.argent?t('bilan.viserArgent',{n:course.argent}):e.total>course.or?t('bilan.viserOr',{n:course.or}):t(collection===12?'bilan.complet':'bilan.manquants'));
    }
    if(!but.hidden) {
      etape.textContent=(e.etape+1)+' / '+tournee.length+'  ·  '+lieu.nom;
      temps.textContent=secondes(e.total+Math.max(0,e.chrono-e.pris.size*course.bonus));
      timbres.textContent='✉  '+e.pris.size+' / '+total;
      gain.hidden=!e.flash;
      gain.textContent=bonus;
    }
    if(e.info) {
      mots.depart[0]=lieu.nom+'  ·  '+(e.etape?lieu.but:t('course.depart'));
      mots.poste=[e.poste?.nom,'E'];
      mots.suivre=[lieu.but,''];
      mots.livrer=[t('course.livrer',{colis:lieu.colis}),'E'];
      const [texte,touche,nom]=mots[e.info];
      const b=pisteAide.b;
      b.dataset.action=nom||'agir';
      b.disabled=!touche || ['versGauche','versDroite','ventGauche','ventDroite'].includes(e.info);
      pisteAide.ecrire(texte,touche);
    }
  }
  return {afficher,detruire(){removeEventListener('ricochet-clavier',maj);}};
}
