// Géométrie compacte de Ricochet. Mètres, Z vertical, couleurs sRGB.
const forme = `#version 300 es
precision highp float;
precision highp int;
layout(location=0) in vec3 point;
layout(location=1) in uint normale;
layout(location=2) in vec4 teinte;
layout(location=3) in vec4 enduit;
uniform vec4 base;
uniform vec2 rotation;
uniform vec4 mobile[7];
uniform bool anime;
uniform bool profondeur;
uniform vec3 oeil, avant, droite, haut;
uniform vec2 projection;
uniform vec4 lumiere;
uniform vec3 centre;
uniform float heure;
out vec3 monde, n, ombre;
out vec4 couleur;
flat out float matiere;
vec3 tourne(vec3 p){
 return vec3(rotation.x*p.x-rotation.y*p.y, rotation.y*p.x+rotation.x*p.y,p.z);
}
vec3 place(int i,vec3 p,float w){
 vec4 q=vec4(p,w);
 return vec3(dot(mobile[i],q),dot(mobile[i+1],q),dot(mobile[i+2],q));
}
void main() {
 int u=int(normale);
 vec3 dir=vec3(ivec3((u<<22)>>22,(u<<12)>>22,u>>22))/511.;
 vec3 p=point;
 if(anime){
   vec4 nage=mobile[6];
   if(nage.x!=0.){
     p=place(0,p,1.); dir=place(0,dir,0.);
     float d=clamp((nage.w-p.x)*nage.y,0.,1.);
     p.y+=nage.x*d*d*sin(nage.z-6.283185*d);
   }
   p=place(3,p,1.); dir=place(3,dir,0.);
 }
 monde=base.xyz+tourne(p)*base.w;
 monde.xy+=vec2(.024,.012)*enduit.y*sin(heure*1.6+dot(monde,vec3(.8,.4,.6)));
 n=tourne(dir);
 couleur=teinte;
 matiere=round(enduit.x*255.);
 vec3 l=lumiere.xyz;
 vec3 d=normalize(vec3(-l.y,l.x,0.));
 vec3 b=cross(l,d);
 vec3 s=monde-centre;
 ombre=vec3(dot(d,s),dot(b,s),-dot(l,s))*lumiere.w;
 if(profondeur){gl_Position=vec4(ombre,1.);return;}
 vec3 v=monde-oeil;
 float z=dot(avant,v);
 gl_Position=vec4(dot(droite,v)*projection.x,dot(haut,v)*projection.y,1.0002*z-.060006,z);
}`;
const aplat = `#version 300 es
precision highp float;
precision highp sampler2DShadow;
in vec3 monde,n,ombre;
in vec4 couleur;
flat in float matiere;
uniform vec4 lumiere;
uniform vec3 oeil;
uniform sampler2DShadow soleil;
uniform int style;
uniform bool eau;
uniform float heure;
out vec4 couleurFinale;
float eclaire(float incidence){
 vec3 pt=ombre*.5+.5;
 if(any(greaterThan(abs(ombre),vec3(.998))))return 1.;
 pt.z-=.00048+.0011*(1.-incidence);
 vec2 pas=vec2(0.65)/vec2(textureSize(soleil,0));
 return .25*(texture(soleil,pt+vec3(pas,0))+texture(soleil,pt-vec3(pas,0))
            +texture(soleil,pt+vec3(-pas.x,pas.y,0))+texture(soleil,pt+vec3(pas.x,-pas.y,0)));
}
void main() {
 vec3 N=normalize(n), V=normalize(oeil-monde), L=lumiere.xyz;
 if(dot(N,V)<-.01)N=-N;
 float jour=max(0.,dot(N,L));
 float lum=eclaire(jour);
 float reflet=pow(1.-clamp(dot(N,V),0.,1.),3.);
 float brillant=max(0.,dot(normalize(V+L),N));
 vec3 c=couleur.rgb;
 vec3 ciel=vec3(.69,.78,.93);
 float hemisphere=N.z*.5+.5;
 vec3 remplissage=mix(vec3(.64,.50,.51),ciel,hemisphere);
 vec3 resultat=c*(.83*remplissage+vec3(.54,.46,.34)*lum*(.18+.82*jour));
 if(style==1){
   float velours=pow(1.-max(0.,dot(N,V)),2.);
   resultat+=vec3(.13,.085,.045)*velours+.056*pow(brillant,21.)*lum;
 }
 if(style==2 || matiere==6.) {
   vec3 R=reflect(-V,N);
   float bande=pow(max(0.,1.-abs(R.z-.34)),9.);
   float bord=pow(max(0.,1.-abs(R.x+.7)),12.);
   resultat=c*(.46+.25*hemisphere+.53*jour*lum+.33*bande+.23*bord);
   resultat+=vec3(1.,.86,.60)*(.35*reflet+.68*pow(brillant,65.)*lum+.11*bande);
   if(matiere==10.)resultat=c*1.17;
 }
 if(eau){
   vec2 xy=monde.xy;
   float t=heure;
   float face=abs(N.z);
   float rides=sin(14.*xy.y+4.*sin(4.*xy.x+t)+2.*t)+.67*sin(dot(xy,vec2(5.,23.))-1.4*t);
   float caustique=pow(max(0.,rides*.61),5.)*face;
   // Au bord de la coupe, le verre reste clair pour voir les poissons et le fond.
   resultat=mix(vec3(.015,.53,.74),vec3(.39,.92,.89),clamp(.17+.18*lum+.12*face+.064*rides*face,0.,1.));
   resultat+=.21*caustique+.12*reflet;
   couleurFinale=vec4(resultat, .34+.17*face+.11*reflet);return;
 }
 couleurFinale=vec4(resultat,1.);
}`;
const masque=`#version 300 es
precision highp float;
void main(){}`;

