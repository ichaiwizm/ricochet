import { treille } from './treilles.js'

export const craie = 0xffefd7, miel = 0xf6be74, rose = 0xe58971, sable = 0xf4d4a0, lait = 0xfff6e8
export const cobalt = 0x315e9d, turquoise = 0x338b92, mousse = 0x55836f, bleu = 0x244472
const pierre = 0xffe6c1, ombre = 0xc4997a, fer = 0x284372
const argiles = [0xc75e3b,0xef8753,0xda7248,0xe27545,0xf29762]
const quart = Math.PI / 2

// Le bord de l'ouverture est un tableau à quatre pans. La vitre est en
// retrait des volets et son reflet est incliné sur chaque baie.
function baie(a, x, y, largeur, h, peinture, detail, porte = false) {
  const r = largeur / 2
  const lumiere = Math.cos(5.41*x + y*4.86 + .24*h)
  const fond = porte ? peinture : lumiere > .63 ? 0x785545 : lumiere < -.42 ? 0x1f314c : 0x3c6171
  const b = porte ? .105 : .078
  const cadre = (w, v, t, z) => [[x-w,v,z],[x+w,v,z],[x+w,t,z],[x-w,t,z]]
  const dedans = cadre(r, y, y+h, porte ? .041 : .014)
  const dehors = cadre(r+b, y-b, y+h+b, .095)
  a.face(dedans, fond, porte ? bleu : 0x43698a)
  for (let i = 0; i < 4; ++i) {
    const j = (i+1)%4
    a.face([dedans[i], dehors[i], dehors[j], dedans[j]], i === 2 ? ombre : pierre)
  }
  if (!porte) {
    // Les pièces à l'ombre ne renvoient que le haut du ciel.
    if (lumiere > -.42) {
      const reflet = lumiere > .63 ? 0xf4c184 : 0x86b9c3
      const haut = y + h*(.64+.16*lumiere)
      const pente = h*(.05+.095*Math.sin(3*x+y))
      const epaisseur = h*(.042+.038*lumiere)
      a.face([[x-r*.94,haut+pente,.022],[x+r*.94,haut-pente,.022],
        [x+r*.94,haut-pente+epaisseur,.022],[x-r*.94,haut+pente+epaisseur,.022]],reflet)
    }
    a.dalle(x,y,.031,.042,h,.033,pierre)
    a.dalle(x,y+h*.58,.039,largeur,.043,.039,pierre)
  }
  if (!detail) {
    // De loin, garder la couleur des battants sans leurs ferrures.
    if (!porte) for (const sens of [-1,1]) {
      const centre = x + sens*(1.44*r+b)
      const u = centre-r*.39, v = centre+r*.39
      a.face([[u,y,.037],[v,y,.037],[v,y+h,.037],[u,y+h,.037]],peinture)
    }
    return
  }
  const arriere = cadre(r+b, y-b, y+h+b, 0)
  for (let i = 0; i < 4; ++i) {
    const j = (i+1)%4
    a.face([arriere[i], arriere[j], dehors[j], dehors[i]], pierre)
  }
  a.dalle(x, y-.104, .082, largeur+.32, .109, .315, pierre, .03)
  if (porte) {
    for (let i = -2; i <= 2; ++i)
      a.dalle(x+i*largeur*.19, y+.06, .05, largeur*.164, h*.71, .039, peinture)
    a.dalle(x, y+h*.77, .05, largeur, .11, .073, bleu)
    a.dalle(x, y+h*.779+.08, .053, largeur*.84, h*.139, .04, 0x293d54)
    a.dalle(x-r*.69, y+.86, .093, .05, .24, .056, 0xe7ab5e, .016)
    return
  }
  a.face([[x-r,y+h*.35,.026],[x+r,y+h*.65,.026],[x+r,y+h*.88,.026],[x-r,y+h*.6,.026]], 0x4c7798)
  a.dalle(x, y, .039, .048, h, .048, peinture)
  a.dalle(x, y+h*.62, .037, largeur, .044, .044, peinture)
  for (const sens of [-1,1]) {
    const w = r*.9
    const ouverture = .12 + .25*(1+Math.sin(2.4*x + y + sens))
    a.repere(x+sens*(r+b), y, .114, -sens*ouverture, () => {
      a.dalle(sens*w*.5, 0, 0, w, h, .058, peinture, .013)
      for (let i = 0; i < 3; ++i) {
        a.dalle(sens*w*.5, [.095,.47,.839][i]*h, .038, w*.91, .062, .046, peinture)
      }
      a.dalle(sens*w*.82, h*.44, .047, .035, .126, .047, bleu)
    })
  }
}

