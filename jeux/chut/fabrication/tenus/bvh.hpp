#pragma once
// Rayons contre triangles, pour les planches et les creux. Établi seulement, jamais dans le jeu.
#include <algorithm>
#include <cmath>
#include <vector>
namespace bvh {
struct F { float x=0,y=0,z=0; float operator[](int i) const { return (&x)[i]; } };
inline F operator+(F a,F b){return{a.x+b.x,a.y+b.y,a.z+b.z};}
inline F operator-(F a,F b){return{a.x-b.x,a.y-b.y,a.z-b.z};}
inline F operator*(F a,float k){return{a.x*k,a.y*k,a.z*k};}
inline float dot(F a,F b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline F cross(F a,F b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline F unit(F a){float n=std::sqrt(dot(a,a));return n>1e-12f?a*(1/n):F{0,0,1};}
struct Touche { float t=1e9f,u=0,v=0; int tri=-1; };
struct Arbre {
    struct N { F a,b; int g,n; };                 // n>0 : feuille
    std::vector<N> n; std::vector<int> o; std::vector<F> p; std::vector<unsigned> t;
    void batir(std::vector<F> points,std::vector<unsigned> tris) {
        p=std::move(points); t=std::move(tris); int c=int(t.size()/3); o.resize(c); std::vector<F> m(c);
        for (int i=0;i<c;++i){o[i]=i;m[i]=(p[t[3*i]]+p[t[3*i+1]]+p[t[3*i+2]])*(1/3.f);}
        n.clear(); n.push_back({}); couper(0,0,c,m);
    }
    void couper(int i,int a,int b,std::vector<F>& m) {
        F lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
        for (int k=a;k<b;++k) for (int j=0;j<3;++j){F q=p[t[3*o[k]+j]];lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}
        n[i].a=lo;n[i].b=hi; if (b-a<=4){n[i].g=a;n[i].n=b-a;return;}
        F d=hi-lo; int x=d.x>d.y?(d.x>d.z?0:2):(d.y>d.z?1:2), c=(a+b)/2;
        std::nth_element(o.begin()+a,o.begin()+c,o.begin()+b,[&](int u,int v){return m[u][x]<m[v][x];});
        int g=int(n.size()); n.push_back({}); n.push_back({}); n[i].g=g;n[i].n=0; couper(g,a,c,m); couper(g+1,c,b,m);
    }
    template<class Filtre> Touche tirer(F s,F d,float max,Filtre garde,bool premier=false) const {
        Touche r; r.t=max; F i{1/d.x,1/d.y,1/d.z}; int pile[64],h=0; pile[h++]=0;
        while (h) { const N& q=n[pile[--h]]; float a=0,b=r.t;
            for (int k=0;k<3;++k){float u=(q.a[k]-s[k])*i[k],v=(q.b[k]-s[k])*i[k];if(u>v)std::swap(u,v);a=std::max(a,u);b=std::min(b,v);}
            if (!(a<=b)) continue;
            if (!q.n){pile[h++]=q.g;pile[h++]=q.g+1;continue;}
            for (int k=q.g;k<q.g+q.n;++k){int c=o[k];F A=p[t[3*c]],e=p[t[3*c+1]]-A,f=p[t[3*c+2]]-A,P=cross(d,f);float w=dot(e,P);if(std::fabs(w)<1e-14f)continue;w=1/w;
                F T=s-A;float u=dot(T,P)*w;if(u<0||u>1)continue;F Q=cross(T,e);float v=dot(d,Q)*w;if(v<0||u+v>1)continue;float l=dot(f,Q)*w;
                if(l>0&&l<r.t&&garde(c)){r={l,u,v,c};if(premier)return r;}}}
        return r;
    }
};
}
