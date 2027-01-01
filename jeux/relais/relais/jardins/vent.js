// Une onde part du large. Le temps est celui du lieu, en secondes absolues.
// Le son utilise cette même fonction sans importer Three ni construire le décor.
const directionX = 0.42, directionZ = 0.91, vitesse = 5.7;
const ondes = [
  [0.28, 1.61, 0],
  [0.15, 0.77, 1.6],
  [0.07, 3.48, 0.3],
];

export function rafale(t, x, z) {
  const u = t - (directionX*x + directionZ*z) / vitesse;
  let force = 0.5;
  for (const [amplitude, frequence, phase] of ondes)
    force += amplitude * Math.sin(u*frequence + phase);
  return force;
}

// Les bouts de rameaux plient, les limbes tournent et la toile monte en arc.
// Même déformation pour le soleil et pour l'œil, y compris au ralenti.
const somme = ondes.map(([a, w, p]) =>
  ' + ' + a + ' * sin(u * ' + w + ' + ' + p.toFixed(2) + ')').join('');

export const ventGLSL = [
  'uniform float tempsDuJardin;',
  'attribute vec3 priseAuVent;',
  'vec3 souffler(vec3 p) {',
  '  if (dot(priseAuVent, priseAuVent) == 0.0) return p;',
  '  vec2 vent = vec2(' + directionX + ', ' + directionZ + ');',
  '  float u = tempsDuJardin - dot(p.xz, vent) / ' + vitesse + ';',
  '  float force = 0.5' + somme + ';',
  '  float h = priseAuVent.z;',
  '  if (h > 0.0) {',
  '    float pan = dot(p.xz, vec2(5.4, -3.2));',
  '    float pli = sin(u*6.8 + pan - h*12.5) + 0.38*sin(u*13.2 - pan*2.5 - h*9.0);',
  '    float angle = 0.14 + force*0.52 + pli*(0.058 + force*0.105);',
  '    p.xz += vent * (h * sin(angle));',
  '    p.y += h * (1.0 - cos(angle));',
  '  } else {',
  '    float frisson = sin(u*8.6 + dot(p, vec3(9.7, 11.8, 7.3)));',
  '    float bout = priseAuVent.y * (0.25 + force) * frisson;',
  '    p.xz += vent * (priseAuVent.x * force + 0.45 * bout);',
  '    p.y += bout - priseAuVent.x * force * 0.095;',
  '  }',
  '  return p;',
  '}',
].join('\n');