function lier(gl,fragment) {
  const p=gl.createProgram();
  for(const [type,texte] of [[gl.VERTEX_SHADER,forme],[gl.FRAGMENT_SHADER,fragment]]){
    const s=gl.createShader(type);
    gl.shaderSource(s,texte);gl.compileShader(s);
    if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s));
    gl.attachShader(p,s);gl.deleteShader(s);
  }
  gl.linkProgram(p);
  if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));
  const u={};
  for(const nom of ["base","rotation","mobile","anime","profondeur","oeil","avant","droite","haut","projection","lumiere","centre","heure","soleil","style","eau"])
    u[nom]=gl.getUniformLocation(p,nom);
  return {p,u};
}

export function preparer(toile,m,brut,id,fiche){
  const gl=toile.getContext("webgl2",{alpha:true,antialias:true,premultipliedAlpha:true});
  if(!gl)throw Error("La carte graphique ne permet pas d’ouvrir cette visite en WebGL 2.");
  // Une valeur plate se lit sur le premier sommet du triangle, comme dans l’application. Sans cet accord,
  // un navigateur posé sur Metal recopie toutes les formes à chaque image.
  const plat=gl.getExtension("WEBGL_provoking_vertex");
  plat?.provokingVertexWEBGL(plat.FIRST_VERTEX_CONVENTION_WEBGL);
  const ombres=lier(gl,masque), couleurs=lier(gl,aplat);
  const plans=new DataView(brut);
  const zone=i=>{
    const j=128+i*16, debut=Number(plans.getBigUint64(j,true));
    const nombre=plans.getUint32(j+8,true), pas=plans.getUint32(j+12,true);
    return {debut,nombre,pas};
  };
  for (const [i,cible] of [[0,gl.ARRAY_BUFFER],[1,gl.ELEMENT_ARRAY_BUFFER]]){
    const {debut,nombre,pas}=zone(i);
    gl.bindBuffer(cible,gl.createBuffer());
    gl.bufferData(cible,new Uint8Array(brut,debut,nombre*pas),gl.STATIC_DRAW);
  }
  for(let i=0;i<4;i++)gl.enableVertexAttribArray(i);
  gl.vertexAttribPointer(0,3,gl.FLOAT,false,24,0);
  gl.vertexAttribIPointer(1,1,gl.UNSIGNED_INT,24,12);
  gl.vertexAttribPointer(2,4,gl.UNSIGNED_BYTE,true,24,16);
  gl.vertexAttribPointer(3,4,gl.UNSIGNED_BYTE,true,24,20);
  const objets=[],eau=[];
  const groupes=zone(3);
  for(let i=0;i<groupes.nombre;i++){
    const b=new Uint32Array(brut,groupes.debut+i*groupes.pas+32,10);
    if(b[3]!==0 && b[3]!==1)throw Error("Passage de dessin inconnu.");
    for(let k=0;k<b[2];k++) (b[3]===1?eau:objets).push({pose:b[1]+k,indices:b.slice(4,7),n:b.slice(7,10)});
  }
  const taille=1536;
  const carte=gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D,carte);
  gl.texStorage2D(gl.TEXTURE_2D,1,gl.DEPTH_COMPONENT24,taille,taille);
  for(const [option,valeur] of [[gl.TEXTURE_COMPARE_MODE,gl.COMPARE_REF_TO_TEXTURE],[gl.TEXTURE_COMPARE_FUNC,gl.LEQUAL],
    [gl.TEXTURE_MIN_FILTER,gl.LINEAR],[gl.TEXTURE_MAG_FILTER,gl.LINEAR],[gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE],[gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE]])
    gl.texParameteri(gl.TEXTURE_2D,option,valeur);
  const fbo=gl.createFramebuffer();
  gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);
  gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,carte,0);
  gl.drawBuffers([gl.NONE]);gl.readBuffer(gl.NONE);
  if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE) throw Error("Carte d’ombre indisponible.");
  gl.enable(gl.DEPTH_TEST);
  const rayon={postier:4.7,rouages:6.5,estuaire:13.6}[id];
  const direction=[...fiche.soleil,1];
  const l=Math.hypot(...direction),soleil=direction.map(x=>x/l);
  const style={postier:1,rouages:2,estuaire:3}[id];
  const poses=m._poses(),anim=m._affectations(),mobiles=m._mobiles();
  const modeLeger=gl.getParameter(gl.MAX_TEXTURE_SIZE)<4096;
  let niveau=modeLeger?1:0, derniers=0,lentes=0;
  function dessiner(liste,u,detail,mem){
    for(const o of liste){
      const offset=poses+o.pose*32;
      gl.uniform4fv(u.base,new Float32Array(mem,offset,4));
      gl.uniform2fv(u.rotation,new Float32Array(mem,offset+16,2));
      const mouvement=new Uint32Array(mem,anim+o.pose*4,1)[0];
      gl.uniform1i(u.anime,mouvement!==0);
      if(mouvement) gl.uniform4fv(u.mobile,new Float32Array(mem,mobiles+(mouvement-1)*112,28));
      const i=o.n[detail]?detail:0;
      gl.drawElements(gl.TRIANGLES,o.n[i],gl.UNSIGNED_INT,o.indices[i]*4);
    }
  }
  function commun({p,u},temps,prof){
    gl.useProgram(p);
    gl.uniform1i(u.profondeur,prof);
    gl.uniform3fv(u.centre,fiche.accueil.centre);
    gl.uniform4f(u.lumiere,...soleil,1/rayon);
    gl.uniform1f(u.heure,temps);
  }
  return function dessine(temps,vue){
    const mem=m.HEAPU8.buffer;
    if(derniers && temps-derniers>.047) lentes++;
    else lentes=Math.max(0,lentes-1);
    if(lentes>14){niveau=1;lentes=0;}
    derniers=temps;
    gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);
    gl.bindTexture(gl.TEXTURE_2D,null);
    gl.viewport(0,0,taille,taille);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    commun(ombres,temps,true);
    gl.enable(gl.POLYGON_OFFSET_FILL);gl.polygonOffset(1.45,2);
    dessiner(objets,ombres.u,1,mem);
    gl.disable(gl.POLYGON_OFFSET_FILL);
    gl.bindFramebuffer(gl.FRAMEBUFFER,null);
    gl.bindTexture(gl.TEXTURE_2D,carte);
    gl.viewport(0,0,toile.width,toile.height);
    gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
    commun(couleurs,temps,false);
    const u=couleurs.u;
    gl.uniform1i(u.style,style);gl.uniform1i(u.soleil,0);
    for(const [i,nom] of ["oeil","avant","droite","haut"].entries())gl.uniform3fv(u[nom],vue.subarray(3*i,3*i+3));
    const y=1/Math.tan(vue[12]*.5);
    gl.uniform2f(u.projection,y*toile.height/toile.width,y);
    gl.uniform1i(u.eau,false);
    dessiner(objets,u,niveau,mem);
    if(eau.length){
      gl.uniform1i(u.eau,true);
      gl.enable(gl.BLEND);
      gl.blendFuncSeparate(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA,gl.ONE,gl.ONE_MINUS_SRC_ALPHA);
      dessiner(eau,u,niveau,mem);
      gl.disable(gl.BLEND);
    }
  }
}
