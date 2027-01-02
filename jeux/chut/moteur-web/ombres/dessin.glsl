// Ce que WebGL 2 ajoute autour des formules de Gravure.h. sources/nuanceurs.py réunit les deux pour la page.
//@tete
#version 300 es
precision highp float; precision highp int; precision highp sampler2D; precision highp sampler2DShadow; precision highp usampler2D;
#define GV_GLSL
#define float2 vec2
#define float3 vec3
#define float4 vec4
#define JPVec4 vec4
#define JPMatrice mat4
//@formules
layout(std140) uniform Cadre { GVCadre c; };
vec4 gvProfondeur(vec4 p){return vec4(p.xy,2.*p.z-p.w,p.w);}
float gvFeu(vec3 p,float sinon){ float d=1.44; for(int i=0;i<int(c.etat.z);++i){ vec3 l=c.lieux[i].xyz-p; float k=dot(l,l); if(k<d){d=k;sinon=c.forces[i].w;} } return sinon; }
vec3 gv10(uint v){return vec3(int(v<<22)>>22,int(v<<12)>>22,int(v<<2)>>22)/511.;}
//@forme.vert
uniform vec4 objet[4]; uniform int debut; uniform usampler2D poses;
layout(location=0) in vec3 position; layout(location=1) in uint normale; layout(location=2) in vec4 couleur; layout(location=3) in vec4 encre;
out vec3 p,n,q,m,fil; out float clair,creux; flat out vec4 e; flat out float grain;
vec3 tourner(vec3 a,vec2 tour){return vec3(a.x*tour.x-a.y*tour.y,a.y*tour.x+a.x*tour.y,a.z);}
void main(){
    vec4 pose=uintBitsToFloat(texelFetch(poses,ivec2(0,debut+gl_InstanceID),0)); uvec4 code=texelFetch(poses,ivec2(1,debut+gl_InstanceID),0); vec2 tour=uintBitsToFloat(code.xy); float numero=float(code.z%4096u);
    q=pose.xyz+pose.w*tourner(position,tour); m=tourner(gv10(normale),tour);
    vec4 h=vec4(q,1.); p=vec3(dot(objet[0],h),dot(objet[1],h),dot(objet[2],h));
    n=vec3(dot(objet[0].xyz,m),dot(objet[1].xyz,m),dot(objet[2].xyz,m));
    clair=dot(couleur.rgb,vec3(.299,.587,.114)); creux=0.; fil=vec3(0.); grain=0.;
    e=vec4(gvMatiere(round(encre.x*255.),0.),mod(encre.w*255.+numero*71.,256.)/255.,0.,objet[3].y);
    if(e.x==10.) e.w=gvFeu(p,e.w);
    gl_Position=gvProfondeur(c.cadre*vec4(p,1.));
}
//@peau.vert
uniform vec4 objet[4]; uniform sampler2D os;
layout(location=0) in vec3 position; layout(location=1) in uint normale; layout(location=2) in vec4 couleur; layout(location=3) in vec4 encre; layout(location=4) in uint sens; layout(location=5) in uint quels; layout(location=6) in uint poids;
out vec3 p,n,q,m,fil; out float clair,creux; flat out vec4 e; flat out float grain;
void main(){
    vec4 a=vec4(0.),b=a,d=a;
    for(int i=0;i<4;++i){ float k=float((poids>>(8*i))&255u)/255.; int j=int((quels>>(8*i))&255u); a+=k*texelFetch(os,ivec2(0,j),0); b+=k*texelFetch(os,ivec2(1,j),0); d+=k*texelFetch(os,ivec2(2,j),0); }
    q=position; m=gv10(normale); vec4 h=vec4(q,1.); vec3 r=vec3(dot(a,h),dot(b,h),dot(d,h)),o=normalize(vec3(dot(a.xyz,m),dot(b.xyz,m),dot(d.xyz,m)));
    fil=vec3(int(sens<<24)>>24,int(sens<<16)>>24,int(sens<<8)>>24)/127.; creux=float(sens>>24)/255.; 
    clair=dot(couleur.rgb,vec3(.299,.587,.114));
    float g=objet[3].x; grain=gvGrain(round(encre.x*255.),g); if(grain>.5) q=gvPlisser(q,m,fil,creux); e=vec4(gvMatiere(round(encre.x*255.),g),(g>1.5?.9:encre.w),g,objet[3].y);
    if(g>.5&&g<1.5){ p=r; n=o; vec4 z=c.tenu*vec4(r,1.); z.z*=GV_FOND_TENU; gl_Position=gvProfondeur(z); }
    else { h=vec4(r,1.); p=vec3(dot(objet[0],h),dot(objet[1],h),dot(objet[2],h)); n=vec3(dot(objet[0].xyz,o),dot(objet[1].xyz,o),dot(objet[2].xyz,o)); gl_Position=gvProfondeur(c.cadre*vec4(p,1.)); }
}
//@ombre.vert
uniform mat4 vue; uniform vec4 objet[4]; uniform int debut; uniform usampler2D poses; layout(location=0) in vec3 position; layout(location=3) in vec4 encre;
void main(){ vec4 pose=uintBitsToFloat(texelFetch(poses,ivec2(0,debut+gl_InstanceID),0)); vec2 tour=uintBitsToFloat(texelFetch(poses,ivec2(1,debut+gl_InstanceID),0).xy); float w=round(encre.x*255.); if(w==10.||w==13.){gl_Position=vec4(2.,2.,2.,1.);return;} vec3 q=pose.xyz+pose.w*vec3(position.x*tour.x-position.y*tour.y,position.y*tour.x+position.x*tour.y,position.z); vec4 h=vec4(q,1.);
    gl_Position=gvProfondeur(vue*vec4(dot(objet[0],h),dot(objet[1],h),dot(objet[2],h),1.)); }
