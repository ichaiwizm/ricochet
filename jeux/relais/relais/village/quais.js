import { arcade, maison, loge, pergola, lait, craie, sable, miel, rose, mousse, turquoise } from './maisons.js'
import { treille } from './treilles.js'

const ouest = -Math.PI / 2
const est = Math.PI / 2
const eau = -9, bas = eau - 1.27, quai = -7.84

// Soubassement taillé dans la pierre. Le remblai se fonce près de l'eau.
export function socle(a, x1, x2, z1, z2, y, mur = 0xe7c6a9) {
  const x = (x1+x2)/2, z = (z1+z2)/2
  const l = x2-x1, p = z2-z1
  a.dalle(x,bas,z,l,y-.2-bas,p,mur,.29,0x927c78)
  a.dalle(x,bas,z,l+.095,eau-bas+.32,p+.095,0x887879,.30,0x4e6768)
  a.dalle(x,y-.22,z,l+.126,.22,p+.126,0xffe3c2,.24)
}

// L'origine est au pied de la volée, axe local +Z vers le haut.
export function escalier(a, x, y, z, angle, l, d, h) {
  const n = Math.ceil(h/.18)
  const giron = d/n
  a.repere(x,y,z,angle,() => {
    for (let i = 0; i < n; ++i) {
      const haut = h*(i+1)/n
      const centre = giron*(i+.5)
      a.dalle(0,-.06,centre,l,haut+.01,giron,0xd7b196)
      a.dalle(0,haut-.05,centre-.014,l,.05,giron+.028,i%3 ? 0xffe6c6 : 0xf3d2ad,.014)
    }
    for (const sens of [-1,1]) {
      a.repere(sens*l/2-.117,0,0,est,() => {
        a.profil([[-d,-.09],[0,-.09],[0,.54],[-d,h+.54]],0,.234,craie)
        a.profil([[-d,h+.54],[0,.54],[0,.64],[-d,h+.64]],-.022,.278,0xefbb8d)
      })
    }
  })
}

function piles(a, debut, fin, n) {
  const d = fin-debut, z = (debut+fin)*.5
  const pas = (d-.32)/n
  a.dalle(0,bas,z,5.81,-1.37-bas,d-.26,0xb09280,.19,0x696875)
  a.dalle(0,-1.51,z,9.12,.31,d,0xeccba8,.035)
  for (const sens of [-1,1]) {
    a.repere(sens*4.44,0,z,sens*est,() => {
      for (let i = 0; i < n; ++i) {
        const x = (i+.5-n/2)*pas
        a.repere(x,-8.01,0,0,() => {
          arcade(a,pas,3.83,6.51,1.66,0xe3c4a4,false)
          a.dalle(0,-.04,-1.5,pas*.58,3.07,.08,i%3 ? 0x395265 : 0x795b54)
          a.dalle(0,2.38,-1.43,pas*.58,.17,.07,0x1d3c54)
        })
      }
      a.dalle(0,bas,-.82,d-.21,-7.95-bas,1.88,0xb19a89,.064,0x6a6b75)
      a.dalle(0,-8.99,-.82,d-.2,.32,1.94,0x837b79,.07)
    })
    // Les deux culées s'arrêtent à l'aplomb du joint du saut.
    const bout = z+sens*(d/2-.36)
    a.dalle(0,bas,bout,8.94,-1.48-bas,.69,0xe7c9a7,.12,0x937e76)
    for (const x of [-3.88,-1.28,1.28,3.88]) {
      a.dalle(x,bas,bout,1.03,-1.48-bas,.72,0xf5d9b6,.048,0x9d8b7e)
      a.dalle(x,-2.16,bout,1.19,.25,.72,0xfde5c6,.054)
    }
  }
}

export function soubassements(a) {
  piles(a,-20,33.84,12)
  piles(a,35.66,55,4)
}

function ponton(a,x,z,l,d) {
  a.repere(x,quai-.28,z,ouest,() => {
    const n = Math.ceil(d/.33)
    const bois = [0xcb9162,0xd29b68,0xe2af77,0xc38963]
    for (let i = 0; i < n; ++i)
      a.dalle(0,-.124,(i+.5)*d/n,l,.124,d/n-.014,bois[(i*3)%4],.03)
    for (const sens of [-1,1]) {
      const u = sens * (l*.5-.16)
      a.dalle(u,-.28,d*.5,.17,.18,d,0x785145)
      const n = Math.ceil(d/2.95)
      for (let i = 0; i <= n; ++i) {
        const v = .26+(d-.52)*i/n
        a.brin([u,-2.55,v],[u,.39,v],.119,0x795447,.124,7)
        a.brin([u,.32,v],[u,.43,v],.136,0xe1b589,.136,7)
      }
    }
  })
}

export function embarcaderes(a) {
  // Remise et séchoir à l'abri du premier retournement.
  socle(a,-13.1,-4.83,-20.4,-5.7,quai)
  maison(a,{ x:-8.32,y:quai,z:-15.8,l:6.25,p:5.72,angle:est,etages:1,mur:sable,bois:turquoise })
  pergola(a,-8.18,quai+2.91,-15.75,4.4,4.94,2.14)
  maison(a,{ x:-9.75,y:quai,z:-9.56,l:5.2,p:4.83,angle:0,mur:craie,bois:mousse,tuiles:true })
  ponton(a,-12.97,-13.25,2.1,5.52)

  // Escalier sur le flanc de la halle aux filets.
  socle(a,-14.38,-4.84,1.86,13.18,quai)
  socle(a,-10.65,-4.87,2.17,8.92,-4.93,0xf2d3a8)
  escalier(a,-11.43,quai,10.36,est,2.03,5.38,2.91)
  socle(a,-6.14,-4.84,8.87,11.58,-4.93)
  maison(a,{ x:-7.68,y:-4.93,z:5.38,l:4.98,p:4.76,angle:ouest,etages:1,mur:lait,bois:turquoise })
  a.repere(-13.61,quai,5.58,ouest,() => loge(a,2,3.09,2.8,2.96,craie,false))
  ponton(a,-14.18,8.74,2.03,4.5)

  // L'îlot ocre laisse libre le bras de mer dans l'axe du passage entre toits.
  socle(a,-15.73,-4.87,17.73,28.76,quai)
  maison(a,{ x:-8.27,y:quai,z:20.9,l:5.2,p:5.18,angle:est,mur:miel,bois:turquoise })
  maison(a,{ x:-10.16,y:quai,z:25.85,l:6.71,p:4.15,angle:0,etages:1,mur:craie,store:0xeb8050 })
  a.repere(-12.31,quai+2.91,23.9,0,() => pergola(a,1.8,0,1.67,4.8,2.96,2.21))
  treille(a,-10.58,quai+5.23,27.08,4.09,1.55,736,false)
  ponton(a,-15.54,21.28,1.98,3.18)

  socle(a,-12.43,-4.88,40.86,54.44,quai)
  maison(a,{ x:-8.86,y:quai,z:44.57,l:5.29,p:5.73,angle:Math.PI,etages:1,mur:rose,tuiles:true })
  maison(a,{ x:-8.08,y:quai,z:50.83,l:5.83,p:5.87,angle:est,mur:craie,bois:mousse })
  ponton(a,-12.3,47.79,2.57,6.48)
}