// Toile tendue entre le mur et deux bras. Chaque lé a un ourlet festonné.
export function banne(a, x, y, largeur, accent = 0xed7741, avance = 1.29) {
  const n = Math.round(largeur/.37) | 1
  const pas = largeur / n
  const bord = y - avance*.36, porte = avance * .97
  for (let i = 0; i < n; ++i) {
    const u = x-largeur*.5 + i*pas, v = u + pas
    const teinte = i%2 ? 0xffecc5 : accent
    const toile = (z, h, f, k) => {
      a.face([[u,h,z],[u,k,f],[v,k,f],[v,h,z]], teinte)
      a.face([[u,h-.035,z],[v,h-.035,z],[v,k-.035,f],[u,k-.035,f]], teinte)
      if (i===0) a.face([[u,h,z],[u,h-.035,z],[u,k-.035,f],[u,k,f]], teinte)
      if (i===n-1) a.face([[v,h,z],[v,k,f],[v,k-.035,f],[v,h-.035,z]], teinte)
    }
    toile(.08, y, avance*.6, y-avance*.16)
    toile(avance*.6, y-avance*.16, avance, bord)
    a.profil([[u,bord-.13],[u+pas*.23,bord-.21],[v-pas*.23,bord-.21],[v,bord-.13],
      [v,bord],[u,bord]], avance-.032, .036, teinte)
  }
  a.dalle(x, y-.07, .09, largeur+.12, .105, .18, pierre, .038)
  a.brin([x-largeur/2,bord-.038,porte],[x+largeur/2,bord-.038,porte],.036,fer)
  for (const signe of [-1,1]) {
    const u = x + signe * (largeur*.5 - .14)
    a.brin([u,y-1.08,.04],[u,bord-.058,porte],.035,fer)
  }
}

function rambarde(a, x, y, z, l, p) {
  const n = Math.ceil(l/.34)
  for (let i = 0; i <= n; ++i) {
    const b = i === 0 || i === n ? .072 : .029
    a.dalle(x-l/2+i*l/n,y,z,b,.89,b,fer)
  }
  for (const h of [.16,.83]) {
    a.dalle(x,y+h,z,l+.075,.055,.071,fer)
    if (p > 0) for (const signe of [-1,1])
      a.dalle(x+signe*l/2,y+h,z-p/2,.055,.055,p,fer)
  }
}

export function pergola(a, x, y, z, l, p, h = 2.57) {
  for (const u of [-l*.48,l*.48]) {
    for (const v of [-p*.45,p*.45]) a.dalle(x+u,y,z+v,.15,h,.15,0x876349,.022)
    a.dalle(x+u,y+h-.17,z,.18,.17,p+.22,0x996145)
  }
  const n = Math.ceil(p/.4)
  for (let i = 0; i <= n; ++i)
    a.dalle(x,y+h,z+p*(i/n-.5),l+.4,.12,.17,0xb38154)
}

function balcon(a, x, y, l, fleur) {
  a.dalle(x,y-.22,.515,l,.19,1.08,pierre,.064)
  for (const u of [-.38,.38]) a.brin([x+l*u,y-.74,.03],[x+l*u,y-.21,.79],.094,ombre,.077,4)
  rambarde(a,x,y-.03,.993,l-.18,.97)
  if (fleur) treille(a,x+l*.27,y+.63,1,l*.42,1.26,fleur)
}