//@ombrePeau.vert
uniform mat4 vue; uniform vec4 objet[4]; uniform sampler2D os; layout(location=0) in vec3 position; layout(location=5) in uint quels; layout(location=6) in uint poids;
void main(){ vec4 a=vec4(0.),b=a,d=a; for(int i=0;i<4;++i){ float k=float((poids>>(8*i))&255u)/255.; int j=int((quels>>(8*i))&255u); a+=k*texelFetch(os,ivec2(0,j),0); b+=k*texelFetch(os,ivec2(1,j),0); d+=k*texelFetch(os,ivec2(2,j),0); }
    vec4 h=vec4(position,1.); h=vec4(dot(a,h),dot(b,h),dot(d,h),1.); gl_Position=gvProfondeur(vue*vec4(dot(objet[0],h),dot(objet[1],h),dot(objet[2],h),1.)); }
//@vide.frag
void main(){}
//@forme.frag
in vec3 p,n,q,m,fil; in float clair,creux; flat in vec4 e; flat in float grain;
uniform sampler2DShadow torche; uniform sampler2DShadow lieux; uniform usampler2D lune; uniform usampler2D relief;
layout(location=0) out vec4 blanc; layout(location=1) out vec2 normale;
float compare(usampler2D t,vec2 uv,float z){ ivec2 n=textureSize(t,0),h=n-1; vec2 u=uv*vec2(n)-.5,f=fract(u); ivec2 i=ivec2(floor(u)); z*=65535.;
    vec4 l=step(z,vec4(texelFetch(t,clamp(i,ivec2(0),h),0).r,texelFetch(t,clamp(i+ivec2(1,0),ivec2(0),h),0).r,texelFetch(t,clamp(i+ivec2(0,1),ivec2(0),h),0).r,texelFetch(t,clamp(i+1,ivec2(0),h),0).r)); return mix(mix(l.x,l.y,f.x),mix(l.z,l.w,f.x),f.y); }
