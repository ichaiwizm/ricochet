// Décoder un bloc LZMA brut (lc=3, lp=0, pb=0), écrit pour Ricochet d'après la description publique du format.
// Rend 1 si le bloc est entier et exact, 0 sinon. Aucune lecture ni écriture ne sort des deux tampons.
#include <stdint.h>
#include <stddef.h>
typedef uint16_t P;
enum { ETATS=12, LC=3 };
static P litteral[0x300<<LC], pareil[ETATS], repete[ETATS], rep0[ETATS], rep1[ETATS], rep2[ETATS], repCourt[ETATS];
static P cases[4][64], directs[128], alignes[16];
typedef struct { P choix, choix2, bas[8], milieu[8], haut[256]; } Longueur;
static Longueur lonPareil, lonRepete;
static const uint8_t *e, *finE;
static uint32_t portee, code;
static int manque;
static void remplir(P* p, size_t octets) { for(size_t i=0;i<octets/2;i++) p[i]=1024; }
#define R(x) remplir((P*)&x, sizeof x)
static inline void normer(void) {
  if(portee<(1u<<24)) { portee<<=8; code=code<<8 | (e<finE ? *e++ : (manque=1, 0)); }
}
static inline unsigned bit(P* p) {
  normer();
  const uint32_t borne=(portee>>11)**p;
  if(code<borne) { portee=borne; *p+=(2048-*p)>>5; return 0; }
  portee-=borne; code-=borne; *p-=*p>>5; return 1;
}
static inline unsigned arbre(P* p, int n) { unsigned m=1; for(int i=0;i<n;i++) m=m<<1|bit(p+m); return m-(1u<<n); }
static inline unsigned envers(P* p, int n) { unsigned m=1, v=0; for(int i=0;i<n;i++) { unsigned b=bit(p+m); m=m<<1|b; v|=b<<i; } return v; }
static unsigned longueur(Longueur* l) {
  if(!bit(&l->choix)) return 2+arbre(l->bas,3);
  if(!bit(&l->choix2)) return 10+arbre(l->milieu,3);
  return 18+arbre(l->haut,8);
}
static int serre(const uint8_t* entree, uint32_t n, uint8_t* s, uint32_t taille) {
  R(litteral); R(pareil); R(repete); R(rep0); R(rep1); R(rep2); R(repCourt); R(cases); R(directs); R(alignes); R(lonPareil); R(lonRepete);
  if(n<5 || entree[0]) return 0;
  e=entree+1; finE=entree+n; portee=0xffffffffu; code=0; manque=0;
  for(int i=0;i<4;i++) code=code<<8|*e++;
  uint32_t ou=0, d0=0, d1=0, d2=0, d3=0; unsigned etat=0;
  while(ou<taille && !manque) {
    if(!bit(pareil+etat)) {
      P* p=litteral+0x300*((ou ? s[ou-1] : 0)>>(8-LC)); unsigned m=1;
      if(etat>=7) {
        if(d0>=ou) return 0;
        unsigned voisin=s[ou-d0-1];
        do { unsigned v=voisin>>7&1, b; voisin<<=1; b=bit(p+((1+v)<<8)+m); m=m<<1|b; if(v!=b) break; } while(m<256);
      }
      while(m<256) m=m<<1|bit(p+m);
      s[ou++]=(uint8_t)m; etat=etat<4 ? 0 : etat<10 ? etat-3 : etat-6;
      continue;
    }
    unsigned l;
    if(bit(repete+etat)) {
      if(!ou) return 0;
      if(!bit(rep0+etat)) {
        if(!bit(repCourt+etat)) { if(d0>=ou) return 0; etat=etat<7 ? 9 : 11; s[ou]=s[ou-d0-1]; ou++; continue; }
      } else {
        uint32_t d;
        if(!bit(rep1+etat)) d=d1;
        else { if(!bit(rep2+etat)) d=d2; else { d=d3; d3=d2; } d2=d1; }
        d1=d0; d0=d;
      }
      l=longueur(&lonRepete); etat=etat<7 ? 8 : 11;
    } else {
      d3=d2; d2=d1; d1=d0;
      l=longueur(&lonPareil); etat=etat<7 ? 7 : 10;
      unsigned c=arbre(cases[l<6 ? l-2 : 3],6);
      if(c<4) d0=c;
      else {
        int b=(int)(c>>1)-1; d0=(2|(c&1))<<b;
        if(c<14) d0+=envers(directs+d0-c,b);
        else {
          uint32_t v=0;
          for(int i=b-4;i--;) { normer(); portee>>=1; uint32_t t=(code>=portee); if(t) code-=portee; v=v<<1|t; }
          d0+=(v<<4)+envers(alignes,4);
        }
      }
    }
    if(d0>=ou || l>taille-ou) return 0;
    const uint8_t* de=s+ou-d0-1; uint8_t* a=s+ou; ou+=l;
    while(l--) *a++=*de++;
  }
  return !manque && ou==taille;
}

