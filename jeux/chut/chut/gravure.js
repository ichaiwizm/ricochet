// Le style Gravure en WebGL 2. Le moteur donne la liste des formes et des vues ; ici on les dessine, rien ne se décide.
import { tete, programmes } from "./nuanceurs.js";
const TORCHE = 1536, FACE = 384, LAMPES = 16, CADRE = 4 * 64 + 13 * 16 + 2 * 16 * LAMPES;
export function gravure(canvas, M) {
  const g = canvas.getContext("webgl2", { alpha: false, antialias: false, depth: false, stencil: false, powerPreference: "high-performance" });
  if (!g) throw Error("webgl2");
  const U32 = () => M.HEAPU32, lire = (p, n) => U32().slice(p >> 2, (p >> 2) + n);
  function programme(v, f, fragments = true) {
    const p = g.createProgram(), etages = [];
    for (const [genre, nom] of [[g.VERTEX_SHADER, v], [g.FRAGMENT_SHADER, f]]) { const s = g.createShader(genre); g.shaderSource(s, tete + "\n" + programmes[nom]); g.compileShader(s); g.attachShader(p, s); etages.push([s, nom]); }
    g.linkProgram(p); return { p, etages };
  }
  const liste = { forme: ["forme.vert", "forme.frag"], peau: ["peau.vert", "forme.frag"], ombre: ["ombre.vert", "vide.frag"], ombrePeau: ["ombrePeau.vert", "vide.frag"], image: ["ecran.vert", "image.frag"], halo: ["halo.vert", "halo.frag"], final: ["ecran.vert", "final.frag"] };
  const P = {}; for (const k in liste) P[k] = programme(...liste[k]);
  for (const k in P) {
    const { p, etages } = P[k];
    if (!g.getProgramParameter(p, g.LINK_STATUS)) throw Error(k + " : " + etages.map(([s, n]) => n + " " + g.getShaderInfoLog(s)).join("\n") + g.getProgramInfoLog(p));
    const u = { p }; for (let i = 0, n = g.getProgramParameter(p, g.ACTIVE_UNIFORMS); i < n; i++) { const a = g.getActiveUniform(p, i).name.replace("[0]", ""); u[a] = g.getUniformLocation(p, a); }
    const b = g.getUniformBlockIndex(p, "Cadre"); if (b !== g.INVALID_INDEX) g.uniformBlockBinding(p, b, 0);
    g.useProgram(p); ["torche", "lieux", "lune", "relief", "poses", "os", "trace", "normales", "fond", "image"].forEach((n, i) => { if (u[n]) g.uniform1i(u[n], i); }); P[k] = u;
  }
  const UNITE = { torche: 0, lieux: 1, lune: 2, relief: 3, poses: 4, os: 5, trace: 6, normales: 7, fond: 8, image: 9 };
  function texture(unite, l, h, interne, format, type, donnees = null, filtre = g.NEAREST, compare = false) {
    const t = g.createTexture(); g.activeTexture(g.TEXTURE0 + unite); g.bindTexture(g.TEXTURE_2D, t); g.texImage2D(g.TEXTURE_2D, 0, interne, l, h, 0, format, type, donnees);
    for (const [k, v] of [[g.TEXTURE_MIN_FILTER, filtre], [g.TEXTURE_MAG_FILTER, filtre], [g.TEXTURE_WRAP_S, g.CLAMP_TO_EDGE], [g.TEXTURE_WRAP_T, g.CLAMP_TO_EDGE]]) g.texParameteri(g.TEXTURE_2D, k, v);
    if (compare) { g.texParameteri(g.TEXTURE_2D, g.TEXTURE_COMPARE_MODE, g.COMPARE_REF_TO_TEXTURE); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_COMPARE_FUNC, g.LEQUAL); }
    return t;
  }
  function cadre(couleurs, fond) {
    const c = g.createFramebuffer(); g.bindFramebuffer(g.FRAMEBUFFER, c); couleurs.forEach((t, i) => g.framebufferTexture2D(g.FRAMEBUFFER, g.COLOR_ATTACHMENT0 + i, g.TEXTURE_2D, t, 0));
    if (fond) g.framebufferTexture2D(g.FRAMEBUFFER, g.DEPTH_ATTACHMENT, g.TEXTURE_2D, fond, 0);
    g.drawBuffers(couleurs.length ? couleurs.map((_, i) => g.COLOR_ATTACHMENT0 + i) : [g.NONE]); if (!couleurs.length) g.readBuffer(g.NONE);
    if (g.checkFramebufferStatus(g.FRAMEBUFFER) !== g.FRAMEBUFFER_COMPLETE) throw Error("cadre"); return c;
  }
  const table = k => lire(M._ch_table(k), 2);
  function maillage(sommets, indices, pas, peau) {
    const [ps, ns] = table(sommets), [pi, ni] = table(indices), a = g.createVertexArray(); g.bindVertexArray(a);
    g.bindBuffer(g.ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ARRAY_BUFFER, M.HEAPU8.subarray(ps, ps + ns * pas), g.STATIC_DRAW);
    g.bindBuffer(g.ELEMENT_ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ELEMENT_ARRAY_BUFFER, M.HEAPU8.subarray(pi, pi + ni * 4), g.STATIC_DRAW);
    g.enableVertexAttribArray(0); g.vertexAttribPointer(0, 3, g.FLOAT, false, pas, 0); g.enableVertexAttribArray(1); g.vertexAttribIPointer(1, 1, g.UNSIGNED_INT, pas, 12);
    for (const i of [2, 3]) { g.enableVertexAttribArray(i); g.vertexAttribPointer(i, 4, g.UNSIGNED_BYTE, true, pas, 8 + 4 * i); }
    if (peau) for (const i of [4, 5, 6]) { g.enableVertexAttribArray(i); g.vertexAttribIPointer(i, 1, g.UNSIGNED_INT, pas, 8 + 4 * i); }
    g.bindVertexArray(null); return a;
  }
  const corps = [maillage(0, 1, 24, false), maillage(5, 6, 36, true), maillage(7, 8, 36, true)];
  const [pp, np] = table(2); texture(UNITE.poses, 2, np, g.RGBA32UI, g.RGBA_INTEGER, g.UNSIGNED_INT, U32().subarray(pp >> 2, (pp >> 2) + np * 8));
  g.pixelStorei(g.UNPACK_ALIGNMENT, 1);
  for (const [k, n] of [[3, "lune"], [4, "relief"]]) { const [p, c] = table(k); texture(UNITE[n], c, c, g.R16UI, g.RED_INTEGER, g.UNSIGNED_SHORT, new Uint16Array(M.HEAPU8.buffer, p, c * c)); }
  const os = [null, texture(UNITE.os, 3, 128, g.RGBA32F, g.RGBA, g.FLOAT), texture(UNITE.os, 3, 128, g.RGBA32F, g.RGBA, g.FLOAT)];
  const profondeur = [g.DEPTH_COMPONENT24, g.DEPTH_COMPONENT, g.UNSIGNED_INT];
  const torche = cadre([], texture(UNITE.torche, TORCHE, TORCHE, ...profondeur, null, g.LINEAR, true)), lieux = cadre([], texture(UNITE.lieux, 6 * FACE, LAMPES * FACE, ...profondeur, null, g.LINEAR, true));
  for (const c of [torche, lieux]) { g.bindFramebuffer(g.FRAMEBUFFER, c); g.clearDepth(1); g.clear(g.DEPTH_BUFFER_BIT); }
  const bloc = g.createBuffer(); g.bindBuffer(g.UNIFORM_BUFFER, bloc); g.bufferData(g.UNIFORM_BUFFER, CADRE, g.DYNAMIC_DRAW); g.bindBufferBase(g.UNIFORM_BUFFER, 0, bloc);
  const vide = g.createVertexArray(); let l = 0, h = 0, toiles = [], planche, encre;
  function tailler(a, b) {
    if (a === l && b === h) return; for (const t of toiles) g.deleteTexture(t); if (planche) { g.deleteFramebuffer(planche); g.deleteFramebuffer(encre); } l = canvas.width = a; h = canvas.height = b;
    const trace = texture(UNITE.trace, l, h, g.RGBA8, g.RGBA, g.UNSIGNED_BYTE), normales = texture(UNITE.normales, l, h, g.RG8, g.RG, g.UNSIGNED_BYTE), fond = texture(UNITE.fond, l, h, ...profondeur), image = texture(UNITE.image, l, h, g.RGBA8, g.RGBA, g.UNSIGNED_BYTE, null, g.LINEAR);
    toiles = [trace, normales, fond, image]; planche = cadre([trace, normales], fond); encre = cadre([image]);
  }
  const brancher = (n, t) => { g.activeTexture(g.TEXTURE0 + UNITE[n]); g.bindTexture(g.TEXTURE_2D, t); };
  let triangles = 0;
  function peindre(largeur, hauteur, temps) {
    tailler(largeur, hauteur); triangles = 0;
    const [pc, pv, nv, pd, , o1, o2] = lire(M._ch_peindre(l, h, temps), 7), F = M.HEAPF32, U = M.HEAPU32;
    g.bindBuffer(g.UNIFORM_BUFFER, bloc); g.bufferSubData(g.UNIFORM_BUFFER, 0, M.HEAPU8.subarray(pc, pc + CADRE));
    g.activeTexture(g.TEXTURE0 + UNITE.os); for (const [i, p] of [[1, o1], [2, o2]]) { g.bindTexture(g.TEXTURE_2D, os[i]); g.texSubImage2D(g.TEXTURE_2D, 0, 0, 0, 3, 128, g.RGBA, g.FLOAT, F.subarray(p >> 2, (p >> 2) + 1536)); }
    g.enable(g.DEPTH_TEST); g.depthFunc(g.LESS); g.disable(g.BLEND); g.disable(g.CULL_FACE); g.depthMask(true);
    const etat = F[(pc + 4 * 64 + 7 * 16 >> 2) + 2];
    for (let v = 0; v < nv; v++) {
      const q = pv + 96 * v >> 2, genre = U[q + 16], couche = U[q + 17], face = U[q + 18], premier = U[q + 19], nombre = U[q + 20];
      if (genre === 2) {
        // Une texture ne se lit pas pendant qu'on y dessine : la toile du dernier passage se débranche.
        for (const n of ["trace", "normales", "fond", "image"]) brancher(n, null);
        g.bindFramebuffer(g.FRAMEBUFFER, planche); g.viewport(0, 0, l, h); g.clearColor(0, 0, 0, 0); g.clear(g.COLOR_BUFFER_BIT | g.DEPTH_BUFFER_BIT); brancher("torche", textures.torche); brancher("lieux", textures.lieux);
      } else if (genre === 0) { brancher("torche", null); g.bindFramebuffer(g.FRAMEBUFFER, torche); g.viewport(0, 0, TORCHE, TORCHE); g.clear(g.DEPTH_BUFFER_BIT); }
      else { brancher("lieux", null); g.bindFramebuffer(g.FRAMEBUFFER, lieux); g.viewport(face * FACE, couche * FACE, FACE, FACE); g.enable(g.SCISSOR_TEST); g.scissor(face * FACE, couche * FACE, FACE, FACE); g.clear(g.DEPTH_BUFFER_BIT); }
      let quoi = -1, u, libre = true;
      for (let k = 0; k < nombre; k++) {
        const d = pd + 96 * (premier + k) >> 2, a = U[d + 20];
        if (a !== quoi) { quoi = a; u = genre === 2 ? (a ? P.peau : P.forme) : a ? P.ombrePeau : P.ombre; g.useProgram(u.p); g.bindVertexArray(corps[a]); if (u.vue) g.uniformMatrix4fv(u.vue, false, F, q, 16); if (a) brancher("os", os[a]); libre = true; }
        const bouge = U[d + 21]; if (bouge || libre) { g.uniform4fv(u.objet, F, d, 16); libre = !!bouge; }
        if (!a) g.uniform1i(u.debut, U[d + 18]);
        g.drawElementsInstanced(g.TRIANGLES, U[d + 17], g.UNSIGNED_INT, U[d + 16] * 4, U[d + 19]); triangles += U[d + 17] * U[d + 19] / 3;
      }
      g.disable(g.SCISSOR_TEST);
    }
    g.disable(g.DEPTH_TEST); g.depthMask(false); g.bindVertexArray(vide);
    g.bindFramebuffer(g.FRAMEBUFFER, encre); brancher("trace", toiles[0]); brancher("normales", toiles[1]); brancher("fond", toiles[2]);
    g.useProgram(P.image.p); g.drawArrays(g.TRIANGLES, 0, 3);
    if (etat > 0) { g.enable(g.BLEND); g.blendFuncSeparate(g.ONE, g.ONE_MINUS_SRC_COLOR, g.ZERO, g.ONE); g.useProgram(P.halo.p); g.drawArraysInstanced(g.TRIANGLE_STRIP, 0, 4, etat); g.disable(g.BLEND); }
    g.bindFramebuffer(g.FRAMEBUFFER, null); g.viewport(0, 0, l, h); brancher("image", toiles[3]); g.useProgram(P.final.p); g.drawArrays(g.TRIANGLES, 0, 3); g.bindVertexArray(null);
  }
  const textures = { torche: null, lieux: null };
  for (const n of ["torche", "lieux"]) { g.activeTexture(g.TEXTURE0 + UNITE[n]); textures[n] = g.getParameter(g.TEXTURE_BINDING_2D); }
  return { peindre, gl: g, get triangles() { return triangles; } };
}
