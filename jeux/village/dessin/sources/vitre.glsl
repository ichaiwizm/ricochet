// Vitre mince. Deux voiles colorés, le plus clair porté par le reflet du ciel.
// Le corps de la lentille est chaud et lumineux, même à travers la lanterne.
vec4 jpVerre(vec3 p,vec3 n,vec3 v,vec3 teinte,float pix){
    float angle=1.-abs(dot(n,v));
    vec3 retour=reflect(-v,n);
    float pente=retour.z+.17*retour.x+.41*retour.y;
    float rayon=pente+.19*sin(3.*p.z+.87*p.x-1.42*p.y);
    float eclat=1.-smoothstep(.014,.047+pix,abs(rayon-.38));
    float face=smoothstep(.12,.22,rayon);
    vec3 ciel=JPClimat==2?vec3(.762,.789,.968):vec3(.82,.942,.951);
    vec3 c=mix(teinte,ciel,.15+.44*face);
    if(teinte.x>.86 && teinte.y>.64 && teinte.z<.67){
        vec3 or_=mix(vec3(1.,.669,.266),vec3(1.,.976,.711),.73*face+.22*angle);
        return vec4(or_,.49+.29*eclat);
    }
    float alpha=.087+.127*face+.35*angle*angle+.26*eclat;
    return vec4(mix(c,vec3(1.,.974,.921),eclat),alpha);
}
