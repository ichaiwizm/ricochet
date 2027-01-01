import { chantier, semis } from './taille.js'
import { maison, clocher, loge, pergola, lait, craie, sable, miel, rose, turquoise, mousse, cobalt, bleu } from './maisons.js'
import { bosquet, treille } from './treilles.js'
import { socle, escalier, embarcaderes, soubassements } from './quais.js'

const ouest = -Math.PI / 2, est = Math.PI / 2
const corail = 0xe87545, lin = 0xffd68e

function marche(a) {
  // Retour de la rue au-dessus de l'entrée du port.
  socle(a,5.21,18.77,-22.6,-12.01,-1.89)
  maison(a,{ x:10.73,y:-1.89,z:-16.53,l:7.32,p:6.19,angle:ouest+.037,
    mur:sable,bois:mousse,galerie:5.27,jardin:321,cheminee:true })
  bosquet(a,15.92,-1.89,-19.45,6.35,8,true)
  socle(a,5.04,18.65,-12.01,13.07,-.54)
  escalier(a,7.22,-.54,-10.55,est,2.07,11.44,4.52)

  // L'auvent puis la grande loge forment les deux rives de la petite place.
  maison(a,{ x:10.13,y:-.54,z:-5.39,l:7.07,p:5.8,etages:1,
    mur:0xf7a06e,bois:cobalt,store:lin,jardin:497 })
  pergola(a,11.01,2.37,-5.24,2.87,5.88,2.29)
  a.repere(9.54,4.69,-5.21,ouest,() => treille(a,0,0,0,4.89,1.15,971,false))
  bosquet(a,15.31,-.54,-4.76,6.27,3)
  a.repere(7.01,-.54,4.34,ouest,() => {
    loge(a,3,3.68,3.96,2.92)
    treille(a,-3.35,4.74,.01,4.21,3.48,510)
    treille(a,1.86,4.34,.04,1.75,2.45,967,false)
  })
  maison(a,{ x:12.64,y:-.54,z:4.34,l:11.04,p:5.42,etages:1,
    hauteur:4.175,mur:sable,bois:turquoise,colonnes:3,tuiles:null })
  maison(a,{ x:12.07,y:3.635,z:2.61,l:5.72,p:5.04,etages:1,
    mur:miel,bois:bleu,tuiles:true,cheminee:true })
  maison(a,{ x:13.12,y:3.635,z:7.35,l:3.26,p:3.94,etages:1,
    hauteur:2.68,mur:craie,bois:turquoise })
  escalier(a,7.69,-.54,11.49,est,2.26,10.96,4.60)
}

function crique(a) {
  socle(a,5.44,18.75,13.07,24.89,-1.47,0xe1b89a)
  maison(a,{ x:11.93,y:-1.47,z:16.67,l:6.01,p:6.35,mur:rose,bois:bleu,
    tuiles:true,cheminee:true,store:lin,galerie:4.39 })
  maison(a,{ x:9.62,y:-1.47,z:22.33,l:4.12,p:4.61,mur:craie,etages:1,
    bois:turquoise,store:corail })
  a.repere(15.85,-1.47,22.17,ouest,() => {
    pergola(a,0,0,0,3.77,3.74)
    treille(a,.04,2.72,1.89,3.22,1.32,330)
  })

  // Les toits descendent vers la crique. Le porche reste ouvert sur trois faces.
  socle(a,5.94,18.82,24.89,32.81,-4.39)
  escalier(a,15.71,-4.39,31.39,Math.PI,2.35,6.5,2.92)
  maison(a,{ x:11.54,y:-4.39,z:28.51,l:5.96,p:4.91,mur:sable,bois:mousse,
    etages:2,jardin:306 })
  a.repere(6.11,-4.39,28.54,ouest,() => loge(a,2,2.94,2.77,2.97,craie,false))
  socle(a,10.52,18.84,32.81,33.78,-7.76)
}

function sechoirs(a) {
  socle(a,5.61,18.79,36.03,46.56,-2.16)
  maison(a,{ x:11.75,y:-2.16,z:41.71,l:8.29,p:6.41,etages:1,hauteur:3.27,
    mur:lait,bois:turquoise,store:0x70b6b0,tuiles:null })
  a.repere(8.81,1.11,41.61,ouest,() => {
    loge(a,3,2.45,2.72,3.25,sable,false)
    treille(a,1.48,2.86,0,2.72,1.95,434)
  })
  maison(a,{ x:13.32,y:1.11,z:41.6,l:7.35,p:2.61,etages:1,hauteur:2.935,
    mur:craie,bois:cobalt,colonnes:3,tuiles:null })
  bosquet(a,16.91,-2.16,38.64,6.58,70,true)

  socle(a,5.11,18.68,46.56,55.18,-.89)
  maison(a,{ x:11.31,y:-.89,z:51.19,l:5.99,p:6.11,angle:ouest-.084,mur:0xf3a07e,
    bois:bleu,tuiles:true,galerie:4.48,jardin:818 })
  bosquet(a,16.53,-.89,52.74,5.67,621)
}

