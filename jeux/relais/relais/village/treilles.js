import { semis } from './taille.js'

const vert = [0x45723d, 0x658033, 0x698c48, 0x84a344, 0x9ca740]
const rose = [0xb3225b, 0xd42169, 0xef3879, 0xff5684, 0xff7792]

// Lobes irréguliers. Le haut attrape le soleil, les tiges restent dans l'ombre.
function touffe(a, hasard, x, y, z, l, h, p, tons, n = 5) {
  const biais = (hasard() - .5) * .7
  const haut = [x + biais*l, y + h, z + p * .1]
  const bas = [x - biais*l, y - h, z - p * .17]
  const contour = []
  for (let i = 0; i < n; ++i) {
    const t = i * Math.PI * 2 / n + biais
    const r = .8 + hasard() * .33
    contour.push([x + Math.sin(t)*r*l, y + (hasard() - .47)*.45*h, z + Math.cos(t)*r*p])
  }
  for (let i = 0; i < n; ++i) {
    const b = contour[i], c = contour[(i + 1) % n]
    a.face([b, c, haut], tons[2 + Math.floor(hasard()*3)])
    a.face([c, b, bas], tons[Math.floor(hasard()*3)])
  }
}

// Trois bractées pliées autour du même point d'attache.
function fleur(a, hasard, x, y, z, r) {
  const coeur = [x, y, z]
  const t = hasard() * 2
  for (let i = 0; i < 3; ++i) {
    const angle = t + i * Math.PI * 2 / 3, c = Math.cos(angle), s = Math.sin(angle)
    const pointe = [x + r*c, y + r*s, z + r*.37]
    const gauche = [x + r*(c*.53-s*.46), y + r*(s*.53+c*.46), z + r*.66]
    const droite = [x + r*(c*.53+s*.46), y + r*(s*.53-c*.46), z + r*.56]
    a.face([coeur, droite, pointe], rose[2 + (i % 2)])
    a.face([coeur, pointe, gauche], rose[3 + (i % 2)])
  }
}

export function treille(a, x, y, z, largeur, chute, graine, fleurie = true) {
  const hasard = semis(graine)
  const branches = Math.max(3, Math.round(largeur / .43))
  const tige = i => [x - largeur*.5 + largeur*i/branches, y + .09*Math.sin(i*1.1), z+.18]
  for (let i = 0; i <= branches; ++i) {
    const debut = tige(i)
    if (i) a.brin(tige(i-1), debut, .048, 0x6a4830)
    if (i%3 === 1) a.brin([debut[0]-.08,y-.17,z-.25],debut,.063,0x735233,.04)
    const longueur = chute * (i === 1 ? 1 : .08 + .69*Math.pow(hasard(), 2))
    const brassees = Math.ceil(longueur / .22)
    let [u, v, w] = debut
    for (let j = 0; j <= brassees; ++j) {
      const t = j / brassees
      const r = (.33 + hasard()*.13) * (1 - .72*t)
      const point = [debut[0] + .14*Math.sin(i+t*5), debut[1] - t*longueur, z + .26 + .10*hasard()]
      if (j) a.brin([u,v,w], point, .021, 0x526132, .015, 4)
      u = point[0]
      v = point[1]
      w = point[2]
      touffe(a, hasard, u, v, w, r, r*1.24, r*.8, vert)
      for (let k = 0; k < 4; ++k) {
        const du = (hasard() - .5)*2*r, dv = (hasard() - .5)*2*r
        const fleuri = fleurie && hasard() > (j === 0 ? .12 : .42)
        const rayon = r * (.22 + .34*hasard())
        const profondeur = w + r*(.53 + .22*hasard())
        touffe(a, hasard, u+du, v+dv, profondeur, rayon, rayon*1.33, rayon, fleuri ? rose : vert, 4)
        if (fleuri) fleur(a, hasard, u+du, v+dv, profondeur+rayon, rayon*.86)
      }
    }
  }
}

const pin = [0x224e49,0x346443,0x4c7b49,0x719048,0x94aa56]
const cypres = [0x214742,0x2d594a,0x336d54,0x42794f,0x58874b]

export function bosquet(a, x, y, z, hauteur, graine, elance = false) {
  const hasard = semis(graine)
  const h = hauteur
  const fourche = [x + h*.036, y + h*.46, z + h*.045]
  a.brin([x,y-.08,z], fourche, h*.052, 0x685143, h*.032, 6)
  if (elance) {
    for (let i = 0; i < 4; ++i) {
      const r = h * (.145 - .025*i)
      touffe(a, hasard, fourche[0], y + h*(.39 + .153*i), fourche[2]+i*.05, r, h*.23, r, cypres, 6)
    }
  } else {
    for (let i = 0; i < 6; ++i) {
      const t = i*2.39
      const r = (.26 + hasard()*.11)*h
      const point = [fourche[0]+r*Math.cos(t), y + (.58 + i*.047)*h, fourche[2]+r*Math.sin(t)]
      a.brin(fourche, point, h*.026, 0x705543, h*.014)
      touffe(a, hasard, ...point, h*.32, h*.16, h*.27, pin, 9)
      for (let j=0;j<7;j++) {
        const cap=j*2.41, rayon=h*(.12+hasard()*.16)
        touffe(a,hasard,point[0]+rayon*Math.cos(cap),point[1]+h*(hasard()*.17-.05),
          point[2]+rayon*Math.sin(cap),h*(.06+.09*hasard()),h*.09,h*.12,pin,7)
      }
    }
    touffe(a, hasard, fourche[0], y+h*.9, fourche[2], h*.32, h*.15, h*.3, pin, 10)
  }
}
