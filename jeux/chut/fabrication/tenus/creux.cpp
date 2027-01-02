// creux <entree> <sortie> : n, m (int32), n points, n normales (float32), m triangles (uint32), portée (float32) ; rend n float32, 0 ouvert à 1 fermé.
#include "bvh.hpp"
#include <cstdio>
#include <thread>
#include <atomic>
using bvh::F;
int main(int,char** v){FILE* f=fopen(v[1],"rb");int n,m;float R;bool ok=fread(&n,4,1,f)&&fread(&m,4,1,f);std::vector<F> p(n),q(n);std::vector<unsigned> t(3*size_t(m));
 ok=ok&&fread(p.data(),12,n,f)==size_t(n)&&fread(q.data(),12,n,f)==size_t(n)&&fread(t.data(),12,m,f)==size_t(m)&&fread(&R,4,1,f);fclose(f);if(!ok)return 1;
 bvh::Arbre A;A.batir(p,t);std::vector<float> r(n);std::atomic<int> i{0};
 auto g=[&]{for(int a;(a=i++)<n;){float s=0;F N=q[a],T=bvh::unit(cross(std::fabs(N.x)<.8f?F{1,0,0}:F{0,1,0},N)),B=cross(N,T);const int K=96;
  for(int k=0;k<K;++k){float u=(k+.5f)/K,w=k*2.399963f,z=std::sqrt(1-u),h=std::sqrt(u);F d=T*(h*std::cos(w))+B*(h*std::sin(w))+N*z;auto c=A.tirer(p[a]+N*.00015f,d,R,[](int){return true;});if(c.tri>=0)s+=1-.6f*c.t/R;}r[a]=s/K;}};
 std::vector<std::thread> h;for(int k=0;k<12;++k)h.emplace_back(g);for(auto& x:h)x.join();f=fopen(v[2],"wb");fwrite(r.data(),4,n,f);fclose(f);}
