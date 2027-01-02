// Sous Windows, Direct3D traduit les programmes de dessin et y voit sign() comme un entier.
// Mêlé à des entiers écrits dans un même vecteur, il ne sait plus lequel choisir et perd le dessin : écrire 0. et non 0.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
const racine=new URL('../',import.meta.url);
const sources=readdirSync(racine,{recursive:true}).map(f=>String(f).replaceAll('\\','/')).filter(f=>/^(catastrophes|jeux|exemples|programmes)\/.*\.(m?js|html|frag|vert|glsl)$/.test(f) && !/node_modules|vendor\//.test(f));
function vecteurs(texte){
  const trouves=[];
  for(const m of texte.matchAll(/(?<!\w)vec[234]\(/g)){
    let i=m.index+m[0].length, fond=1, debut=i; const termes=[];
    for(;fond && i<texte.length;i++){
      if('(['.includes(texte[i])) fond++;
      else if(')]'.includes(texte[i])){ if(!--fond) termes.push(texte.slice(debut,i)); }
      else if(texte[i]===',' && fond===1){ termes.push(texte.slice(debut,i)); debut=i+1; }
    }
    if(termes.some(t=>/^\s*-?\d+\s*$/.test(t)) && termes.some(t=>/^\s*-?sign\(/.test(t))) trouves.push(m[0]+termes.join(',')+')');
  }
  return trouves;
}
test('le contrôle reconnaît l’écriture refusée et laisse passer la bonne',()=>{
  assert.equal(vecteurs('vec3(0,0,sign(p.z))').length,1);
  assert.equal(vecteurs('vec3(0.,0.,sign(p.z)), vec3(0,1,x)').length,0);
});
test('aucun programme de dessin ne mêle sign() et des entiers dans un vecteur',()=>{
  assert.ok(sources.length>50);
  assert.deepEqual(sources.flatMap(f=>vecteurs(readFileSync(new URL(f,racine),'utf8')).map(v=>f+' : '+v)),[]);
});