export function arcade(a, l, naissance, h, epaisseur, mur = craie, detail = true) {
  const pilier = Math.min(.25, l*.127)
  const r = l*.5 - pilier
  for (const sens of [-1,1]) {
    const x = sens * (r + pilier/2)
    a.dalle(x,0,-epaisseur*.5,pilier,h,epaisseur,mur)
    if (detail) {
      a.dalle(x,0,-epaisseur*.5,pilier+.085,.28,epaisseur+.135,pierre,.03)
      a.dalle(x,naissance-.11,-epaisseur*.5,pilier+.068,.13,epaisseur+.096,pierre,.018)
    }
  }
  if (detail) {
    const clef = naissance + r
    a.profil([[-.082,clef-.043],[.082,clef-.043],[.142,clef+.179],[-.142,clef+.179]],
      .003,.094,0xffdb9e)
  }
  const n = detail ? 14 : 8
  const arc = (i, rayon) => [Math.cos(Math.PI*i/n)*rayon, naissance + Math.sin(Math.PI*i/n)*rayon]
  for (let i = 0; i < n; ++i) {
    const [u,v] = arc(i, r), [s,t] = arc(i+1, r)
    a.profil([[s,t],[u,v],[u,h],[s,h]],-epaisseur,epaisseur,mur,0xe8c39b)
    if (detail) a.profil([[u,v],arc(i,r+.116),arc(i+1,r+.116),[s,t]],-.006,.048,
      i%3 ? pierre : 0xffedcd)
  }
}

// Quatre pans, des arêtiers aux bouts et un faîtage. Les canaux de terre
// cuite ont du relief sur les maisons proches du passage.
function couverture(a, l, p, h, detail) {
  const x = l*.5 + .21, z = p*.5 + .21, f = Math.max(.23,x - z*.78)
  const haut = h + Math.min(1.37,Math.min(x,z)*.4)
  a.dalle(0,h-.136,0,x*2,.14,z*2,0xb85b3c,.024)
  const coins = [[-x,h,z],[x,h,z],[x,h,-z],[-x,h,-z]]
  const sommets = [[-f,haut,0],[f,haut,0],[f,haut,0],[-f,haut,0]]
  for (let i = 0; i < 4; ++i) {
    const j = (i+1)%4
    const b = coins[i], c = coins[j], t = sommets[i], u = sommets[j]
    a.face(i%2 ? [b,c,t] : [b,c,u,t], i%2 ? 0xb85134 : 0xcd5f3b)
    a.brin(b,t,.092,0xeb8451,.084,6)
    if (!detail) continue
    const n = Math.ceil((i%2 ? z : x)*7.3)
    const interpole = (v, w, s) => v.map((coord,k) => coord + (w[k] - coord)*s)
    for (let k = 1; k < n; ++k) {
      const origine = interpole(b,c,k/n)
      const sommet = interpole(t,u,k/n)
      const cible = interpole(sommet,origine,.04 + Math.abs(k/n-.5)*.24)
      a.brin(origine, cible, .075, argiles[(k*3+i)%argiles.length], .045, 4)
    }
  }
  a.brin(sommets[0],sommets[1],.112,0xed8751,.112,6)
}

function terrasse(a, l, p, h, mur, mainCourante) {
  for (const sens of [-1,1]) {
    a.dalle(sens*(l*.5-.103), h, 0, .206, .56, p, mur, .025)
    a.dalle(sens*(l*.5-.103), h+.56, 0, .25, .085, p+.03, pierre, .026)
    if (sens > 0 && mainCourante) {
      a.dalle(0,h,p*.5-.103,l-.4,.16,.206,mur)
      rambarde(a,0,h+.16,p*.5-.103,l-.42,0)
    } else {
      a.dalle(0,h,sens*(p*.5-.103),l-.406,.56,.206,mur)
      a.dalle(0,h+.56,sens*(p*.5-.103),l-.436,.085,.25,pierre)
    }
  }
}

