// Le dessin de la ruelle dans le navigateur. L'ordre des passes est celui de Rivage dans l'application.
import nuanceurs from "./nuanceurs.js";

const OMBRE_LOIN=2048, LISTES=["loin0","loin1","pres0","pres1","miroir","sec","eau","vitre"], VUES=["sec","eau","vitre"];
const CADRE=560, LAMPES=73*16;

export async function preparer(toile, m, fiche, tables, avancement=()=>{}) {
  const gl=toile.getContext("webgl2", {antialias:false, alpha:false, depth:false, stencil:false, powerPreference:"high-performance", preserveDrawingBuffer:false});
  if(!gl) throw Error(window.ricochetLangue.t("panne.relief"));
  if(!gl.getExtension("EXT_color_buffer_float") && !gl.getExtension("EXT_color_buffer_half_float")) throw Error(window.ricochetLangue.t("panne.lumiere"));
  // Une valeur plate se lit sur le premier sommet du triangle, comme dans l'application. Sans cet accord,
  // un navigateur posé sur Metal recopie toutes les formes à chaque image, et Safari y épuise la carte graphique.
  const plat=gl.getExtension("WEBGL_provoking_vertex");
  plat?.provokingVertexWEBGL(plat.FIRST_VERTEX_CONVENTION_WEBGL);
  gl.getExtension("OES_texture_float_linear");
  const aniso=gl.getExtension("EXT_texture_filter_anisotropic");

  // MARK: programmes. Ils se préparent ensemble, puis on les relit un par un.
  const attente=[];
  function programme(nom, choix="") {
    const q=nuanceurs[nom], p=gl.createProgram(), etages=[[gl.VERTEX_SHADER, q.sommet], [gl.FRAGMENT_SHADER, q.fragment]].map(([genre, texte])=>{
      const s=gl.createShader(genre); gl.shaderSource(s, texte.replace("//CHOIX", choix)); gl.compileShader(s); gl.attachShader(p, s); return s;
    });
    gl.linkProgram(p);
    const a={p, lieux:new Map(), u(x) { let l=this.lieux.get(x); if(l===undefined) this.lieux.set(x, l=gl.getUniformLocation(p, x)); return l; }};
    attente.push({a, nom, attaches:q.attaches, etages}); return a;
  }
  const P={}, vivant="#define VIVANT";
  for(const n of ["forme","carte","miroir"]) { P[n]=programme(n); P[n+"Vivant"]=programme(n, vivant); }
  for(const n of ["eau","vitre","trait","halo","occlusion","flou","dessin","tenir","lueur","final"]) P[n]=programme(n);
  const parallele=gl.getExtension("KHR_parallel_shader_compile");
  for(let i=0;i<attente.length;i++) {
    const {a, nom, attaches, etages}=attente[i];
    while(parallele && !gl.getProgramParameter(a.p, parallele.COMPLETION_STATUS_KHR)) await new Promise(r=>setTimeout(r, 15));
    if(!gl.getProgramParameter(a.p, gl.LINK_STATUS)) throw Error("Le dessin « "+nom+" » est refusé : "+(etages.map(s=>gl.getShaderInfoLog(s)).join("\n")+gl.getProgramInfoLog(a.p)).slice(0, 900));
    etages.forEach(s=>gl.deleteShader(s));
    gl.useProgram(a.p);
    for(const [x, k] of Object.entries(attaches)) if(a.u(x)) gl.uniform1i(a.u(x), k);
    [["jpPoses",13],["jpLiens",14],["jpOs",15],["jpOsAvant",16]].forEach(([x,k])=>{ if(a.u(x)) gl.uniform1i(a.u(x), k); });
    ["Cadre","Lampes"].forEach((b, k)=>{ const r=gl.getUniformBlockIndex(a.p, b); if(r!==gl.INVALID_INDEX) gl.uniformBlockBinding(a.p, r, k); });
    avancement(.3*(i+1)/attente.length);
    if(i%3===2) await new Promise(r=>setTimeout(r));
  }

  // MARK: images
  const poser=(k, t, genre=gl.TEXTURE_2D)=>{ gl.activeTexture(gl.TEXTURE0+k); gl.bindTexture(genre, t); };
  function image(l, h, format, genre=gl.TEXTURE_2D, niveaux=1) {
    const t=gl.createTexture(); poser(17, t, genre); gl.texStorage2D(genre, niveaux, format, l, h); return {t, l, h, format, genre};
  }
  const filtre=(min, mag, tourS, tourT, plus={})=>{
    const s=gl.createSampler();
    for(const [k, v] of [[gl.TEXTURE_MIN_FILTER,min],[gl.TEXTURE_MAG_FILTER,mag],[gl.TEXTURE_WRAP_S,tourS],[gl.TEXTURE_WRAP_T,tourT],[gl.TEXTURE_WRAP_R,gl.CLAMP_TO_EDGE]]) gl.samplerParameteri(s, k, v);
    if(plus.compare) { gl.samplerParameteri(s, gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE); gl.samplerParameteri(s, gl.TEXTURE_COMPARE_FUNC, gl.LEQUAL); }
    if(plus.fin && aniso) gl.samplerParameterf(s, aniso.TEXTURE_MAX_ANISOTROPY_EXT, Math.min(8, gl.getParameter(aniso.MAX_TEXTURE_MAX_ANISOTROPY_EXT)));
    return s;
  };
  const C=gl.CLAMP_TO_EDGE, R=gl.REPEAT, F={
    exact:filtre(gl.NEAREST, gl.NEAREST, C, C), lisse:filtre(gl.LINEAR, gl.LINEAR, C, C), tour:filtre(gl.LINEAR, gl.LINEAR, R, C),
    peint:filtre(gl.LINEAR_MIPMAP_LINEAR, gl.LINEAR, R, R, {fin:true}), ombre:filtre(gl.LINEAR, gl.LINEAR, C, C, {compare:true})
  };
  const lire=(k, im, f=F.lisse)=>{ poser(k, im.t, im.genre); gl.bindSampler(k, f); };

  const plafond=Math.min(tables.cote??1024, gl.getParameter(gl.MAX_TEXTURE_SIZE)), livres=[];
  let faites=0; const total=fiche.livres.reduce((n, l)=>n+2*l.pages.length, 0);
  for(const [n, livre] of fiche.livres.entries()) for(const pente of [0, 1]) {
    const cote=livre.pages.length ? Math.min(livre.cote, plafond) : 1, t=gl.createTexture(), genre=gl.TEXTURE_2D_ARRAY;
    poser(17, t, genre); gl.texStorage3D(genre, Math.log2(cote)+1, pente ? gl.RG8 : gl.RGBA8, cote, cote, Math.max(1, livre.pages.length));
    livres[n+3*pente]={t, genre};
    if(!livre.pages.length) { gl.texSubImage3D(genre, 0, 0, 0, 0, 1, 1, 1, pente ? gl.RG : gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array([128,128,255,255])); continue; }
    // Quatre images à la fois : elles se déplient vite sans se garder toutes en mémoire.
    for(let i=0;i<livre.pages.length;i+=4) await Promise.all(livre.pages.slice(i, i+4).map(async (p, k)=>{
      const b=await createImageBitmap(await tables.fichier(p[pente]), {premultiplyAlpha:"none", colorSpaceConversion:"none", ...cote<livre.cote ? {resizeWidth:cote, resizeHeight:cote, resizeQuality:"high"} : {}});
      poser(17, t, genre); gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false);
      gl.texSubImage3D(genre, 0, 0, 0, i+k, cote, cote, 1, pente ? gl.RG : gl.RGBA, gl.UNSIGNED_BYTE, b); b.close();
      avancement(.3+.7*++faites/total);
    }));
    poser(17, t, genre); gl.generateMipmap(genre);
  }
  let ciel; {
    const b=await createImageBitmap(await tables.fichier("ciel.webp"), {imageOrientation:"flipY", premultiplyAlpha:"none", colorSpaceConversion:"none"});
    ciel=image(b.width, b.height, gl.RGBA8); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, gl.RGBA, gl.UNSIGNED_BYTE, b); b.close();
  }
  const sondes={t:gl.createTexture(), genre:gl.TEXTURE_3D}, [sx, sy, sz]=fiche.heure.sondes.taille; {
    poser(17, sondes.t, sondes.genre); gl.texStorage3D(sondes.genre, 1, gl.RGBA16F, sx, sy, sz);
    gl.texSubImage3D(sondes.genre, 0, 0, 0, 0, sx, sy, sz, gl.RGBA, gl.HALF_FLOAT, tables.sondes);
  }

  // MARK: formes
  const points=gl.createBuffer(), indices=gl.createBuffer(), formes=gl.createVertexArray();
  gl.bindVertexArray(formes); gl.bindBuffer(gl.ARRAY_BUFFER, points); gl.bufferData(gl.ARRAY_BUFFER, tables.points, gl.STATIC_DRAW);
  [[3,gl.UNSIGNED_SHORT,0],[2,gl.UNSIGNED_BYTE,6],[4,gl.UNSIGNED_BYTE,8],[4,gl.UNSIGNED_BYTE,12],[2,gl.UNSIGNED_SHORT,16]].forEach(([n, g, o], k)=>{ gl.enableVertexAttribArray(k); gl.vertexAttribPointer(k, n, g, true, 20, o); });
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, indices); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, tables.indices, gl.STATIC_DRAW);
  const fils=gl.createBuffer(), traits=gl.createVertexArray(), nombreFils=tables.fils.length/8;
  gl.bindVertexArray(traits); gl.bindBuffer(gl.ARRAY_BUFFER, fils); gl.bufferData(gl.ARRAY_BUFFER, tables.fils, gl.STATIC_DRAW);
  [0,1].forEach(k=>{ gl.enableVertexAttribArray(k); gl.vertexAttribPointer(k, 4, gl.FLOAT, false, 32, 16*k); gl.vertexAttribDivisor(k, 1); });
  const vide=gl.createVertexArray();
  gl.bindVertexArray(null);
  tables.points=tables.indices=null;

  const liens={genre:gl.TEXTURE_2D, t:gl.createTexture()}, debuts=[]; {
    const n=Math.max(1, tables.liens.reduce((s, x)=>s+x.length, 0)/4), h=Math.ceil(n/2048), brut=new Uint8Array(2048*h*4); let ou=0;
    for(const x of tables.liens) { debuts.push(ou/8); brut.set(x, ou); ou+=x.length; }
    poser(17, liens.t); gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8UI, 2048, h); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 2048, h, gl.RGBA_INTEGER, gl.UNSIGNED_BYTE, brut);
  }
  const matieres=[], lots=fiche.lots.map(()=>({})); let os=0, corps=0, route=0;
  fiche.lots.forEach((l, i)=>{
    for(const q of l.passes) matieres.push(new Float32Array(q[1]));
    const x=lots[i]; x.cadrage=new Float32Array(12); x.cadrage.set(l.cadre); x.genre=[0,0,0,0];
    if(l.trajet) { x.genre=[1,0,0,0]; x.route=route++; }
    if(l.corps) { x.sayo=!l.corps.images; x.genre=[2, l.base, debuts[corps++], os]; os+=l.corps.nombre; }
  });
  const posesH=h=>Math.ceil(h/512); let places=null, osIci=null, osAvant=null, osH=Math.ceil(Math.max(1, os)/256), osNeufs=true;
  osIci=image(768, osH, gl.RGBA32F); osAvant=image(768, osH, gl.RGBA32F);
  const brutOs=new Float32Array(768*osH*4);

  // MARK: surfaces
  const bloc=k=>{ const b=gl.createBuffer(); gl.bindBufferBase(gl.UNIFORM_BUFFER, k, b); gl.bufferData(gl.UNIFORM_BUFFER, k ? LAMPES : CADRE, gl.DYNAMIC_DRAW); return b; };
  const blocs=[bloc(0), bloc(1)];
  function surface(couleurs, fond=null) {
    const f=gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, f);
    couleurs.forEach((c, k)=>gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0+k, gl.TEXTURE_2D, c.t, 0));
    if(fond) gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, fond.t, 0);
    gl.drawBuffers(couleurs.length ? couleurs.map((_, k)=>gl.COLOR_ATTACHMENT0+k) : [gl.NONE]); if(!couleurs.length) gl.readBuffer(gl.NONE);
    const e=gl.checkFramebufferStatus(gl.FRAMEBUFFER); if(e!==gl.FRAMEBUFFER_COMPLETE && !gl.isContextLost()) throw Error("Une surface du dessin est refusée ("+e+").");
    const q=couleurs[0]??fond; return {f, l:q.l, h:q.h, n:couleurs.length, fond:!!fond};
  }
  let ombres=null, coteOmbre=0;
  function ombrer(cote) {
    if(cote===coteOmbre) return;
    coteOmbre=cote; if(ombres) for(const x of ombres) { gl.deleteTexture(x.carte.t); gl.deleteTexture(x.repos.t); gl.deleteFramebuffer(x.sc.f); gl.deleteFramebuffer(x.sr.f); }
    ombres=[cote, OMBRE_LOIN].map(c=>{ const carte=image(c, c, gl.DEPTH_COMPONENT32F), repos=image(c, c, gl.DEPTH_COMPONENT32F); return {carte, repos, sc:surface([], carte), sr:surface([], repos)}; });
    m._carte(cote);
  }
  let T=null;
  function tailler(l, h, densite) {
    if(T?.l===l && T.h===h) return;
    if(T) { for(const x of T.images) gl.deleteTexture(x.t); for(const x of T.surfaces) gl.deleteFramebuffer(x.f); }
    const k=Math.max(1, Math.round(densite)), images=[], surfaces=[];
    const im=(f, d=1)=>{ const x=image(Math.max(1, Math.floor(l/d)), Math.max(1, Math.floor(h/d)), f); images.push(x); return x; }, su=(...a)=>{ const x=surface(...a); surfaces.push(x); return x; };
    const H=gl.RGBA16F, c8=gl.RGBA8, D=gl.DEPTH_COMPONENT32F;
    const t={l, h, images, surfaces, peinture:im(c8), volumes:im(H), etats:im(c8), chemins:im(H), fond:im(D), image:im(H), copie:im(H), fond2:im(D), glace:im(H, 2*k), glaceFond:im(D, 2*k),
      creux:[im(c8, k), im(c8, k)], bave:[im(H, 4*k), im(H, 4*k)], memoire:[im(H), im(H)]};
    t.sForme=su([t.peinture, t.volumes, t.etats, t.chemins], t.fond); t.sCreux=t.creux.map(x=>su([x])); t.sImage=su([t.image]); t.sImageFond=su([t.image], t.fond);
    t.sCopie=su([t.copie], t.fond2); t.sGlace=su([t.glace], t.glaceFond); t.sBave=t.bave.map(x=>su([x])); t.sMemoire=t.memoire.map(x=>su([x]));
    for(const s of t.sMemoire) { gl.bindFramebuffer(gl.FRAMEBUFFER, s.f); gl.clearBufferfv(gl.COLOR, 0, [0,0,0,0]); }
    T=t; m._oublier();
  }

  // MARK: passes
  const FOND=[1], ZERO=[0,0,0,0];
  function passe(s, {prog, garder=false, ecrire=false, tester=false, melange=null}) {
    gl.bindFramebuffer(gl.FRAMEBUFFER, s ? s.f : null); gl.viewport(0, 0, s ? s.l : toile.width, s ? s.h : toile.height);
    gl.depthMask(true);
    if(s && !garder) { for(let i=0;i<s.n;i++) gl.clearBufferfv(gl.COLOR, i, ZERO); if(s.fond) gl.clearBufferfv(gl.DEPTH, 0, FOND); }
    if(tester || ecrire) gl.enable(gl.DEPTH_TEST); else gl.disable(gl.DEPTH_TEST);
    gl.depthMask(ecrire);
    if(melange) { gl.enable(gl.BLEND); if(melange==="voile") gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA); else gl.blendFunc(gl.ONE, gl.ONE); } else gl.disable(gl.BLEND);
    if(prog) gl.useProgram(prog.p);
  }
  const plein=()=>{ gl.bindVertexArray(vide); gl.drawArrays(gl.TRIANGLES, 0, 3); };
  const peints=()=>livres.forEach((x, k)=>lire(k, x, F.peint));
  const jour=()=>{ lire(9, ombres[0].carte, F.ombre); lire(10, ombres[1].carte, F.ombre); lire(11, ciel, F.tour); lire(12, sondes, F.lisse); };
  let I=null, F32=null, U32=null, routes=0, appels=0, efface=false;
  /// Contre un mur, l’œil peut arriver dans le corps de Sayo : ne plus la montrer, sans perdre son ombre ni son reflet.
  function contre(oeil) {
    const e=m._etat()/4, x=F32[e], y=F32[e+1], pieds=F32[e+2];
    return Math.hypot(oeil[0]-x, oeil[1]-y, oeil[2]-Math.min(pieds+1.5, Math.max(pieds+.2, oeil[2])))<.5;
  }
  function montrer(liste, prog, autre, avant) {
    const k=LISTES.indexOf(liste), [ou, n]=[U32[I+k*2], U32[I+k*2+1]]; if(!n) return;
    gl.bindVertexArray(formes);
    for(const vif of [false, true]) {
      const q=vif ? autre : prog; if(!q) continue;
      let lot=-1, matiere=-1, pose=-1, premier=true;
      for(let i=0, p=ou/4;i<n;i++, p+=6) {
        const l=U32[p+4], x=lots[l]; if(x.sayo && efface && VUES.includes(liste)) continue; if((x.genre[0]===2)!==vif && autre) continue;
        if(premier) { gl.useProgram(q.p); avant?.(q); premier=false; }
        if(l!==lot) {
          lot=l; gl.uniform4fv(q.u("cadrage"), x.cadrage); gl.uniform4iv(q.u("genre"), x.genre);
          if(x.genre[0]===1) gl.uniform4fv(q.u("route"), F32.subarray(routes+16*x.route, routes+16*x.route+16));
        }
        if(U32[p+3]!==pose) { pose=U32[p+3]; gl.uniform1i(q.u("premierePose"), pose); }
        if(U32[p+5]!==matiere) { matiere=U32[p+5]; gl.uniform4fv(q.u("matiere"), matieres[matiere]); }
        gl.drawElementsInstanced(gl.TRIANGLES, U32[p+1], gl.UNSIGNED_INT, 4*U32[p], U32[p+2]); appels++;
      }
    }
  }
  function copier(de, vers, quoi) {
    gl.bindFramebuffer(gl.READ_FRAMEBUFFER, de.f); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, vers.f);
    gl.blitFramebuffer(0, 0, de.l, de.h, 0, 0, de.l, de.h, quoi, gl.NEAREST);
  }

  return {
    gl, get appels() { return appels; },
    /// l, h : points calculés. densite : points calculés par point montré.
    dessiner(l, h, densite, {ombre=4096, simple=1}={}) {
      if(gl.isContextLost()) return;
      ombrer(ombre); m._epargner(simple); tailler(l, h, Math.max(1, densite)); appels=0;
      const base=m._preparer(l, h, densite); F32=m.HEAPF32; U32=m.HEAPU32;
      const o=base/4, hier=F32.subarray(o+(CADRE+LAMPES)/4, o+(CADRE+LAMPES)/4+16), pas=F32.subarray(o+(CADRE+LAMPES)/4+16, o+(CADRE+LAMPES)/4+20);
      I=o+(CADRE+LAMPES)/4+20; const q=I+16, r=k=>U32[q+k]; routes=r(2)/4; efface=contre(F32.subarray(o+80, o+83));
      const lampes=r(9);
      gl.bindBuffer(gl.UNIFORM_BUFFER, blocs[0]); gl.bufferSubData(gl.UNIFORM_BUFFER, 0, F32, o, CADRE/4);
      gl.bindBuffer(gl.UNIFORM_BUFFER, blocs[1]); gl.bufferSubData(gl.UNIFORM_BUFFER, 0, F32, o+CADRE/4, LAMPES/4);
      const nPoses=r(5);
      if(!places) places=image(1024, posesH(nPoses), gl.RGBA32F);
      if(r(6)) {
        const a=new Float32Array(1024*places.h*4); a.set(F32.subarray(r(4)/4, r(4)/4+8*nPoses));
        poser(17, places.t); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 1024, places.h, gl.RGBA, gl.FLOAT, a);
      }
      [osIci, osAvant]=[osAvant, osIci]; brutOs.set(F32.subarray(r(0)/4, r(0)/4+12*r(1)));
      for(const t of osNeufs ? [osIci, osAvant] : [osIci]) { poser(17, t.t); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 768, osH, gl.RGBA, gl.FLOAT, brutOs); }
      osNeufs=false;
      lire(13, places, F.exact); lire(14, liens, F.exact); lire(15, osIci, F.exact); lire(16, osAvant, F.exact);

      const etage=i=>p=>gl.uniform1i(p.u("etage"), i), sombre=(s, i, liste, garder)=>{ passe(s, {garder, ecrire:true}); peints(); montrer(liste, P.carte, P.carteVivant, etage(i)); };
      gl.bindSampler(9, null); gl.bindSampler(10, null); poser(9, null); poser(10, null);
      if(r(8)) sombre(ombres[1].sr, 1, "loin1", false);
      if(r(7)) sombre(ombres[0].sr, 0, "loin0", false);
      for(const x of ombres) copier(x.sr, x.sc, gl.DEPTH_BUFFER_BIT);
      sombre(ombres[0].sc, 0, "pres0", true); sombre(ombres[1].sc, 1, "pres1", true);

      const mouille=U32[I+2*LISTES.indexOf("eau")+1]>0;
      if(mouille) { passe(T.sGlace, {ecrire:true}); peints(); jour(); montrer("miroir", P.miroir, P.miroirVivant); }
      for(const k of [6,7,8]) poser(k, null);
      passe(T.sForme, {ecrire:true}); peints(); montrer("sec", P.forme, P.formeVivant);

      passe(T.sCreux[0], {prog:P.occlusion}); lire(0, T.peinture, F.exact); lire(6, T.fond, F.exact); lire(7, T.volumes, F.exact); plein();
      passe(T.sCreux[1], {prog:P.flou}); lire(6, T.fond, F.exact); lire(8, T.creux[0]); plein();
      passe(T.sImage, {prog:P.dessin}); jour(); lire(0, T.peinture); lire(1, T.volumes, F.exact); lire(2, T.etats); lire(6, T.fond, F.exact); lire(8, T.creux[1]); plein();
      if(mouille) {
        copier(T.sImageFond, T.sCopie, gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
        passe(T.sImageFond, {garder:true, ecrire:true, melange:"voile"}); jour(); lire(0, T.copie); lire(1, T.glace); lire(6, T.fond2, F.exact); montrer("eau", P.eau);
      }
      poser(6, null);
      if(nombreFils) {
        passe(T.sImageFond, {prog:P.trait, garder:true, tester:true, melange:"voile"}); jour();
        gl.bindVertexArray(traits); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, nombreFils);
      }
      passe(T.sImageFond, {garder:true, tester:true, melange:"voile"}); jour(); montrer("vitre", P.vitre);
      if(lampes && fiche.heure.lampes>0) {
        passe(T.sImage, {prog:P.halo, garder:true, melange:"plus"}); lire(6, T.fond, F.exact);
        gl.bindVertexArray(vide); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, lampes);
      }
      T.memoire.reverse(); T.sMemoire.reverse();
      passe(T.sMemoire[0], {prog:P.tenir}); gl.uniformMatrix4fv(P.tenir.u("hier"), false, hier); gl.uniform4fv(P.tenir.u("pas"), pas);
      lire(0, T.image, F.exact); lire(1, T.memoire[1]); lire(6, T.fond, F.exact); lire(7, T.chemins, F.exact); plein();
      for(const i of [0, 1]) {
        passe(T.sBave[i], {prog:P.lueur}); gl.uniform2f(P.lueur.u("axe"), i ? 0 : 1/T.bave[0].l, i ? 1/T.bave[0].h : 0); gl.uniform1f(P.lueur.u("seuil"), i ? 0 : .75);
        lire(0, i ? T.bave[0] : T.memoire[0]); plein();
      }
      passe(null, {prog:P.final}); lire(0, T.memoire[0]); lire(1, T.bave[1]); plein();
    }
  };
}
