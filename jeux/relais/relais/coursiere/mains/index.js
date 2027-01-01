// Les deux prises de la même main sont fabriquées hors ligne depuis le
// patron de Ricochet. Voir outils/gestes-humains/mains/SOURCES.md.
import * as THREE from 'three';
import { repos } from '../../ajian/repos.js';
import { lireBloc } from '../../ressources.js';

async function charger() {
  const bloc = await lireBloc('coursiere/mains/mains.bin');
  const vue = new DataView(bloc);
  if (bloc.byteLength < 24 || new TextDecoder().decode(new Uint8Array(bloc, 0, 8)) !== 'RCHMAIN2')
    throw new Error('Le patron des mains est incompatible.');
  let curseur = 8;
  function tableau(Type, n) {
    const debut = curseur;
    curseur += n * Type.BYTES_PER_ELEMENT;
    if (curseur > bloc.byteLength) throw new Error('Le patron des mains est incomplet.');
    if (debut % Type.BYTES_PER_ELEMENT) return new Type(bloc.slice(debut, curseur));
    return new Type(bloc, debut, n);
  }
  function lire(articule) {
    const n = vue.getUint32(curseur, true), m = vue.getUint32(curseur + 4, true);
    curseur += 8;
    const points = tableau(Int16Array, n * 3);
    const teinte = tableau(Uint8Array, n * 4);
    const os = articule && tableau(Uint8Array, n * 4);
    const poids = articule && tableau(Uint8Array, n * 4);
    const faces = tableau(n <= 65535 ? Uint16Array : Uint32Array, m);
    return { n, m, points, teinte, os, poids, faces };
  }
  const coursiere = lire(true), joueur = lire(false);
  const n = tableau(Uint32Array, 1)[0];
  if (n > joueur.n) throw new Error('Les doigts et le poignet ne partagent pas le même patron.');
  const ouverture = [tableau(Int16Array, 3 * n), tableau(Int16Array, 3 * n)];
  return { coursiere, joueur, ouverture };
}

let lecture;
function lirePatrons() {
  return lecture ??= charger();
}
const lineaire = Float32Array.from({ length: 256 }, (_, i) => {
  const c = i / 255;
  return c <= .04045 ? c / 12.92 : ((c + .055) / 1.055) ** 2.4;
});

// Même ordre que les influences du patron organique de la bibliothèque.
const articulations = ['Hand',
  ...['Little', 'Ring', 'Middle', 'Index'].flatMap(d =>
    ['Proximal', 'Intermediate', 'Distal'].map(s => d + s)),
  'ThumbMetacarpal', 'ThumbProximal', 'ThumbDistal', 'LowerArm'];

function surface({ n, m, points, teinte, os, poids, faces }, rig) {
  const copies = rig ? 2 : 1;
  const position = new Float32Array(copies * n * 3);
  const couleur = new Float32Array(copies * n * 3);
  const triangles = copies * n <= 65535 ? new Uint16Array(copies * m) : new Uint32Array(copies * m);
  const indices = rig && new Uint16Array(copies * n * 4);
  const influences = rig && new Uint8Array(copies * n * 4);
  for (let main = 0; main < copies; main++) {
    const cote = main ? 'left' : 'right';
    const origine = rig ? repos.find(ligne => ligne[0] === cote + 'Hand').slice(2) : [0, 0, 0];
    const signe = main ? -1 : 1;
    const debut = main * n;
    for (let i = 0; i < n; i++) {
      const o = 3 * (debut + i);
      position[o] = origine[0] + signe * points[3*i] * .00001;
      position[o+1] = origine[1] + points[3*i+1] * .00001;
      position[o+2] = origine[2] + points[3*i+2] * .00001;
      couleur[o] = lineaire[teinte[4*i]];
      couleur[o+1] = lineaire[teinte[4*i+1]];
      couleur[o+2] = lineaire[teinte[4*i+2]];
    }
    // Après la réflexion gauche-droite, inverser le sens de chaque face.
    if (!main) triangles.set(faces);
    else for (let i = 0; i < m; i += 3) {
      triangles[m+i] = debut + faces[i];
      triangles[m+i+1] = debut + faces[i+2];
      triangles[m+i+2] = debut + faces[i+1];
    }
    if (rig) {
      const numero = articulations.map(nom => {
        const id = rig.squelette.bones.indexOf(rig.os[cote + nom]);
        if (id < 0) throw new Error('Articulation absente du squelette Ajian, ' + cote + nom);
        return id;
      });
      for (let i = 0; i < os.length; i++) indices[4 * debut + i] = numero[os[i]];
      influences.set(poids, 4 * debut);
    }
  }
  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.BufferAttribute(position, 3));
  geo.setAttribute('color', new THREE.BufferAttribute(couleur, 3));
  geo.setIndex(new THREE.BufferAttribute(triangles, 1));
  geo.computeVertexNormals();
  if (rig) {
    geo.setAttribute('skinIndex', new THREE.BufferAttribute(indices, 4));
    geo.setAttribute('skinWeight', new THREE.BufferAttribute(influences, 4, true));
  }
  return geo;
}

function peau() {
  return new THREE.MeshStandardMaterial({ vertexColors: true, roughness: .8 });
}

// Les deux poses précalculées partagent les mêmes doigts et replis de peau.
// Les normales suivent le mouvement des ongles et des jointures.
function preparerPrise(patrons) {
  const geo = surface(patrons.joueur);
  geo.morphAttributes.position = [];
  geo.morphAttributes.normal = [];
  for (const pose of patrons.ouverture) {
    const position = geo.attributes.position.clone();
    for (let i = 0; i < pose.length; i++) position.array[i] = pose[i] * .00001;
    const copie = new THREE.BufferGeometry();
    copie.setAttribute('position', position);
    copie.setIndex(geo.index);
    copie.computeVertexNormals();
    geo.morphAttributes.position.push(position);
    geo.morphAttributes.normal.push(copie.attributes.normal);
  }
  return geo;
}

/** Une seule surface animée par les poignets et les trente os des doigts. */
export async function mains(rig) {
  const patrons = await lirePatrons();
  const paire = new THREE.SkinnedMesh(surface(patrons.coursiere, rig), peau());
  paire.name = 'Mains de la coursière';
  rig.racine.add(paire);
  paire.bind(rig.squelette, new THREE.Matrix4());
  paire.frustumCulled = false;
  paire.castShadow = paire.receiveShadow = true;
  return paire;
}

/** Le groupe et l'étui partagent la même origine. Le joueur le regarde depuis +Z. */
export async function mainDuJoueur() {
  const patrons = await lirePatrons();
  const groupe = new THREE.Group();
  groupe.name = 'Prise du courrier';
  const main = new THREE.Mesh(preparerPrise(patrons), peau());
  main.name = 'Paume, pouce et manche marine';
  groupe.add(main);
  // De 0 (paume ouverte) à 1 (étui dans la main). Le jeu décide de l'instant.
  groupe.serrer = k => {
    const t = THREE.MathUtils.clamp(k, 0, 1);
    main.morphTargetInfluences[0] = Math.max(0, 1 - 2*t);
    main.morphTargetInfluences[1] = 1 - Math.abs(1 - 2*t);
  };
  return groupe;
}
