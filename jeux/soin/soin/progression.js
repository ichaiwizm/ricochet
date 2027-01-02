// Mesurer ce qui reste à l'écran, y compris si plusieurs taches
// ont été lavées d'un seul geste. Aucune lecture à chaque image.
import * as T from 'three';
import { TACHES } from './passes.js';
import { COTE } from './matiere.js';

export function installerProgression(couches) {
  const etat = document.getElementById('soins');
  const message = document.getElementById('suite');
  const jauge = document.getElementById('progres');
  const total = TACHES.length;
  const cote = 16;
  const cible = new T.WebGLRenderTarget(cote * total, cote, { depthBuffer: false });
  const scene = new T.Scene();
  scene.add(new T.Mesh(new T.PlaneGeometry(2, 2), new T.ShaderMaterial({
    uniforms: {
      peau: couches.texture,
      centres: { value: TACHES.map(([x, y]) => new T.Vector2(x, y)) },
      echelle: { value: COTE },
    },
    vertexShader: 'void main(){ gl_Position=vec4(position.xy,0.,1.); }',
    fragmentShader: `
      uniform sampler2D peau;
      uniform vec2 centres[${total}];
      uniform float echelle;
      void main(){
        vec2 grille = gl_FragCoord.xy / ${cote}.;
        vec2 p = centres[int(grille.x)] + (fract(grille) - .5) * .52;
        vec4 c = texture2D(peau, .5 + p/echelle);
        gl_FragColor = vec4(c.a, c.r, 0., 1.);
      }`,
  })));
  const pixels = new Uint8Array(cote * cote * total * 4);
  let nettoyees = 0, outil, mousse = false, lecture = false, encore = false, tour = 0;
  function indiquer(id = outil) {
    outil = id;
    const fini = nettoyees === total;
    const instruction = fini ? 'Bravo ! Essaie les autres soins.'
      : mousse ? (outil === 'eponge' ? 'Essuie la mousse sur les taches.' : 'Prends l’éponge bleue et essuie la mousse.')
      : outil === 'mousse' ? 'Frotte une tache pour faire mousser.'
      : outil === 'levres' ? 'Ce pinceau sert aux lèvres. Prends la grosse brosse ronde.'
      : 'Prends la grosse brosse ronde et frotte une tache.';
    if (instruction !== message.textContent) message.textContent = instruction;
    jauge.value = nettoyees;
    etat.textContent = nettoyees + ' / ' + total + ' taches nettoyées';
  }
  async function mesurer() {
    if (lecture) { encore = true; return; }
    lecture = true;
    const depart = tour;
    const rendu = couches.rendu;
    const avant = rendu.getRenderTarget();
    try {
      rendu.setRenderTarget(cible);
      rendu.render(scene, couches.cam);
      rendu.setRenderTarget(avant);
      await rendu.readRenderTargetPixelsAsync(cible, 0, 0, cote * total, cote, pixels);
      if (depart !== tour) return;
      const traces = TACHES.map(() => 0);
      let bulles = 0;
      for (let i = 0; i < pixels.length; i += 4) {
        const zone = Math.floor(i / (4 * cote)) % total;
        if (pixels[i] > 120) traces[zone]++;
        if (pixels[i + 1] > 24) bulles++;
      }
      // La peau devient opaque autour de .47. Ignorer de minuscules
      // restes au bord (trois échantillons sur 256 par zone).
      nettoyees = traces.filter(nb => nb <= 3).length;
      mousse = bulles >= 6;
      indiquer();
    } catch {
      rendu.setRenderTarget(avant);
      etat.textContent = 'Progression indisponible';
      jauge.removeAttribute('value');
    } finally {
      lecture = false;
      if (encore) { encore = false; mesurer(); }
    }
  }
  function reinitialiser() {
    tour++;
    encore = mousse = false;
    nettoyees = 0;
    jauge.max = total;
    indiquer(null);
  }
  reinitialiser();
  return { indiquer, mesurer, reinitialiser };
}