// MARK: remettre les octets dans leur ordre
// Le fichier garde des écarts, octet par octet, parce que des écarts voisins se ressemblent. `t` est le bloc décodé.
static inline uint32_t signe(uint32_t z) { return z>>1 ^ -(z&1); }
static inline uint32_t quatre(const uint8_t* t, uint32_t n, uint32_t i) { return t[i] | t[i+n]<<8 | t[i+2*n]<<16 | (uint32_t)t[i+3*n]<<24; }
static void poser32(uint8_t* s, uint32_t v) { s[0]=v; s[1]=v>>8; s[2]=v>>16; s[3]=v>>24; }
/// Sommets de 24 octets : trois places en 1/4096 m, trois parts de normale, puis huit octets de matière.
static void sommets(const uint8_t* t, uint32_t n, uint8_t* s) {
  uint32_t a[3]={0}, c[3]={0}; uint8_t m[8]={0};
  for(uint32_t i=0;i<n;i++, s+=24) {
    uint32_t v=0;
    for(uint32_t k=0;k<3;k++) {
      a[k]+=signe(quatre(t+4*k*n,n,i));
      union { float f; uint32_t u; } p={(float)(int32_t)a[k]/4096.f};
      poser32(s+4*k,p.u);
      const uint8_t* q=t+(12+2*k)*n;
      c[k]+=signe(q[i] | q[i+n]<<8);
      v|=(c[k]&1023)<<(10*k);
    }
    poser32(s+12,v);
    for(uint32_t k=0;k<8;k++) s[16+k]=m[k]+=t[(18+k)*n+i];
  }
}
/// Blocs : 0 tels quels, 1 sommets, 2 indices, 3 colonnes de `large` octets, 4 carte de `large` cases par ligne.
int deranger(int genre, uint32_t large, const uint8_t* t, uint32_t lus, uint8_t* s, uint32_t taille) {
  if(genre==1) { if(taille%24 || lus!=taille/24*26) return 0; sommets(t,taille/24,s); return 1; }
  if(lus!=taille) return 0;
  if(genre==0) { for(uint32_t i=0;i<taille;i++) s[i]=t[i]; return 1; }
  if(genre==2) { if(taille%4) return 0; for(uint32_t i=0,n=taille/4,a=0;i<n;i++) poser32(s+4*i,a+=signe(quatre(t,n,i))); return 1; }
  if(!large) return 0;
  if(genre==3) { if(taille%large) return 0; for(uint32_t c=0;c<large;c++) { uint8_t a=0; for(uint32_t i=c;i<taille;i+=large) s[i]=a+=*t++; } return 1; }
  if(genre==4) {
    if(taille%2) return 0;
    for(uint32_t i=0,n=taille/2;i<n;i++) {
      const uint32_t z=t[i]|t[i+n]<<8, v=signe(z)+(i<large ? 0 : s[2*(i-large)]|s[2*(i-large)+1]<<8);
      s[2*i]=v; s[2*i+1]=v>>8;
    }
    return 1;
  }
  return 0;
}
#ifdef __wasm__
extern unsigned char __heap_base;
__attribute__((export_name("debut"))) void* debut(void) { return &__heap_base; }
__attribute__((export_name("lire"))) int lire(const uint8_t* a, uint32_t n, uint8_t* t, uint32_t lus, int genre, uint32_t large, uint8_t* s, uint32_t taille) {
  return serre(a,n,t,lus) && deranger(genre,large,t,lus,s,taille);
}
#endif