void main(){
    GVPoint s; s.q=q; s.qx=dFdx(q); s.qy=dFdy(q); s.p=p; s.n=normalize(n); s.m=normalize(m); s.fil=fil; s.clair=clair; s.matiere=e.x; s.piece=e.y; s.creux=creux; s.grain=grain;
    bool tenu=e.z>.5&&e.z<1.5; vec3 v=tenu?normalize(-p):normalize(c.oeil.xyz-p); if(dot(s.n,v)<0.){s.n=-s.n;s.m=-s.m;}
    float t=0.,renvoi=0.,lieu=0.,proche=0.,nuit=0.,eclat=0.;
    if(tenu) { t=gvMain(p,s.n,c.torche.w); eclat=.45*c.torche.w*gvEclat(s.n,normalize(vec3(-.3,.5,.6)),v,s.matiere)+.35*c.image.w*gvEclat(s.n,vec3(0.,1.,0.),v,s.matiere); lieu=c.image.w*.12*(.5+.5*s.n.y); }
    else {
        float decale=.006+.0035*distance(p,c.torche.xyz);
        t=gvTorche(c.torche,c.axe,p,s.n);
        if(t>0.){ vec4 a=c.torcheVue*vec4(p+s.n*decale,1.); vec3 u=vec3(a.xy/a.w*.5+.5,a.z/a.w); float k=0.;
            for(int i=0;i<5;++i) k+=texture(torche,vec3(u.xy+GV_ETOILE(i)/float(GV_COTE_TORCHE),u.z-.00004)); t*=k*.2;
            if(t>0.) eclat+=t*gvEclat(s.n,normalize(c.torche.xyz-p),v,s.matiere); }
        if(e.z>1.5) t=max(t,gvProche(c.torche,p,s.n));
        renvoi=gvRenvoi(c.axe,c.oeil.xyz,p,s.n);
        if(c.image.w>.001) for(int i=0;i<int(c.etat.z);++i){ float f=gvLampeLieu(c.lieux[i],c.forces[i],p,s.n); if(f<=.002) continue;
            vec3 l=p+s.n*.02-c.lieux[i].xyz; vec4 a=gvFace(l,c.lieux[i].w); float k=1.;
            if(dot(l,l)>.003){ vec2 u=vec2((a.w+clamp(a.x*.5+.5,.002,.998))/6.,(c.forces[i].y+clamp(a.y*.5+.5,.002,.998))/float(GV_LAMPES)); k=texture(lieux,vec3(u,a.z-.01*GV_FACE_PRES)); }
            f*=k; lieu+=f; proche+=f*smoothstep(1.3,.25,length(l)); eclat+=f*gvEclat(s.n,normalize(-l),v,s.matiere); }
        vec3 b=p+s.n*.05; vec3 u=vec3((b.xy-b.z*c.pente.xy-c.carteOmbre.xy)*c.carteOmbre.zw,(c.altitude.x-b.z)*c.altitude.y); float dl=compare(lune,u.xy,u.z-.002);
        b=p+s.n*.25; vec2 w=(b.xy-c.terrain.xy)*c.terrain.zw; float z=(c.altitude.x-b.z)*c.altitude.y,ciel=0.; for(int i=0;i<5;++i) ciel+=.2*compare(relief,w+GV_ETOILE(i)*.0045,z);
        nuit=gvNuit(c.lune,s.n,dl,ciel);
    }
    GVTrace r=gvSurface(s,v,t,renvoi,lieu,proche,nuit,eclat,tenu?c.torche.w:e.w,c.etat.y,c.avant.w*gvFin(tenu?length(p):distance(p,c.oeil.xyz)),tenu?9.:distance(p,c.oeil.xyz));
    blanc=vec4(r.blanc,r.jaune,r.ton,gvRanger(e.y,e.x,e.z)); normale=gvOcta(tenu?normalize(c.droite.xyz*s.n.x+c.haut.xyz*s.n.y-c.avant.xyz*s.n.z):s.n);
}
//@ecran.vert
void main(){ gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0.,1.); }
//@image.frag
uniform sampler2D trace; uniform sampler2D normales; uniform sampler2D fond;
vec4 gvVu(ivec2 i){ i=clamp(i,ivec2(0),ivec2(c.image.xy)-1); return vec4(gvNormale(texelFetch(normales,i,0).xy),texelFetch(trace,i,0).w); }
layout(location=0) out vec4 sortie;
void main(){
    ivec2 i=ivec2(gl_FragCoord.xy),fin=ivec2(c.image.xy)-1; float z=texelFetch(fond,i,0).x; int r=max(1,int(c.avant.w+.5))+int(z<GV_FOND_TENU); vec2 uv=gl_FragCoord.xy/c.image.xy;
    ivec2 a=clamp(i+ivec2(0,r),ivec2(0),fin),b=clamp(i-ivec2(0,r),ivec2(0),fin),g=clamp(i-ivec2(r,0),ivec2(0),fin),d=clamp(i+ivec2(r,0),ivec2(0),fin);
    vec4 t=texelFetch(trace,i,0);
    vec4 va=texelFetch(trace,a,0),vb=texelFetch(trace,b,0),vg=texelFetch(trace,g,0),vd=texelFetch(trace,d,0);
    GVBord k=gvBordProfond(z,vec4(texelFetch(fond,a,0).x,texelFetch(fond,b,0).x,texelFetch(fond,g,0).x,texelFetch(fond,d,0).x));
    vec4 h=c.inverse*vec4(uv*2.-1.,min(z,.99999),1.); vec3 p=h.xyz/h.w; float loin=distance(p,c.oeil.xyz),pli=0.;
    if(z>=1.) t=vec4(gvCiel(normalize(p-c.oeil.xyz),c.oeil.w,c.avant.w,c.etat.y),0.,0.,0.);
    else pli=gvPli(gvNormale(texelFetch(normales,i,0).xy),gvNormale(texelFetch(normales,a,0).xy),gvNormale(texelFetch(normales,b,0).xy),gvNormale(texelFetch(normales,g,0).xy),gvNormale(texelFetch(normales,d,0).xy),gvJoint(vec4(va.w,vb.w,vg.w,vd.w),z),gvJoint(vec4(t.w),z).x);
    pli=gvPliPierre(pli,t.w,z,loin);
    float etroit=0.; if(z<1.&&z>=GV_FOND_TENU&&t.x>.01){ vec4 o=gvVu(i); int l1=int(6.*c.avant.w+.5); vec2 plat=vec2(gvPlat(o,gvVu(i+ivec2(l1,0)),gvVu(i-ivec2(l1,0))),gvPlat(o,gvVu(i+ivec2(0,l1)),gvVu(i-ivec2(0,l1)))); vec4 bute=vec4(99.); for(int k=6;k>0;--k){ int l=int(float(8*k)*c.avant.w+.5); bute=gvButer(bute,o,gvVu(i+ivec2(l,0)),gvVu(i-ivec2(l,0)),gvVu(i+ivec2(0,l)),gvVu(i-ivec2(0,l)),float(8*k)); } etroit=gvEtroit(bute,plat); }
    sortie=vec4(gvImage(t,etroit,max(max(va.z,vb.z),max(vg.z,vd.z)),k,pli,p,z<GV_FOND_TENU?9.:loin,c.axe.w,c.image.w,c.etat.y,uv,c.etat.w,c.etat.x),max(k.bord,pli));
}
//@halo.vert
flat out int lampe; out vec2 u;
void main(){ lampe=gl_InstanceID; u=vec2((gl_VertexID&1)*2-1,(gl_VertexID>>1)*2-1); vec4 l=c.lieux[lampe]; float r=c.forces[lampe].z;
    gl_Position=c.forces[lampe].x>.001?gvProfondeur(c.cadre*vec4(l.xyz+(c.droite.xyz*u.x+c.haut.xyz*u.y)*r,1.)):vec4(2.,2.,2.,1.); }
