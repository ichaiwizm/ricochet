/** Lissage en fin de dessin. Réservé à la partie et à une toile sans
 * anticrénelage matériel. L’image, déjà éclairée et convertie en couleur d’écran,
 * reste sur la puce. Le texte et les panneaux du jeu vivent dans la page.
 */
export function installerLissage({ THREE, scene, rendu }) {
  if (rendu.getContext().getContextAttributes()?.antialias !== false) return null;
  const image = { value: null }, taille = new THREE.Vector2();
  const matiere = new THREE.RawShaderMaterial({
    glslVersion: THREE.GLSL3, uniforms: { image }, name: 'lissage des contours',
    depthWrite: false, depthTest: false, toneMapped: false,
    transparent: true, blending: THREE.NoBlending,
    vertexShader: `precision highp float;
      in vec3 position;
      void main() { gl_Position = vec4(position.xy, 0.0, 1.0); }`,
    fragmentShader: `precision highp float;
      precision highp int;
      uniform highp sampler2D image;
      out vec4 sortie;
      float clair(vec3 c) { return dot(c, vec3(.27, .61, .12)); }
      void main() {
        vec2 p = gl_FragCoord.xy / vec2(textureSize(image, 0));
        vec4 centre = texelFetch(image, ivec2(gl_FragCoord.xy), 0);
        vec3 g = textureLodOffset(image, p, 0., ivec2(-1, 0)).rgb;
        vec3 d = textureLodOffset(image, p, 0., ivec2( 1, 0)).rgb;
        vec3 h = textureLodOffset(image, p, 0., ivec2( 0, 1)).rgb;
        vec3 b = textureLodOffset(image, p, 0., ivec2( 0,-1)).rgb;
        vec4 ecarts = abs(vec4(clair(g), clair(d), clair(h), clair(b)) - clair(centre.rgb));
        float contraste = max(max(ecarts.x, ecarts.y), max(ecarts.z, ecarts.w));
        sortie = centre;
        // Préserver le grain. Un palier présente deux voisins différents en
        // équerre. Deux voisins en vis-à-vis indiquent plutôt un trait fin.
        if (contraste < .06) return;
        vec4 u = smoothstep(vec4(.1), vec4(.7), ecarts / contraste);
        float n = dot(vec4(1.), u);
        float visavis = dot(u.xz, u.yw);
        vec3 voisin = (u.x * g + u.y * d + u.z * h + u.w * b) / n;
        float poids = (.035 + .16 * (n - 1.) - .05 * visavis) * smoothstep(.06, .165, contraste);
        sortie.rgb = mix(centre.rgb, voisin, poids);
      }`,
  });
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute([-1, -1, 0, 3, -1, 0, -1, 3, 0], 3));
  const fin = new THREE.Mesh(g, matiere);
  fin.name = matiere.name; fin.frustumCulled = fin.matrixAutoUpdate = false;
  fin.raycast = () => {}; fin.renderOrder = 100000;
  // Après le viseur et les particules, une seule copie locale sur la carte graphique.
  fin.onBeforeRender = r => {
    r.getDrawingBufferSize(taille);
    if (!taille.x || !taille.y) return;
    if (image.value?.image.width !== taille.x || image.value?.image.height !== taille.y) {
      image.value?.dispose();
      const t = image.value = new THREE.FramebufferTexture(taille.x, taille.y);
      t.minFilter = t.magFilter = THREE.NearestFilter;
    }
    r.copyFramebufferToTexture(image.value);
  };
  scene.add(fin);
  return { objet: fin, liberer() {
    fin.removeFromParent(); g.dispose(); matiere.dispose(); image.value?.dispose(); image.value = null;
  } };
}