export function maison(a, {
  x,y,z,l,p,angle=-quart,etages=2,mur=craie,bois=cobalt,hauteur=2.91,
  tuiles=false,store=0,galerie=0,jardin=0,detail=true,cheminee=false,colonnes=0
}) {
  const h = etages*hauteur
  a.repere(x,y,z,angle,() => {
    a.dalle(0,0,0,l,h,p,mur,.077, mur === lait || mur === craie ? 0xe9cebb : null)
    a.dalle(0,0,0,l+.072,.31,p+.072,0xd3ab8b,.086)
    a.dalle(0,h-.27,0,l+.16,.162,p+.16,pierre,.078)
    if (tuiles) couverture(a,l,p,h,detail)
    else if (tuiles !== null) terrasse(a,l,p,h,mur,detail && jardin > 0)

    if (cheminee) {
      const u = l*.24, v = -p*.24, hauteur = tuiles ? 1.63 : 1.18
      a.dalle(u,h,v,.58,hauteur,.55,mur,.039)
      a.dalle(u,h+hauteur,v,.69,.15,.65,0xd46e46,.055)
      a.dalle(u,h+hauteur+.15,v,.32,.29,.32,0xad5940,.061)
    }

    function rangee(largeur, devant, soin) {
      const n = devant && colonnes ? colonnes : Math.max(1,Math.floor(largeur/2.09))
      const pas = largeur/n
      const entree = Math.floor(n*.5)
      for (let niveau = 0; niveau < etages; ++niveau) {
        const sol = niveau*hauteur
        for (let i = 0; i < n; ++i) {
          const u = pas*(i+.5) - largeur*.5
          const porte = devant && (niveau===0 && i===entree ||
            niveau===1 && galerie && Math.abs(u)<galerie*.47)
          baie(a,u,sol + (porte ? .12 : .8),porte ? 1.02 : Math.min(.82,pas*.38),
            porte ? 2.11 : 1.38,bois,soin,porte)
        }
      }
      if (!devant) return
      if (store) banne(a,0,hauteur-.31,l*.88,store)
      if (galerie && etages > 1) balcon(a,0,hauteur,galerie,jardin)
      if (jardin && !galerie) treille(a,l*.16,h+(tuiles ? -.36 : .53),.08,l*.49,1.93,jardin)
    }
    a.repere(0,0,p/2,0,() => rangee(l,true,detail))
    for (const sens of [-1,1])
      a.repere(sens*l/2,0,0,sens*quart,() => rangee(p,false,detail && p<7.5))
    a.repere(0,0,-p/2,Math.PI,() => rangee(l,false,false))
  })
}

// Les côtés de la loge donnent sur les rues. Le jour traverse les arcades
// et la terrasse déborde légèrement en avant du mur.
export function loge(a, n, pas, h, p, mur = lait, ouvert = true) {
  const l = n * pas
  const naissance = h-pas*.5-.16
  a.dalle(0,-.2,-p/2,l+.22,.22,p+.28,pierre,.06)
  for (let i = 0; i < n; ++i) {
    a.repere((i+.5-n/2)*pas,0,0,0,() => arcade(a,pas,naissance,h,.48,mur))
  }
  for (const sens of [-1,1]) {
    a.repere(sens*l/2,0,-p/2-.24,sens*quart,() =>
      arcade(a,p-.48,naissance,h,.46,mur))
  }
  a.dalle(0,h,-p/2,l+.26,.215,p+.35,pierre,.077)
  if (ouvert) {
    a.dalle(0,h+.215,-.097,l,.17,.27,mur,.046)
    rambarde(a,0,h+.385,-.097,l-.16,p-.15)
  }
}

export function clocher(a, x, y, z, angle) {
  a.repere(x,y,z,angle,() => {
    const h = 7.65, mur = 0xffe6ba
    a.dalle(0,0,0,3.54,h,3.54,mur,.132,0xeab893)
    a.dalle(0,0,0,3.88,.63,3.88,pierre,.117)
    a.dalle(0,h-.51,0,3.77,.16,3.77,pierre,.102)
    a.dalle(0,h-.35,0,3.96,.35,3.96,mur,.102)
    for (let i = 0; i < 4; ++i) {
      a.repere(0,0,0,i*quart,() => {
        for (const signe of [-1,1]) {
          a.dalle(signe*1.52,.62,1.79,.187,h-1.11,.16,pierre,.044)
          a.repere(signe*.48,0,1.77,0,() => baie(a,0,4.14,.42,1.66,bleu,false))
        }
        a.repere(0,h,1.57,0,() => arcade(a,3.14,1.38,3.05,.48,craie))
      })
    }
    a.dalle(0,h+3.05,0,3.49,.18,3.49,pierre,.044)
    couverture(a,3.43,3.43,h+3.355,true)
    a.dalle(0,h+4.08,0,.49,.42,.49,pierre,.105)
    a.brin([0,h+4.5,0],[0,h+5.33,0],.22,0x366978,.026,8)
  })
}
