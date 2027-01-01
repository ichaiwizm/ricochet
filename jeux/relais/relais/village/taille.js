import * as THREE from 'three'

// Chaque face possède ses propres sommets aux arêtes franches. Les couleurs
// linéaires d'un même enduit sont partagées entre tous les quartiers.
export function chantier(scene) {
  const village = new THREE.Group()
  village.name = 'Les loges du port'
  scene.add(village)
  const materiau = new THREE.MeshLambertMaterial({ vertexColors: true })
  const palette = new Map()
  function teinte(code) {
    if (!palette.has(code)) palette.set(code, new THREE.Color(code))
    return palette.get(code)
  }

  return function quartier(nom, construire, ombre = true) {
    const positions = [], couleurs = [], indices = []
    let ox = 0, oy = 0, oz = 0, cos = 1, sin = 0

    // +Z sort de la façade. Un quart de tour négatif donne sur le large.
    function repere(x, y, z, angle, tracer) {
      const px = ox, py = oy, pz = oz, c = cos, s = sin
      ox = px + c * x + s * z
      oy = py + y
      oz = pz - s * x + c * z
      cos = c * Math.cos(angle) - s * Math.sin(angle)
      sin = s * Math.cos(angle) + c * Math.sin(angle)
      tracer()
      ox = px
      oy = py
      oz = pz
      cos = c
      sin = s
    }

    // Polygone convexe orienté, éventail indexé. Option de teinte en pied
    // pour les parois qui remontent depuis l'eau ou bordent une ruelle.
    function face(points, code, bas) {
      const depart = positions.length / 3
      const couleur = teinte(code)
      for (let i = 0; i < points.length; ++i) {
        const [x, y, z] = points[i]
        positions.push(ox + cos * x + sin * z, oy + y, oz - sin * x + cos * z)
        const c = bas && i < 2 ? teinte(bas) : couleur
        couleurs.push(c.r, c.g, c.b)
        if (i > 1) indices.push(depart, depart + i - 1, depart + i)
      }
    }

    function dalle(x, y, z, l, h, p, couleur, biais = 0, bas = null) {
      const a = x - l / 2, b = x + l / 2, d = z - p / 2, f = z + p / 2
      const r = Math.min(biais, l * .42, p * .42)
      const contour = r > 0
        ? [[a+r,f],[b-r,f],[b,f-r],[b,d+r],[b-r,d],[a+r,d],[a,d+r],[a,f-r]]
        : [[a,f],[b,f],[b,d],[a,d]]
      const pied = contour.map(([u, v]) => [u, y, v])
      const haut = contour.map(([u, v]) => [u, y + h, v])
      for (let i = 0; i < contour.length; ++i) {
        const j = (i + 1) % contour.length
        face([pied[i], pied[j], haut[j], haut[i]], couleur, bas)
      }
      face(haut, couleur)
      face(pied.reverse(), bas || couleur)
    }

    // Extrusion d'une section convexe dans le plan de la façade, sens direct.
    function profil(points, z, epaisseur, couleur, chant = couleur) {
      const dos = points.map(([x, y]) => [x, y, z])
      const devant = points.map(([x, y]) => [x, y, z + epaisseur])
      face(devant, couleur)
      for (let i = 0; i < points.length; ++i) {
        const j = (i + 1) % points.length
        face([dos[i], dos[j], devant[j], devant[i]], chant)
      }
      face(dos.reverse(), couleur)
    }

    // Petite poutre ou tige tronconique, dans une direction quelconque.
    function brin(de, vers, r, couleur, fin = r, n = 5) {
      const dx = vers[0] - de[0], dy = vers[1] - de[1], dz = vers[2] - de[2]
      const l = Math.hypot(dx, dy, dz)
      if (l < 1e-6) return
      const h = Math.hypot(dx, dz)
      const ux = h > 1e-6 ? -dz / h : 1, uz = h > 1e-6 ? dx / h : 0
      const vx = dy * uz / l, vy = (dz * ux - dx * uz) / l, vz = -dy * ux / l
      const base = [], bout = []
      for (let i = 0; i < n; ++i) {
        const a = Math.PI * 2 * i / n, c = Math.cos(a), s = Math.sin(a)
        const x = c * ux + s * vx, y = s * vy, z = c * uz + s * vz
        base.push([de[0] + r*x, de[1] + r*y, de[2] + r*z])
        bout.push([vers[0] + fin*x, vers[1] + fin*y, vers[2] + fin*z])
      }
      for (let i = 0; i < n; ++i) {
        const j = (i + 1) % n
        face([base[i], base[j], bout[j], bout[i]], couleur)
      }
      face(bout, couleur)
      face(base.reverse(), couleur)
    }

    construire({ repere, face, dalle, profil, brin })
    const geo = new THREE.BufferGeometry()
    geo.setIndex(indices)
    geo.setAttribute('position', new THREE.Float32BufferAttribute(positions, 3))
    geo.setAttribute('color', new THREE.Float32BufferAttribute(couleurs, 3))
    geo.computeVertexNormals()
    const bloc = new THREE.Mesh(geo, materiau)
    bloc.name = nom
    bloc.castShadow = ombre
    bloc.receiveShadow = true
    bloc.matrixAutoUpdate = false
    village.add(bloc)
  }
}

export function semis(graine) {
  let etat = graine >>> 0
  return () => {
    etat = (Math.imul(etat, 1664525) + 1013904223) >>> 0
    return etat / 4294967296
  }
}
