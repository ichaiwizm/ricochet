// Chaque quartier possède une série de trois timbres illustrés.
// Un emplacement vide conserve la silhouette et la couleur de sa série.
const teintes=['#176aa0','#bd4621','#04766d','#653269'];
function dessiner(g,quartier,numero) {
  const ciel=['#91d5f3','#ffe8aa','#63d6cc','#fba070'][quartier];
  const encre=teintes[quartier];
  function forme(c,...points) {
    g.fillStyle=c; g.beginPath();
    for(let i=0;i<points.length;i+=2)g.lineTo(points[i],points[i+1]);
    g.closePath();g.fill();
  }
  function rond(x,y,r,c) {
    g.fillStyle=c;g.beginPath();g.arc(x,y,r,0,Math.PI*2);g.fill();
  }
  g.fillStyle=encre;g.fillRect(0,0,72,80);
  g.fillStyle=ciel;g.fillRect(5,5,62,70);
  rond(52-13*numero,21,10,'#fffada');
  forme(encre,5,53,28,44,43,51,67,42,67,75,5,75);
  if(quartier===0){
    for(let i=0;i<3;i++){
      const x=7+i*19,y=37-(i+numero)%3*8;
      g.fillStyle='#ffefcf';g.fillRect(x,y,17,18);
      forme('#de5831',x-2,y,x+8,y-9,x+19,y);
      g.fillStyle=encre;g.fillRect(x+6,y+5,5,13);
    }
  } else if(quartier===1){
    rond(34,39,19,['#fe7c15','#ffc117','#f85036'][numero]);
    rond(26,33,4,'#ffecac');
    forme('#246346',34,21,43,12,57,14,47,20);
  } else if(quartier===2){
    const x=32+numero*4;
    forme('#fff9dc',x,9,x,46,12,46);
    forme('#ff8c43',x+3,18,x+3,45,58,45);
    forme('#ffefc2',10,49,60,49,53,56,17,56);
  } else {
    forme('#fffbd4',37,25,5,16,5,30);
    forme('#fff5d6',30,29,43,29,46,54,26,54);
    forme('#df3730',28,40,44,40,45,46,27,46);
    forme(encre,24,24,36,13,49,24);
    g.fillStyle=encre;g.fillRect(26,29,21,4);
  }
  for(let i=0;i<=numero;i++)rond(36+10*i-5*numero,66,2.7,'#ffefc0');
}

export function collection(cadre,quartiers) {
  const cases=quartiers.flatMap((lieu,j)=>lieu.timbres.map((_,n)=>{
    const toile=document.createElement('canvas');
    toile.width=144;toile.height=160;
    const g=toile.getContext('2d');g.scale(2,2);
    dessiner(g,j,n);
    const numero={etape:lieu.nom,n:n+1};
    toile.title=lieu.nom+' · '+(n+1);
    cadre.append(toile);
    return {toile,numero};
  }));
  let precedent;
  return (album,etape)=>{
    const cle=album*quartiers.length+etape;
    if(cle===precedent)return;
    precedent=cle;
    cases.forEach(({toile:c,numero},i)=>{
      const obtenu=!!(album&(1<<i));
      c.hidden=etape<quartiers.length-1 && Math.floor(i/3)!==etape;
      c.className=obtenu?'obtenu':'manque';
      c.setAttribute('aria-label',window.ricochetLangue.t(obtenu?'bilan.obtenu':'bilan.manque',numero));
    });
  };
}
