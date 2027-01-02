// Lecteur commun. Les commandes validées décrivent une image entière.
// Repère direct, Y vertical. La première commande 2D après un volume
// termine la couche 3D en cours, pour les fonds et les indications.
// « plat » remplace lumières et matières par la couleur exacte de chaque
// commande. Le contrôle s’en sert pour mesurer ce qui est vraiment visible.
function dessinerJeu(canvas, commandes, images = null, plat = false) {
  const ctx = canvas.getContext("2d");
  const produit = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  const moins = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
  const unite = (a) => {
    const n = Math.hypot(...a);
    return n > 1e-8 ? a.map((v) => v / n) : [0, 0, -1];
  };
  const croix = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
  const couleur = (c) => "#" + (c & 0xffffff).toString(16).padStart(6, "0");
  const soleil = unite([-0.54, 0.88, 0.38]);
  const proche = 0.025;
  let oeil, droite, haut, avant, focale;

  function camera(x, y, z, tx, ty, tz, champ) {
    oeil = [x, y, z];
    avant = unite(moins([tx, ty, tz], oeil));
    droite = Math.hypot(avant[0], avant[2]) < 1e-7 ? [1, 0, 0] : unite([-avant[2], 0, avant[0]]);
    haut = croix(droite, avant);
    focale = 270 / Math.tan((Math.max(1, Math.min(175, champ)) * Math.PI) / 360);
  }
  function repere(p) {
    const v = moins(p, oeil);
    return [produit(v, droite), produit(v, haut), produit(v, avant)];
  }
  function ecran([x, y, z]) {
    return [480 + (focale * x) / z, 270 - (focale * y) / z];
  }
  // Découper avant de diviser, même si la caméra traverse une arête.
  function decouper(points) {
    const visibles = [];
    let a = points[points.length - 1];
    for (const b of points) {
      if (a[2] >= proche !== b[2] >= proche) {
        const t = (proche - a[2]) / (b[2] - a[2]);
        visibles.push([a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]), proche]);
      }
      if (b[2] >= proche) visibles.push(b);
      a = b;
    }
    return visibles;
  }
  function chemin(points) {
    ctx.beginPath();
    ctx.moveTo(...points[0]);
    for (let i = 1; i < points.length; i++) ctx.lineTo(...points[i]);
    ctx.closePath();
  }
  function teinte(c, niveau) {
    if (plat) return couleur(c);
    // Une lumière chaude et un ciel plus froid dans les creux.
    const canal = (v, froid) => Math.round(Math.min(255, v * (niveau + froid * (1 - niveau))));
    return (
      "rgb(" +
      canal((c >> 16) & 255, 0) +
      "," +
      canal((c >> 8) & 255, 0.09) +
      "," +
      canal(c & 255, 0.22) +
      ")"
    );
  }
  const faces = [],
    balles = [];
  let budgetOmbres = 1024;
  function bloc(x, y, z, largeur, hauteur, profondeur, c, rotation = 0) {
    if (largeur <= 0 || hauteur <= 0 || profondeur <= 0) return;
    const co = Math.cos(rotation),
      si = Math.sin(rotation);
    const axes = [
      [co, 0, -si],
      [0, 1, 0],
      [si, 0, co],
    ];
    const rayons = [largeur / 2, hauteur / 2, profondeur / 2];
    const centre = [x, y, z],
      vue = moins(oeil, centre);
    for (let i = 0; i < 3; i++) {
      const projection = produit(axes[i], vue);
      if (Math.abs(projection) <= rayons[i]) continue;
      const normale = axes[i].map((v) => v * Math.sign(projection));
      const milieu = centre.map((v, k) => v + normale[k] * rayons[i]);
      const j = (i + 1) % 3,
        l = (i + 2) % 3;
      const sommets = [
        [-1, -1],
        [1, -1],
        [1, 1],
        [-1, 1],
      ].map(([u, v]) => milieu.map((p, k) => p + u * rayons[j] * axes[j][k] + v * rayons[l] * axes[l][k]));
      const visibles = decouper(sommets.map(repere));
      if (visibles.length < 3) continue;
      const points = visibles.map(ecran);
      const gauche = Math.min(...points.map((p) => p[0])),
        droite = Math.max(...points.map((p) => p[0]));
      const bas = Math.max(...points.map((p) => p[1])),
        haut = Math.min(...points.map((p) => p[1]));
      if (droite < 0 || gauche > 960 || bas < 0 || haut > 540) continue;
      const lumiere = 0.65 + 0.12 * normale[1] + 0.35 * produit(normale, soleil);
      faces.push({
        sommets,
        normale,
        milieu,
        points,
        c,
        lumiere,
        gauche,
        droite,
        haut,
        bas,
        axes,
        rayons,
        z: visibles.reduce((s, p) => s + p[2], 0) / visibles.length,
      });
    }
  }
  function balle(x, y, z, r, c) {
    const milieu = [x, y, z],
      [u, v, d] = repere(milieu);
    if (r <= 0 || d < proche) return;
    // Le contour d'une sphère en perspective est une ellipse hors axe.
    // Le contour devient ouvert au passage de l’œil dans la sphère.
    // Les jeux utilisent une caméra extérieure à leurs volumes.
    if (d <= r) return;
    const q = Math.max(proche * proche, d * d - r * r);
    const b = (focale * r) / Math.sqrt(q),
      a = b * Math.sqrt(1 + (u * u + v * v) / q);
    const ex = 480 + (focale * u * d) / q,
      ey = 270 - (focale * v * d) / q;
    if (ex + a < 0 || ex - a > 960 || ey + a < 0 || ey - a > 540) return;
    const objet = {
      milieu,
      r,
      c,
      a,
      b,
      ex,
      ey,
      angle: Math.atan2(-v, u),
      gauche: ex - a,
      droite: ex + a,
      haut: ey - a,
      bas: ey + a,
      z: d,
    };
    faces.push(objet);
    balles.push(objet);
  }
  function boule(f) {
    const lx = produit(soleil, droite),
      ly = -produit(soleil, haut);
    const jour = 0.9 - 0.18 * produit(soleil, avant);
    const x = f.ex + lx * f.b * 0.54,
      y = f.ey + ly * f.b * 0.54;
    const g = ctx.createRadialGradient(x, y, 0, f.ex, f.ey, f.a);
    g.addColorStop(0, teinte(f.c, jour + 0.4));
    g.addColorStop(0.33, teinte(f.c, jour + 0.16));
    g.addColorStop(0.88, teinte(f.c, jour - 0.31));
    g.addColorStop(1, teinte(f.c, jour - 0.23));
    ctx.beginPath();
    ctx.ellipse(f.ex, f.ey, f.a, f.b, f.angle, 0, 2 * Math.PI);
    ctx.fillStyle = g;
    ctx.fill();
  }
  function peindre(f) {
    chemin(f.points);
    ctx.fillStyle = teinte(f.c, f.lumiere);
    ctx.fill();
    // Joindre les silhouettes sans jour entre deux faces anticrénelées.
    ctx.strokeStyle = ctx.fillStyle;
    ctx.stroke();
    if (plat || f.normale[1] !== 1 || !balles.length || !budgetOmbres) return;
    ctx.save();
    ctx.clip();
    for (const b of balles) {
      const distance = b.milieu[1] - f.milieu[1];
      if (distance < 0 || distance > 7 * b.r) continue;
      const x = b.milieu[0] - (distance * soleil[0]) / soleil[1];
      const z = b.milieu[2] - (distance * soleil[2]) / soleil[1];
      const dx = x - f.milieu[0],
        dz = z - f.milieu[2];
      if (
        Math.abs(dx * f.axes[0][0] + dz * f.axes[0][2]) > f.rayons[0] + b.r ||
        Math.abs(dx * f.axes[2][0] + dz * f.axes[2][2]) > f.rayons[2] + b.r
      )
        continue;
      if (!budgetOmbres) break;
      budgetOmbres--;
      const ombre = [];
      for (let i = 0; i < 20; i++) {
        const t = (i * Math.PI) / 10;
        ombre.push(repere([x + Math.cos(t) * b.r, f.milieu[1], z + Math.sin(t) * b.r]));
      }
      const polygone = decouper(ombre);
      if (polygone.length < 3) continue;
      chemin(polygone.map(ecran));
      ctx.globalAlpha = 0.25 * (1 - distance / (7 * b.r));
      ctx.fillStyle = teinte(f.c, 0.35);
      ctx.fill();
    }
    ctx.restore();
  }

  // Si les silhouettes se croisent, le centre d'un grand sol peut être
  // plus proche que la balle posée dessus. Le plan de la face fait foi.
  function cote(objet, face) {
    if (!face.normale) return 0;
    const limite = produit(face.milieu, face.normale);
    let min, max;
    if (objet.r) {
      const centre = produit(objet.milieu, face.normale);
      min = centre - objet.r;
      max = centre + objet.r;
    } else {
      min = Infinity;
      max = -Infinity;
      for (const p of objet.sommets) {
        const d = produit(p, face.normale);
        min = Math.min(min, d);
        max = Math.max(max, d);
      }
    }
    if (min >= limite - 1e-7 && max > limite + 1e-7) return 1;
    if (max <= limite + 1e-7 && min < limite - 1e-7) return -1;
    return 0;
  }
  function ordre(a, b) {
    if (a.droite <= b.gauche || a.gauche >= b.droite || a.bas <= b.haut || a.haut >= b.bas) return 0;
    return cote(a, b) - cote(b, a);
  }
  function tracer(face) {
    if (face.r) boule(face);
    else peindre(face);
  }
  function couche() {
    if (!faces.length) return;
    // Les grandes foules gardent le tri par plans sans construire
    // un graphe quadratique de toutes leurs intersections.
    if (faces.length > 240) {
      faces.sort((a, b) => ordre(a, b) || b.z - a.z);
      faces.forEach(tracer);
      balles.length = faces.length = 0;
      return;
    }
    faces.sort((a, b) => b.z - a.z);
    const apres = faces.map(() => []);
    const avant = new Uint32Array(faces.length);
    for (let i = 0; i < faces.length; i++) {
      for (let j = i + 1; j < faces.length; j++) {
        const sens = ordre(faces[i], faces[j]);
        if (!sens) continue;
        const premier = sens < 0 ? i : j,
          second = sens < 0 ? j : i;
        apres[premier].push(second);
        avant[second]++;
      }
    }
    const fait = new Set();
    while (fait.size < faces.length) {
      let i = 0;
      while (i < faces.length && (fait.has(i) || avant[i])) i++;
      // En cas d'intersection cyclique, revenir à la distance moyenne.
      if (i === faces.length) {
        i = 0;
        while (fait.has(i)) i++;
      }
      fait.add(i);
      tracer(faces[i]);
      for (const j of apres[i]) if (avant[j]) avant[j]--;
    }
    balles.length = faces.length = 0;
  }

  camera(6, 5, 9, 0, 0, 0, 47);
  ctx.save();
  try {
    ctx.setTransform(canvas.width / 960, 0, 0, canvas.height / 540, 0, 0);
    ctx.lineJoin = "round";
    ctx.lineWidth = 0.65;
    ctx.clearRect(0, 0, 960, 540);
    for (const [type, ...args] of commandes) {
      if (type === "bloc") {
        bloc(...args);
        continue;
      }
      if (type === "balle") {
        balle(...args);
        continue;
      }
      couche();
      if (type === "camera") camera(...args);
      if (type === "fond") {
        ctx.fillStyle = couleur(args[0]);
        ctx.fillRect(0, 0, 960, 540);
      }
      if (type === "texte") {
        const [message, x, y, taille, c, cale = 0] = args;
        // 0 commence à x, 1 centre sur x, 2 finit à x.
        const cote = cale === 1 ? 1 : cale === 2 ? 2 : 0;
        const place = [960 - x, 2 * Math.min(x, 960 - x), x][cote];
        ctx.fillStyle = couleur(c);
        ctx.font = "600 " + Math.max(12, Math.min(64, taille)) + "px system-ui";
        ctx.textBaseline = "middle";
        ctx.textAlign = ["left", "center", "right"][cote];
        ctx.fillText(message, x, y, Math.max(1, Math.min(960, place)));
      }
      if (type === "image") {
        const [nom, vue, x, y, l, h, tour = 0, uni = 0] = args;
        const source = images?.get(nom)?.[vue];
        if (source && l && h) {
          ctx.save();
          ctx.translate(x, y);
          ctx.rotate(tour);
          // Une taille négative retourne l’image.
          ctx.scale(Math.sign(l), Math.sign(h));
          // Agrandir garde les pixels nets, réduire les adoucit.
          ctx.imageSmoothingEnabled = !plat && Math.abs(l) * canvas.width / 960 < source.width;
          ctx.drawImage(plat ? silhouette(source, couleur(uni)) : source,
            -Math.abs(l) / 2, -Math.abs(h) / 2, Math.abs(l), Math.abs(h));
          ctx.restore();
        }
      }
      if (type === "triangle" || type === "trait") {
        const [x, y, u, v, a, b, c] = args;
        ctx.beginPath();
        ctx.moveTo(x, y);
        ctx.lineTo(u, v);
        if (type === "triangle") {
          ctx.lineTo(a, b);
          ctx.fillStyle = couleur(c);
          ctx.fill();
        } else {
          ctx.save();
          ctx.lineWidth = Math.max(plat ? 2 : 0.5, Math.min(96, a));
          ctx.lineCap = "round";
          ctx.strokeStyle = couleur(b);
          ctx.stroke();
          ctx.restore();
        }
      }
      if (type === "rectangle") {
        const [x, y, w, h, c] = args;
        ctx.fillStyle = couleur(c);
        ctx.fillRect(x - w / 2, y - h / 2, w, h);
      }
      if (type === "disque") {
        const [x, y, r, c] = args;
        ctx.fillStyle = couleur(c);
        ctx.beginPath();
        ctx.arc(x, y, Math.max(0, r), 0, Math.PI * 2);
        ctx.fill();
      }
    }
    couche();
  } finally {
    ctx.restore();
  }
}

