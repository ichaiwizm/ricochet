import * as THREE from 'three';
import { forme } from './forme.js';

const finitions = {
  cuir:  { name: 'Cuir turquoise et fil de lin', roughness: 0.61, metalness: 0 },
  email: { name: 'Émail ivoire', roughness: 0.37, metalness: 0.02 },
  metal: { name: 'Laiton du fermoir et des filets', roughness: 0.31, metalness: 0.29 },
};

function lire(chaine, Type) {
  const texte = atob(chaine);
  const octets = new Uint8Array(texte.length);
  for (let i = 0; i < texte.length; i++) octets[i] = texte.charCodeAt(i);
  return new Type(octets.buffer);
}

function preparer([cle, finition]) {
  const { positions, normales, teintes, indices } = forme[cle];
  // Le modèle conserve les positions par pas de 5 µm et les couleurs en RVB linéaire.
  const metres = Float32Array.from(lire(positions, Int16Array), v => v / 200000);
  const geometrie = new THREE.BufferGeometry();
  geometrie.setAttribute('position', new THREE.BufferAttribute(metres, 3));
  geometrie.setAttribute('normal', new THREE.BufferAttribute(lire(normales, Int8Array), 3, true));
  geometrie.setAttribute('color', new THREE.BufferAttribute(lire(teintes, Uint8Array), 3, true));
  geometrie.setIndex(new THREE.BufferAttribute(lire(indices, Uint16Array), 1));
  const matiere = new THREE.MeshStandardMaterial({ ...finition, vertexColors: true });
  return { geometrie, matiere };
}

let pieces;

/** Axe X, origine au centre du fût, fermoir vers +Z. La pose appartient au porteur. */
export function creerEtui() {
  pieces ??= Object.entries(finitions).map(preparer);
  const etui = new THREE.Group();
  etui.name = 'Étui à courrier';
  for (const { geometrie, matiere } of pieces) {
    const piece = new THREE.Mesh(geometrie, matiere);
    piece.name = matiere.name;
    piece.castShadow = true;
    piece.receiveShadow = true;
    etui.add(piece);
  }
  return etui;
}
