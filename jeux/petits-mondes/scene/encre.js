// L'enchaînement des passes du style Encre, dans l'ordre de l'application. Rien ici n'est propre à un lieu.
import nuanceurs from "./nuanceurs.js";
import {constantes} from "./constantes.js";

// Une place fixe par texture. Deux sortes de lecture ne se partagent jamais la même.
const PLACES=["peinture","volumes","profondeur","hauteurs","soleil","sommet","atlasCiel","miroirVille","dessous","fond",
  "pieds","ombreMobile","toitMobile","jpPoses"];
const place=n=>n==="jpTraits" ? 15 : n==="couleur" ? 0 : PLACES.indexOf(n);
const OMBRE=1024;
const VILLE=3;
const LISTES={ombres:0, reflets:1, sec:2, ciel:3, traits:4, eau:5, flaques:6, verre:7};

export async function preparer(toile, m, fiche, style, avancement=()=>{}) {
  const gl=toile.getContext("webgl2", {alpha:false, antialias:false, depth:false, stencil:false, powerPreference:"high-performance"});
  if(!gl) throw Error("Ce navigateur n’ouvre pas WebGL 2, dont le dessin a besoin.");
  // Une valeur plate se lit sur le premier sommet du triangle, comme dans l'application. Sans cet accord,
  // un navigateur posé sur Metal recopie toutes les formes à chaque image, et Safari y épuise la carte graphique.
  const plat=gl.getExtension("WEBGL_provoking_vertex");
  plat?.provokingVertexWEBGL(plat.FIRST_VERTEX_CONVENTION_WEBGL);
  const flottant=gl.getExtension("EXT_color_buffer_float") || gl.getExtension("EXT_color_buffer_half_float");
  const parallele=gl.getExtension("KHR_parallel_shader_compile");
  const coteMaximal=gl.getParameter(gl.MAX_TEXTURE_SIZE);
  const base=m._entete();
  const vueDe=(type, ou, n)=>new type(m.HEAPU8.buffer, ou, n);

  // En-tête du monde, dans la disposition de Encre.h.
  const tete=new DataView(m.HEAPU8.buffer, base, 768);
  const plage=i=>{
    const o=i<16 ? 128+16*i : 512+48+16*(i-16);
    return {ou:base+Number(tete.getBigUint64(o,true)), n:tete.getUint32(o+8,true), pas:tete.getUint32(o+12,true)};
  };
  const coteOmbre=tete.getUint32(28,true), cotePluie=tete.getUint32(492,true);
  const suite={
    ambiance:tete.getUint32(512,true),
    soleil:[tete.getFloat32(528,true), tete.getFloat32(532,true)],
    eau:tete.getFloat32(512+160+4,true)
  };
  const effet=n=>fiche.effets?.[n]?.some(x=>x>0)??false;
  const sousEau=effet("eau") || effet("ecume"), contacts=effet("pieds") && !!flottant;
  const definitions=constantes(contacts ? fiche : {...fiche, effets:{...fiche.effets, pieds:[0,0,0]}}, style, suite);

  // MARK: programmes
  const programmes={};
  function lancer(cle, nom, mobile=false) {
    const p=gl.createProgram();
    for(const [type, texte] of [[gl.VERTEX_SHADER, nuanceurs[nom].sommet], [gl.FRAGMENT_SHADER, nuanceurs[nom].fragment]]) {
      const s=gl.createShader(type);
      gl.shaderSource(s, texte.replace("//CONSTANTES", ()=>(mobile ? "#define MOBILE\n" : "")+definitions));
      gl.compileShader(s);
      gl.attachShader(p, s);
      gl.deleteShader(s);
    }
    gl.linkProgram(p);
    programmes[cle]={p, nom:cle};
  }
  // Une pièce peut bouger par la fiche du monde ou par sa seule règle. Le moteur connaît les deux.
  const mondeMobile=new Uint32Array(m.HEAPU8.buffer, m._preparer(16, 10, 1, 1), 240)[225]>0;
  const fixes=["forme","eau","fond","vitre","miroir","trait"];
  for(const nom of fixes) { lancer(nom, nom); if(mondeMobile) lancer(nom+"Mobile", nom, true); }
  if(mondeMobile) lancer("carteMobile", "carte", true);
  for(const nom of ["dessin","halo","tirage", ...(contacts?["pieds"]:[])]) lancer(nom, nom);
  if(plage(20).n) lancer("rayon", "rayon");
  const pluie=suite.ambiance===0 || suite.ambiance===2;
  if(pluie) lancer("pluie", "pluie");
  const liste=Object.values(programmes);
  if(parallele) while(true) {
    const prets=liste.filter(q=>gl.getProgramParameter(q.p, parallele.COMPLETION_STATUS_KHR)).length;
    avancement(prets/liste.length);
    if(prets===liste.length) break;
    await new Promise(r=>setTimeout(r, 30));
  }
  for(const q of liste) {
    if(!gl.getProgramParameter(q.p, gl.LINK_STATUS)) {
      const notes=gl.getAttachedShaders(q.p).map(s=>gl.getShaderInfoLog(s)).join("\n");
      throw Error("Dessin « "+q.nom+" » : "+(notes.trim() || gl.getProgramInfoLog(q.p)));
    }
    q.u={};
    gl.useProgram(q.p);
    for(let i=0, n=gl.getProgramParameter(q.p, gl.ACTIVE_UNIFORMS); i<n; i++) {
      const {name, type}=gl.getActiveUniform(q.p, i), nom=name.replace("[0]", ""), ou=gl.getUniformLocation(q.p, name);
      const k=place(nom);
      if(k>=0 && [gl.SAMPLER_2D, gl.SAMPLER_2D_SHADOW, gl.UNSIGNED_INT_SAMPLER_2D].includes(type)) { gl.uniform1i(ou, k); continue; }
      q.u[nom]={ou, poser:{
        [gl.FLOAT]:v=>gl.uniform1f(ou,v), [gl.INT]:v=>gl.uniform1i(ou,v), [gl.BOOL]:v=>gl.uniform1i(ou,v),
        [gl.FLOAT_VEC2]:v=>gl.uniform2fv(ou,v), [gl.FLOAT_VEC3]:v=>gl.uniform3fv(ou,v), [gl.FLOAT_VEC4]:v=>gl.uniform4fv(ou,v),
        [gl.INT_VEC2]:v=>gl.uniform2iv(ou,v), [gl.INT_VEC4]:v=>gl.uniform4iv(ou,v), [gl.FLOAT_MAT4]:v=>gl.uniformMatrix4fv(ou,false,v)
      }[type]};
    }
  }

  // MARK: tables et cartes
  const lisse=(filtre, compare=false)=>{
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, filtre);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filtre);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    if(compare) {
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_FUNC, gl.LEQUAL);
    }
  };
  let octetsPuce=0;
  const OCTETS={[gl.RGBA8]:4, [gl.R8]:1, [gl.DEPTH_COMPONENT16]:2, [gl.DEPTH_COMPONENT24]:4, [gl.RGBA16F]:8, [gl.RGBA32F]:16, [gl.RG32UI]:8};
  function texture(l, h, format, filtre=gl.NEAREST, compare=false) {
    const t=gl.createTexture();
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texStorage2D(gl.TEXTURE_2D, 1, format, l, h);
    lisse(filtre, compare);
    octetsPuce+=OCTETS[format]*l*h;
    return {t, l, h, format};
  }
  const FLUX={
    [gl.R8]:[gl.RED, gl.UNSIGNED_BYTE, Uint8Array], [gl.DEPTH_COMPONENT16]:[gl.DEPTH_COMPONENT, gl.UNSIGNED_SHORT, Uint16Array],
    [gl.RGBA32F]:[gl.RGBA, gl.FLOAT, Float32Array], [gl.RG32UI]:[gl.RG_INTEGER, gl.UNSIGNED_INT, Uint32Array], [gl.RGBA8]:[gl.RGBA, gl.UNSIGNED_BYTE, Uint8Array]
  };
  gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
  function carte(ou, cote, format, filtre, compare, reduire) {
    // Une carte trop grande pour la puce garde la plus haute des hauteurs de chaque case.
    const [canaux, genre, Type]=FLUX[format];
    let r=1;
    while(cote/r>Math.min(coteMaximal, reduire||coteMaximal)) r*=2;
    const c=Math.floor(cote/r);
    let source=vueDe(Type, ou, cote*cote);
    if(r>1) {
      const petit=new Type(c*c);
      for(let y=0;y<c;y++) for(let x=0;x<c;x++) {
        let v=source[y*r*cote+x*r];
        if(format!==gl.R8) for(let j=0;j<r;j++) for(let i=0;i<r;i++) v=Math.min(v, source[(y*r+j)*cote+x*r+i]);
        petit[y*c+x]=v;
      }
      source=petit;
    }
    const t=texture(c, c, format, filtre, compare);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, c, c, canaux, genre, source);
    return t;
  }
  function table(ou, nombre, mots, format, largeur) {
    // `mots` valeurs de quatre octets par élément, `largeur` textures de large.
    const parTexel=format===gl.RG32UI ? 2 : 4, texels=Math.max(1, nombre*mots/parTexel), h=Math.ceil(texels/largeur);
    const [canaux, genre, Type]=FLUX[format];
    const t=texture(largeur, h, format);
    const plein=new Type(largeur*h*parTexel);
    const ecrire=source=>{
      if(nombre) plein.set(vueDe(Type, source, nombre*mots));
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, t.t);
      gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, largeur, h, canaux, genre, plein);
    };
    if(ou) ecrire(ou);
    return {...t, ecrire};
  }
  const relief=carte(plage(15).ou, cotePluie, gl.DEPTH_COMPONENT16, gl.NEAREST);
  const matieres=carte(plage(10).ou, cotePluie, gl.R8, gl.NEAREST);
  const ombre=carte(plage(11).ou, coteOmbre, gl.DEPTH_COMPONENT16, gl.LINEAR, true);
  const p2=plage(2);
  // Une pose tient en deux cases : place et échelle, puis rotation, numéro et drapeaux.
  // Une pose de plus, au repos, sert aux sections fermées au bord de la dalle.
  const rangees=Math.ceil((p2.n+1)/512), lotPoses=new Float32Array(rangees*512*8);
  lotPoses.set([0,0,0,1,1,0,0,0], 8*p2.n);
  for(let i=0;i<p2.n;i++) {
    lotPoses.set(vueDe(Float32Array, p2.ou+32*i, 6), 8*i);
    lotPoses.set(vueDe(Uint32Array, p2.ou+32*i+24, 2), 8*i+6);
  }
  const poses=texture(1024, rangees, gl.RGBA32F);
  gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 1024, poses.h, gl.RGBA, gl.FLOAT, lotPoses);
  const traits=plage(4).n ? table(plage(4).ou, plage(4).n, 8, gl.RGBA32F, 4096) : null;
  // L'atlas du ciel, sur la ville seulement.
  const largeurCiel=m._largeurAtlas(), atlas=largeurCiel ? texture(largeurCiel, m._hauteurAtlas(), gl.RGBA8, gl.LINEAR) : null;
  if(atlas) {
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, atlas.l, atlas.h, gl.RGBA, gl.UNSIGNED_BYTE, vueDe(Uint8Array, m._atlas(), atlas.l*atlas.h*4));
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.REPEAT);
  }
  const uni=(format, valeur, compare)=>{
    const t=texture(1, 1, format, gl.NEAREST, compare), [canaux, genre, Type]=FLUX[format];
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 1, 1, canaux, genre, new Type(valeur));
    return t;
  };
  const vide=uni(gl.RGBA8, [0,0,0,0]), loin=uni(gl.DEPTH_COMPONENT16, [65535]), loinCompare=uni(gl.DEPTH_COMPONENT16, [65535], true);

  const formes=gl.createVertexArray();
  gl.bindVertexArray(formes);
  for(const [i, cible] of [[0, gl.ARRAY_BUFFER], [1, gl.ELEMENT_ARRAY_BUFFER]]) {
    const q=plage(i);
    gl.bindBuffer(cible, gl.createBuffer());
    gl.bufferData(cible, vueDe(Uint8Array, q.ou, q.n*q.pas), gl.STATIC_DRAW);
    octetsPuce+=q.n*q.pas;
  }
  const sommets=()=>{
    for(let i=0;i<4;i++) gl.enableVertexAttribArray(i);
    gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 24, 0);
    gl.vertexAttribPointer(1, 4, gl.INT_2_10_10_10_REV, true, 24, 12);
    gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 24, 16);
    gl.vertexAttribPointer(3, 4, gl.UNSIGNED_BYTE, true, 24, 20);
  };
  sommets();
  const sections=gl.createVertexArray(), tamponSections=gl.createBuffer();
  gl.bindVertexArray(sections);
  gl.bindBuffer(gl.ARRAY_BUFFER, tamponSections);
  sommets();
  const nu=gl.createVertexArray();
  // Une ligne par lampe, vapeur, goutte ou faisceau.
  function rangee(programme, noms) {
    const vao=gl.createVertexArray(), tampon=gl.createBuffer(), pas=16*noms.length;
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, tampon);
    noms.forEach((n, k)=>{
      const i=gl.getAttribLocation(programmes[programme].p, n);
      if(i<0) return;
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i, 4, gl.FLOAT, false, pas, 16*k);
      gl.vertexAttribDivisor(i, 1);
    });
    gl.bindVertexArray(null);
    return (ou, n)=>{
      gl.bindVertexArray(vao);
      gl.bindBuffer(gl.ARRAY_BUFFER, tampon);
      gl.bufferData(gl.ARRAY_BUFFER, vueDe(Float32Array, ou, n*pas/4), gl.DYNAMIC_DRAW);
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, n);
      compte.appels++;
    };
  }
  const semerHalos=rangee("halo", ["lanterne"]);
  const semerRayons=programmes.rayon && rangee("rayon", ["origine","direction"]);
  const semerGouttes=pluie && rangee("pluie", ["source","pointBas"]);

  // MARK: cibles
  function cible(couleurs, profondeur) {
    const f=gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, f);
    couleurs.forEach((c, i)=>gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0+i, gl.TEXTURE_2D, c.t, 0));
    if(profondeur) gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, profondeur.t, 0);
    gl.drawBuffers(couleurs.length ? couleurs.map((_, i)=>gl.COLOR_ATTACHMENT0+i) : [gl.NONE]);
    if(!couleurs.length) gl.readBuffer(gl.NONE);
    if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE) throw Error("La puce graphique refuse une des images du dessin.");
    const taille=couleurs[0]??profondeur;
    return {f, l:taille.l, h:taille.h};
  }
  let ombreMobile=null, toitMobile=null, toitCote=0, versOmbre, versToit;
  if(mondeMobile) {
    ombreMobile=texture(OMBRE, OMBRE, gl.DEPTH_COMPONENT24, gl.LINEAR, true);
    versOmbre=cible([], ombreMobile);
  }
  function toit(cote) {
    if(!mondeMobile || cote===toitCote) return;
    if(toitMobile) { gl.deleteTexture(toitMobile.t); gl.deleteFramebuffer(versToit.f); octetsPuce-=4*toitCote**2; toitMobile=null; }
    toitCote=cote;
    if(!cote) return;
    toitMobile=texture(cote, cote, gl.DEPTH_COMPONENT24);
    versToit=cible([], toitMobile);
  }
  let ecran=null;
  function tailler(l, h) {
    if(ecran?.l===l && ecran.h===h) return;
    if(ecran) {
      for(const t of ecran.textures) { gl.deleteTexture(t.t); octetsPuce-=OCTETS[t.format]*t.l*t.h; }
      for(const c of ecran.cibles) gl.deleteFramebuffer(c.f);
    }
    const textures=[], cibles=[];
    const t=(...a)=>{ const r=texture(...a); textures.push(r); return r; }, c=(...a)=>{ const r=cible(...a); cibles.push(r); return r; };
    const dl=(l+1)>>1, dh=(h+1)>>1;
    ecran={l, h, textures, cibles};
    ecran.peinture=t(l, h, gl.RGBA8); ecran.volumes=t(l, h, gl.RGBA8);
    ecran.profondeur=t(l, h, gl.DEPTH_COMPONENT24);
    ecran.couleur=t(l, h, gl.RGBA8, gl.LINEAR);
    ecran.formes=c([ecran.peinture, ecran.volumes], ecran.profondeur);
    ecran.papier=c([ecran.couleur]);
    ecran.calque=c([ecran.couleur], ecran.profondeur);
    ecran.miroir=t(dl, dh, gl.RGBA8, gl.LINEAR);
    ecran.versMiroir=c([ecran.miroir], t(dl, dh, gl.DEPTH_COMPONENT24));
    if(contacts) { ecran.pieds=t(dl, dh, gl.RGBA16F); ecran.versPieds=c([ecran.pieds]); }
    if(sousEau) {
      ecran.dessous=t(l, h, gl.RGBA8, gl.LINEAR); ecran.fond=t(l, h, gl.DEPTH_COMPONENT24);
      ecran.avantEau=c([ecran.dessous], ecran.fond);
    }
  }

  // MARK: une image
  const compte={passes:0, appels:0, triangles:0};
  const lier=(nom, t)=>{ gl.activeTexture(gl.TEXTURE0+place(nom)); gl.bindTexture(gl.TEXTURE_2D, t.t); };
  const ETATS={
    ecrit:()=>{ gl.enable(gl.DEPTH_TEST); gl.depthMask(true); gl.depthFunc(gl.LESS); gl.disable(gl.BLEND); },
    lit:()=>{ gl.enable(gl.DEPTH_TEST); gl.depthMask(false); gl.depthFunc(gl.LEQUAL); gl.enable(gl.BLEND); },
    pareil:()=>{ gl.enable(gl.DEPTH_TEST); gl.depthMask(false); gl.depthFunc(gl.EQUAL); gl.enable(gl.BLEND); },
    sans:()=>{ gl.disable(gl.DEPTH_TEST); gl.depthMask(false); gl.disable(gl.BLEND); },
    voile:()=>{ gl.disable(gl.DEPTH_TEST); gl.depthMask(false); gl.enable(gl.BLEND); }
  };
  gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  function passe(c) {
    gl.bindFramebuffer(gl.FRAMEBUFFER, c?.f??null);
    gl.viewport(0, 0, c?.l??toile.width, c?.h??toile.height);
    compte.passes++;
  }
  function choisir(nom, reglages) {
    const q=programmes[nom];
    if(!q) throw Error("Dessin absent : "+nom);
    gl.useProgram(q.p);
    for(const k in reglages) q.u[k]?.poser(reglages[k]);
    return q.u;
  }
  const plein=()=>{ gl.bindVertexArray(nu); gl.drawArrays(gl.TRIANGLES, 0, 3); compte.appels++; };

  function dessiner(l, h, densite, qualite={}) {
    const {finesse=1, coteToit=2048, mobiles:ombresMobiles=true}=qualite;
    tailler(l, h);
    toit(coteToit);
    const ici=m._preparer(l, h, densite, finesse), mots=vueDe(Uint32Array, ici, 240), nombres=vueDe(Float32Array, ici, 240);
    compte.passes=compte.appels=0;
    const vec=(o, n=4)=>nombres.slice(o, o+n);
    const cadre=vec(0,16), inverse=vec(16,16), oeil=vec(32), avant=vec(36), rendu=vec(40), vue=vec(44);
    const terrain=vec(48), ombres=vec(52), altitude=vec(56), chutes=vec(60,12), envers=vec(72,16), baies=vec(92,96);
    const points=Math.max(1, densite);
    const reglages={
      cadre, inverseCadre:inverse, oeil:oeil.slice(0,3), avant:avant.slice(0,3), pas:avant[3]*points, perspective:1,
      carte:terrain, ombres, zCarte:altitude.slice(0,2), chutes, t:rendu[2], pluie:rendu[3], part:vue[0],
      rendu:[l/points, h/points], pixels:[l,h], aa:Math.round(points), nombreBaies:nombres[88], baie:baies
    };
    const ou=i=>mots[208+2*i], combien=i=>mots[209+2*i];
    const champ=i=>mots[224+i];
    ["astre","bord","ombre","brume","papier"].forEach((n, i)=>{ reglages["heure."+n]=vec(188+4*i); });
    reglages.decoupe=suite.ambiance===VILLE ? vue[3] : 1e5;
    const [mobiles, , , , lampes, nombreLampes, vapeurs, nombreVapeurs, gouttes, nombreGouttes, faisceaux, nombreFaisceaux, lac, triangles, bord, nombreBord]=
      Array.from({length:16}, (_, i)=>champ(i));
    compte.triangles=triangles;
    lier("hauteurs", relief); lier("sommet", matieres); lier("soleil", ombre);
    lier("atlasCiel", atlas??vide); lier("jpPoses", poses);
    lier("ombreMobile", loinCompare); lier("toitMobile", loin);
    lier("peinture", vide); lier("volumes", vide); lier("profondeur", loin); lier("pieds", vide); lier("miroirVille", vide); lier("dessous", vide); lier("fond", loin);

    function montrer(rang, nom, plus, garder=()=>true) {
      const n=combien(rang);
      if(!n) return;
      const lots=vueDe(Uint32Array, ou(rang), n*10);
      gl.bindVertexArray(formes);
      for(const mobile of [false, true]) {
        let u=null;
        for(let k=0;k<n;k++) {
          const a=10*k;
          if(!!lots[a+4]!==mobile || !garder(lots, a)) continue;
          u??=choisir(mobile ? nom+"Mobile" : nom, plus ? {...reglages, ...plus} : reglages);
          u.premierePose.poser(lots[a+3]);
          u.flaque?.poser(lots[a+5]&1);
          if(mobile) {
            gl.uniform4fv(u.mobile.ou, vueDe(Float32Array, mobiles+112*(lots[a+4]-1), 28));
          }
          gl.drawElementsInstanced(gl.TRIANGLES, lots[a], gl.UNSIGNED_INT, 4*lots[a+1], lots[a+2]);
          compte.appels++;
        }
      }
    }
    // Les ombres de ce qui bouge, puis son dessus.
    if(mondeMobile && ombresMobiles) {
      ETATS.ecrit();
      passe(versOmbre); gl.clear(gl.DEPTH_BUFFER_BIT);
      montrer(LISTES.ombres, "carte", {carte:ombres, inclinaison:suite.soleil}, (lots, a)=>!(lots[a+5]&256));
      lier("ombreMobile", ombreMobile);
      if(toitMobile) {
        passe(versToit); gl.clear(gl.DEPTH_BUFFER_BIT);
        montrer(LISTES.ombres, "carte", {carte:terrain, inclinaison:[0,0]});
        lier("toitMobile", toitMobile);
      }
    }
    gl.clearColor(0, 0, 0, 0);
    if(lac) {
      ETATS.ecrit();
      passe(ecran.versMiroir); gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
      montrer(LISTES.reflets, "miroir", {cadre:envers});
    }
    ETATS.ecrit();
    passe(ecran.formes); gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
    montrer(LISTES.sec, "forme");
    montrer(LISTES.ciel, "forme");
    if(nombreBord) {
      const u=choisir("forme", reglages);
      u.premierePose.poser(p2.n);
      gl.bindVertexArray(sections);
      gl.bindBuffer(gl.ARRAY_BUFFER, tamponSections);
      gl.bufferData(gl.ARRAY_BUFFER, vueDe(Uint8Array, bord, 24*nombreBord), gl.DYNAMIC_DRAW);
      gl.drawArrays(gl.TRIANGLES, 0, nombreBord); compte.appels++;
    }
    ETATS.sans();
    lier("peinture", ecran.peinture); lier("volumes", ecran.volumes); lier("profondeur", ecran.profondeur);
    if(contacts) {
      passe(ecran.versPieds);
      choisir("pieds", reglages); plein();
      lier("pieds", ecran.pieds);
    }
    passe(ecran.papier);
    choisir("dessin", reglages); plein();

    if(combien(LISTES.traits)) {
      passe(ecran.calque); ETATS.lit();
      lier("profondeur", loin); lier("jpTraits", traits);
      const n=combien(LISTES.traits), lots=vueDe(Uint32Array, ou(LISTES.traits), n*10);
      gl.bindVertexArray(nu);
      for(let k=0;k<n;k++) {
        const a=10*k, mobile=!!lots[a+4], u=choisir(mobile ? "traitMobile" : "trait", reglages);
        u.premierePose.poser(lots[a+3]); u.premierTrait.poser(lots[a+1]); u.nombreTraits.poser(lots[a]);
        if(mobile) gl.uniform4fv(u.mobile.ou, vueDe(Float32Array, mobiles+112*(lots[a+4]-1), 28));
        gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, lots[a]*lots[a+2]);
        compte.appels++;
      }
    }
    if(combien(LISTES.eau) || combien(LISTES.flaques)) {
      lier("profondeur", loin);
      if(sousEau) {
        gl.bindFramebuffer(gl.READ_FRAMEBUFFER, ecran.calque.f); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, ecran.avantEau.f);
        gl.blitFramebuffer(0, 0, l, h, 0, 0, l, h, gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT, gl.NEAREST);
        lier("dessous", ecran.dessous); lier("fond", ecran.fond);
      }
      if(lac) lier("miroirVille", ecran.miroir);
      passe(ecran.calque); ETATS.ecrit();
      gl.colorMask(false, false, false, false);
      montrer(LISTES.eau, "fond"); montrer(LISTES.flaques, "fond");
      gl.colorMask(true, true, true, true);
      ETATS.pareil();
      montrer(LISTES.eau, "eau"); montrer(LISTES.flaques, "eau");
    }
    passe(ecran.papier); ETATS.voile();
    lier("profondeur", ecran.profondeur);
    for(const [effet, source, n] of [[0, lampes, nombreLampes], [1, lampes, suite.ambiance===0 ? nombreLampes : 0], [2, vapeurs, nombreVapeurs]]) {
      if(!n) continue;
      choisir("halo", {...reglages, effet});
      semerHalos(source, n);
    }
    if(nombreFaisceaux) { choisir("rayon", reglages); semerRayons(faisceaux, nombreFaisceaux); }
    if(combien(LISTES.verre) || pluie) {
      lier("profondeur", loin);
      passe(ecran.calque); ETATS.lit();
      montrer(LISTES.verre, "vitre");
      if(pluie) {
        const cote=altitude[2]|0;
        choisir("pluie", {...reglages, grille:[cote,cote], toiture:0});
        gl.bindVertexArray(nu); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, cote*cote); compte.appels++;
        if(nombreGouttes && suite.ambiance===0) { choisir("pluie", {...reglages, toiture:1}); semerGouttes(gouttes, nombreGouttes); }
      }
    }
    // L'image finie, ramenée à la taille de la page.
    passe(null); ETATS.sans();
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, ecran.couleur.t);
    choisir("tirage", {pixels:[toile.width, toile.height]}); plein();
  }
  return {gl, dessiner, compte, suite, taille:()=>octetsPuce, erreur:()=>gl.getError()};
}