function silhouette(source, teinte) {
  const c = document.createElement("canvas");
  c.width = source.width;
  c.height = source.height;
  const g = c.getContext("2d");
  g.drawImage(source, 0, 0);
  g.globalCompositeOperation = "source-in";
  g.fillStyle = teinte;
  g.fillRect(0, 0, c.width, c.height);
  return c;
}

// Les images du jeu sont des indices dans une palette. La machine a déjà
// vérifié leurs dimensions, leur total de pixels et chaque caractère.
function preparerImages(images = {}) {
  const symboles = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
  const rangs = new Map([...symboles].map((c, i) => [c, i]));
  return new Map(Object.entries(images).map(([nom, { largeur, hauteur, palette, vues }]) => [
    nom,
    vues.map((vue) => {
      const c = document.createElement("canvas");
      c.width = largeur;
      c.height = hauteur;
      const g = c.getContext("2d"), pixels = g.createImageData(largeur, hauteur);
      for (let i = 0; i < vue.length; i++) {
        if (vue[i] === ".") continue;
        const p = palette[rangs.get(vue[i])];
        pixels.data.set([(p >> 16) & 255, (p >> 8) & 255, p & 255, 255], 4 * i);
      }
      g.putImageData(pixels, 0, 0);
      return c;
    }),
  ]));
}