// Les dernières demeures regardent le quai en travers de la rue principale.
// Elles avancent sur l'eau côté départ et s'écartent au bout de la course.
function retours(a) {
  socle(a,1.06,18.67,-36.52,-22.6,-3.21)
  maison(a,{ x:5.71,y:-3.21,z:-28.28,l:7.82,p:5.22,angle:.09,mur:craie,
    bois:cobalt,tuiles:true,galerie:5.64,jardin:847,store:corail })
  maison(a,{ x:13.84,y:-3.21,z:-31.14,l:7.01,p:7.1,angle:ouest+.05,
    etages:3,mur:miel,bois:mousse,cheminee:true,detail:false })
  bosquet(a,4.03,-3.21,-33.95,6.84,40,true)

  socle(a,7.27,18.67,55.18,61.78,-3.81)
  escalier(a,9.17,-3.81,61.71,Math.PI,2.02,6.53,2.92)
  maison(a,{ x:14.12,y:-3.81,z:58.56,l:5.07,p:5.42,mur:craie,bois:turquoise,
    etages:2,store:lin })
  socle(a,1.08,18.76,61.78,69.15,-6.17)
  maison(a,{ x:5.95,y:-6.17,z:65.36,l:6.58,p:5.66,angle:Math.PI-.07,
    etages:1,mur:sable,bois:mousse,tuiles:true })
  maison(a,{ x:13.54,y:-6.17,z:65.49,l:6.31,p:5.89,angle:Math.PI,etages:2,
    mur:lait,bois:turquoise })
  bosquet(a,9.96,-6.17,67.48,5.33,77,true)
}

function parvis(a) {
  // Le clocher est décalé dans la pente, au bout de la montée latérale.
  socle(a,18.65,29.24,-12.43,1.48,3.98,0xe4b78d)
  maison(a,{ x:23.51,y:3.98,z:-5.03,l:7.69,p:6.76,angle:ouest+.086,
    mur:craie,bois:turquoise,tuiles:true,detail:false })
  bosquet(a,20.44,3.98,-10.98,5.02,8,true)
  socle(a,18.65,29.11,1.48,19.92,4.06)
  maison(a,{ x:23.11,y:4.06,z:6.29,l:7.84,p:6.22,
    mur:0xffe6cc,bois:mousse,detail:false,etages:1,cheminee:true })
  clocher(a,23.71,4.06,15.84,ouest+.105)
  bosquet(a,20.49,4.06,14.61,5.09,12,true)
  escalier(a,27.61,4.06,4.32,0,1.96,7.17,3.41)
  socle(a,25.89,29.23,11.49,19.56,7.47)
  bosquet(a,27.20,7.47,17.74,4.66,14,true)
}

// La densité et les hauteurs suivent la crête. Les rues restent ouvertes
// entre les maisons, avec des décrochements successifs jusqu'aux deux caps.
function coteau(a, rang, z1, z2, graine) {
  const hasard = semis(graine)
  const murs = [lait,sable,0xffd290,craie,0xeaa18a,lait,craie]
  const bois = [cobalt,turquoise,mousse,bleu]
  const limite = [29.26,40.56,54.89][rang]
  let i = 0
  for (let z = z1; z < z2-1; ++i) {
    const d = Math.min(z2-z,10.6+hasard()*4.1)
    const prochain = z2-z-d < 8 ? z2 : z+d
    const centre = (z+prochain)/2
    const haut = Math.exp(-Math.pow((centre-10)/44,2))
    const bord = [18.57,29.07,40.31][rang] + (hasard()-.5)*.24
    const recul = Math.min(1.81,Math.max(0,Math.abs(centre-18)-36)*.072)
    const x = bord+(rang===0 ? recul : 0)
    const largeur = limite-x
    const y = -5.8+rang*1.14+haut*(9.6+rang*2.35)+hasard()*1.41
    socle(a,x,limite,z,prochain,y,0xe5bd9d)
    const l = Math.min(7.31+hasard()*1.91,prochain-z-1.6)
    const p = Math.min(5.32 + hasard()*2.75, largeur-2.03)
    const angle = ouest+(hasard()-.5)*.33
    const graineMaison = graine+i
    maison(a,{ x:x+largeur*.53,y,z:centre+.39,angle,l,p,etages:1+Math.floor(hasard()*2.55),
      mur:murs[graineMaison%murs.length],bois:bois[i%4],detail:false,
      tuiles:i%3!==1,cheminee:i%3===0 })
    if (i%3!==2) bosquet(a,x+1.56,y,z+.98,4.7+hasard()*3.7,graineMaison,i%2===0)
    z = prochain
  }
}

export function batirVillage(scene) {
  const quartier = chantier(scene)
  quartier('Les piles de la chaussée',soubassements)
  quartier('La criée et les embarcadères',embarcaderes)
  quartier('Les loges du marché',marche)
  quartier('La descente à la crique',crique)
  quartier('Les séchoirs',sechoirs)
  quartier('Les deux pointes du port',retours)
  quartier('Le parvis',parvis)
  quartier('Les ruelles hautes',a => {
    coteau(a,0,-54,-12.43,78)
    coteau(a,0,19.92,91,31)
  })
  quartier('Les deux crêtes',a => {
    coteau(a,1,-64,106,177)
    coteau(a,2,-59,99,652)
  },false)
}
