#version 430
in float travers;
flat in float poids;
out vec4 sortie;
void main(){
    sortie=vec4(JPStyle?JPEncre:(JPClimat==3?JEncre:vec3(.20,.137,.227)),poids*(JPStyle?JPDessin.x:(JPClimat==3?.6:1.))*(1.-smoothstep(.56,1.,abs(travers))));
}
