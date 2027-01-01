import { Vector3, MathUtils } from 'three';

// Le même tour du corps sert à la création seule et à la reprise depuis le jeu.
// Il emprunte la caméra tant qu’on le lui demande, sans toucher aux pas du joueur.
export function observer({camera, toile, montage, regles, rig, survol, eviter, action}) {
  const retirer = [], centre = new Vector3();
  const { phases, lecture } = montage;
  let index = -1, azimut = 0, hauteur = 0, rayon = 0;
  let lent = true, fixe = false, ferme = false, fin = 0, doigt = null;
  const actif = () => index >= 0 && !ferme && !document.hidden;
  function sur(cible, type, fn, options) {
    cible.addEventListener(type, fn, options);
    retirer.push(() => cible.removeEventListener(type, fn, options));
  }
  function recentrer() {
    const p = phases[index];
    azimut = p.azimut;
    hauteur = p.hauteur;
    rayon = p.distance;
  }
  function choisir(i, arret = false) {
    const p = phases[i];
    if (!p) return;
    index = i; fin = 0; fixe = arret;
    recentrer();
    montage.placer(arret ? p.instant : p.de, p.a);
  }
  function tourner(x,y) {
    azimut -= x;
    hauteur = MathUtils.clamp(hauteur + y, -0.51, 1.30);
  }
  function cadrer() {
    const p = rig.os.hips.position;
    centre.copy(p);
    centre.y += 0.105;
    // Le centre d’intérêt et la caméra suivent la même pose même pendant
    // le déplacement manuel du curseur ou la lecture en sens inverse.
    const bras = Math.cos(hauteur)*rayon;
    const dx = Math.sin(azimut), dz = Math.cos(azimut);
    let recul = bras;
    // Rester devant un pot ou un mât, même si le rayon désiré passerait
    // de l’autre côté. Le recul choisi revient dès que le passage se libère.
    for (let d=1.5; d<=bras+0.1; d+=0.1) {
      if (!eviter(p.x+dx*d,p.z+dz*d,0.19)) continue;
      recul = Math.min(bras,d-0.11); break;
    }
    const x = p.x+dx*recul, z = p.z+dz*recul;
    const y = Math.max(centre.y+Math.sin(hauteur)*rayon, survol(x,z));
    camera.position.set(x,y,z);
    camera.lookAt(centre);
    camera.updateMatrixWorld();
  }
  function commande(nom, valeur) {
    const p = phases[index];
    if (!p) return;
    if (nom.startsWith('instant-')) choisir(Number(nom.slice(8)));
    else if (nom === 'recentrer') recentrer();
    else if (nom === 'ralentir') lent = !lent;
    else if (nom === 'plus' || nom === 'moins') {
      rayon = MathUtils.clamp(rayon*(nom === 'plus' ? 0.84 : 1/0.84), 0.78, 3.64);
    } else if (nom === 'chercher' || nom === 'appui') {
      const t = nom === 'appui' ? p.instant : p.de+(p.a-p.de)*MathUtils.clamp(valeur,0,1);
      montage.placer(Math.min(p.a,t),p.a);
      fin = 0; fixe = true;
    } else if (nom === 'rejouer' || (nom === 'agir' && lecture.maintenant >= p.a)) {
      montage.placer(p.de,p.a); fin = 0; fixe = false;
    } else if (nom === 'agir') fixe = !fixe;
  }
  function avancer(dt) {
    const p = phases[index];
    const cadence = lent ? regles.ralenti : 1;
    lecture.regler(cadence);
    if (!fixe && lecture.maintenant >= p.a) {
      fin += dt;
      if (fin >= 0.62) { montage.placer(p.de,p.a); fin = 0; }
    }
    const temps = lecture.avancer(fixe ? 0 : dt);
    montage.suite.appliquer(rig,temps);
    cadrer();
    return { phase:'reprise', temps, rythme:fixe || temps >= p.a ? 0 : cadence,
      progression:0, distance:0, vitesse:0, montre:p.indice === regles.offre,
      index, lent, fixe, curseur:(temps-p.de)/(p.a-p.de) };
  }
  function relacher() {
    const id = doigt?.id;
    doigt = null;
    if (id != null && toile.hasPointerCapture?.(id)) toile.releasePointerCapture(id);
  }
  sur(toile,'wheel',e => {
    if (!actif()) return;
    e.preventDefault();
    if (e.webkitMomentumPhase > 0) return;
    if (e.ctrlKey) {
      rayon = MathUtils.clamp(rayon*Math.exp(e.deltaY*0.008),0.78,3.64);
    } else {
      const k = e.deltaMode === 1 ? 0.041 : 0.005;
      tourner(e.deltaX*k,e.deltaY*k);
    }
  },{passive:false});
  sur(toile,'pointerdown',e => {
    if (!actif() || doigt || !e.isPrimary || e.button !== 0) return;
    e.preventDefault();
    doigt = { id:e.pointerId, x:e.clientX, y:e.clientY, bouge:false };
    toile.setPointerCapture?.(doigt.id);
  });
  function glisser(e) {
    if (!actif() || doigt?.id !== e.pointerId) return;
    const dx = e.clientX-doigt.x, dy = e.clientY-doigt.y;
    if (!doigt.bouge && Math.hypot(dx,dy) < 4) return;
    doigt.bouge = true;
    doigt.x = e.clientX; doigt.y = e.clientY;
    tourner(dx*0.006,dy*0.006);
  }
  sur(toile,'pointermove',glisser);
  sur(toile,'pointerup',e => {
    if (doigt?.id !== e.pointerId) return;
    glisser(e);
    const clic = actif() && !doigt.bouge;
    relacher();
    if (clic) action('agir');
  });
  for (const nom of ['pointercancel','lostpointercapture']) sur(toile,nom,relacher);
  sur(window,'blur',relacher);
  const touches = { KeyR:'rejouer', KeyE:'agir', Space:'agir', KeyV:'revoir',
    KeyM:'son', KeyF:'ralentir', KeyC:'recentrer', Minus:'moins', Equal:'plus',
    NumpadSubtract:'moins', NumpadAdd:'plus' };
  sur(window,'keydown', e => {
    if (!actif() || e.metaKey || e.ctrlKey || e.altKey || e.isComposing || e.defaultPrevented) return;
    if (e.target?.closest?.('input,button') && ['Space','Enter','ArrowLeft','ArrowRight'].includes(e.code)) return;
    const nom = /^[1-5]$/.test(e.code.slice(5)) && e.code.startsWith('Digit')
      ? 'instant-'+(Number(e.code[5])-1) : touches[e.code];
    if (nom) { e.preventDefault(); if (!e.repeat) action(nom); }
    else if (e.code.startsWith('Arrow')) {
      e.preventDefault();
      tourner(0.064*((e.code === 'ArrowRight')-(e.code === 'ArrowLeft')),
        0.053*((e.code === 'ArrowUp')-(e.code === 'ArrowDown')));
    }
  });
  return { choisir, commande, avancer,
    quitter() { index = -1; relacher(); },
    suspendre(oui) { ferme = oui; if (oui) relacher(); },
    detruire() { relacher(); for (const f of retirer.splice(0)) f(); },
    get ouvert() { return index >= 0; },
  };
}
