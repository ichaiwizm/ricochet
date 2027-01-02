/// Ce que fait la page d'un clic et d'un glissement, sans la page.
export function hoteSeul(m, noter=()=>{}) {
  const allonge=1344/840; let prise=null;
  return {
    allonge:()=>allonge, noter,
    pas(dt) { m._avancer(dt, 0, 0, false); m._oublierBruits(); },
    clic(x, y) { m._agir(x, y, allonge); },
    appui(x, y) { prise=[x, y]; },
    glisser(x, y) { m._tourner(5*(x-prise[0])*allonge, 4.4*(y-prise[1])); prise=[x, y]; },
    lever() { prise=null; }
  };
}