//@halo.frag
flat in int lampe; in vec2 u; uniform sampler2D fond; layout(location=0) out vec4 sortie;
void main(){ vec4 h=c.cadre*vec4(c.lieux[lampe].xyz,1.); float z=texelFetch(fond,ivec2(gl_FragCoord.xy),0).x; if(z<h.z/h.w-.02*(1.-h.z/h.w)) discard;
    vec2 uv=gl_FragCoord.xy/c.image.xy; float k=gvHalo(u,h.w*c.oeil.w/c.forces[lampe].z)*c.forces[lampe].x*c.etat.y*gvPlanche(uv,c.etat.w,c.etat.x);
    sortie=vec4(gvEncre(k,1.),0.); }
//@final.frag
uniform sampler2D image; layout(location=0) out vec4 sortie;
void main(){ vec2 px=1./c.image.xy,uv=gl_FragCoord.xy*px; vec4 m=texture(image,uv); if(m.a<.02){sortie=vec4(m.rgb,1.);return;}
    sortie=vec4(gvLisser(m.rgb,texture(image,uv+px*vec2(-.5,.5)).rgb,texture(image,uv+px*vec2(.5,.5)).rgb,texture(image,uv+px*vec2(-.5,-.5)).rgb,texture(image,uv+px*vec2(.5,-.5)).rgb,m.a),1.); }
