// Passes communes. Celles d'un geste vivent dans le fichier de ce geste.
export const COMMUNES = {
  debut: /* glsl */`t=vec4(0.); vec2 q=p; float s=0.;
    s+=smoothstep(.21,.05,length((q-vec2(.5,-.33))*vec2(1.,1.3))+(br(vec3(q*9.,1.))-.5)*.13);
    s+=smoothstep(.19,.045,length((q-vec2(-.3,-.62))*vec2(.8,1.4))+(br(vec3(q*10.,4.))-.5)*.12);
    s+=smoothstep(.17,.04,length((q-vec2(-.1,.55))*vec2(.8,1.5))+(br(vec3(q*9.,8.))-.5)*.12);
    s+=smoothstep(.125,.025,length(q-vec2(-.68,-.02))+(br(vec3(q*12.,3.))-.5)*.08); t.a=clamp(s,0.,1.);`,
  eclat: /* glsl */`float s=1.-smoothstep(uR*.4,uR,d); t.b=min(1.,max(t.b,s*uForce));`,
};
