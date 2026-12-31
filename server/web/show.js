'use strict';
// ------------------------------------------------------------------ the 3D view
// Shows skins and clothes with the same models, pictures and light programs as the game.
// The files in show/ are made by scripts/pack_show.py. Here only the camera, the time and the colors are new.
const Show = (() => {
  let gl = null, broken = '', index = null, dummy = null;
  const canvas = document.createElement('canvas'), files = new Map(), programs = [], models = new Map(), pictures = new Map(), views = new Set();
  const PATTERN = ['none', 'paint', 'camo', 'tiger', 'scales', 'carbon', 'metal', 'marble', 'galaxy', 'lava', 'circuit', 'petals', 'ice', 'picture', 'code'];
  const UNIT = { uColorPicture: 0, uNormalPicture: 1, uMetalPicture: 2, uGlowPicture: 3, uNoise: 4, uLeaves: 5, uFace1: 6, uFace2: 7, uIris: 8, uThreads: 9, uFinishPicture: 10, uShadowMap: 11, uBones: 12 };
  const light = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16) / 255);

  // Everything is fetched once.
  const once = (map, key, work) => { if (!map.has(key)) { const p = work(); map.set(key, p); p.catch(() => map.delete(key)); } return map.get(key); };
  const load = name => once(files, name, async () => {
    const r = await fetch('/admin/show/' + name);
    if (!r.ok) throw new Error(name === 'index.gz' ? 'The 3D models are not on this server. Install it with ToToYo-server.zip.' : 'The 3D model could not be loaded. Load this page again.');
    if (!name.endsWith('.gz')) return r.blob();
    return new Uint8Array(await new Response(r.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
  });
  const words = async name => JSON.parse(new TextDecoder().decode(await load(name)));
  const rows = (data, stride) => { const n = data.length / stride, out = new Uint8Array(data.length); for (let i = 0, at = 0; i < stride; i++) for (let k = 0; k < n; k++) out[k * stride + i] = data[at++]; return out; };

  async function start() {
    if (broken) throw new Error(broken);
    if (gl) return;
    if (typeof DecompressionStream === 'undefined') { broken = 'This browser is too old for the 3D view. Update Chrome.'; throw new Error(broken); }
    const g = canvas.getContext('webgl2', { alpha: true, antialias: true, premultipliedAlpha: true, preserveDrawingBuffer: false });
    if (!g) { broken = 'This browser cannot show 3D.'; throw new Error(broken); }
    gl = g;
    canvas.addEventListener('webglcontextlost', e => { e.preventDefault(); gl = null; programs.length = 0; for (const k of Object.keys(programs)) delete programs[k]; models.clear(); pictures.clear(); effects.clear(); });
    dummy = gl.createTexture(); gl.activeTexture(gl.TEXTURE0 + UNIT.uShadowMap); gl.bindTexture(gl.TEXTURE_2D, dummy);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT16, 1, 1, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_SHORT, null);
    for (const [k, v] of [[gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE], [gl.TEXTURE_MIN_FILTER, gl.NEAREST], [gl.TEXTURE_MAG_FILTER, gl.NEAREST]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
  }
  const getIndex = async () => index = index || await words('index.gz');

  function program(n) {
    const key = String(n), [vertex, fragment] = n === 'own' ? own() : index.programs[n];
    if (programs[key]) return programs[key];
    const p = gl.createProgram();
    for (const [kind, text] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]]) { const s = gl.createShader(kind); gl.shaderSource(s, text); gl.compileShader(s); gl.attachShader(p, s); gl.deleteShader(s); }
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error('This phone cannot draw the 3D view.');
    const places = {}, inputs = [];
    for (let i = 0; i < gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS); i++) { const u = gl.getActiveUniform(p, i), name = u.name.replace(/\[0\]$/, ''); places[name] = { at: gl.getUniformLocation(p, u.name), type: u.type }; }
    for (let i = 0; i < gl.getProgramParameter(p, gl.ACTIVE_ATTRIBUTES); i++) { const a = gl.getActiveAttrib(p, i); if (a.type === gl.UNSIGNED_INT_VEC4) inputs.push(gl.getAttribLocation(p, a.name)); }
    gl.useProgram(p);
    for (const [k, unit] of Object.entries(UNIT)) if (places[k] && [gl.SAMPLER_2D, gl.SAMPLER_2D_SHADOW].includes(places[k].type)) gl.uniform1i(places[k].at, unit);
    return programs[key] = { p, places, inputs };
  }
  // The program for models with bones, with room for more bones than one of the game needs.
  function own() {
    const n = index.models['clothes-angel'] && index.programs.findIndex(p => p[0].includes('#define PLAIN 1'));
    return [index.programs[n][0].replace('#define PLAIN 1', '#define PLAIN 0'), index.programs[n][1]];
  }
  function set(p, name, v) {
    const u = p.places[name]; if (!u || !v) return;
    switch (u.type) {
      case gl.FLOAT: gl.uniform1f(u.at, v[0]); break;
      case gl.FLOAT_VEC2: gl.uniform2fv(u.at, v); break;
      case gl.FLOAT_VEC3: gl.uniform3fv(u.at, v); break;
      case gl.FLOAT_VEC4: gl.uniform4fv(u.at, v); break;
      case gl.FLOAT_MAT4: gl.uniformMatrix4fv(u.at, false, v); break;
      case gl.INT: gl.uniform1i(u.at, v[0]); break;
    }
  }

  function texture(image, repeat) {
    const t = gl.createTexture(); gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, t);
    gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false); gl.pixelStorei(gl.UNPACK_COLORSPACE_CONVERSION_WEBGL, gl.NONE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, image); gl.generateMipmap(gl.TEXTURE_2D);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
    const wrap = repeat ? gl.REPEAT : gl.CLAMP_TO_EDGE; gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wrap); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wrap);
    const fine = gl.getExtension('EXT_texture_filter_anisotropic'); if (fine) gl.texParameterf(gl.TEXTURE_2D, fine.TEXTURE_MAX_ANISOTROPY_EXT, 4);
    return t;
  }
  const PLAIN = { premultiplyAlpha: 'none', colorSpaceConversion: 'none' };
  const picture = (name, repeat) => once(pictures, name, async () => { const b = await createImageBitmap(await load(name), PLAIN); const t = texture(b, repeat); b.close(); return t; });
  // The picture of a skin: a name on the server, or one that was just chosen.
  const painted = new WeakMap();
  const skinPicture = async from => {
    if (typeof from === 'string') return once(pictures, 'skin:' + from, async () => { const r = await fetch('/admin/file?name=' + encodeURIComponent(from)); if (!r.ok) throw new Error('The picture of this skin is missing'); const b = await createImageBitmap(await r.blob(), PLAIN); return texture(b, true); });
    if (!painted.has(from)) { const c = document.createElement('canvas'), s = Math.min(from.width, from.height); c.width = c.height = 512; c.getContext('2d').drawImage(from, (from.width - s) / 2, (from.height - s) / 2, s, s, 0, 0, 512, 512); painted.set(from, texture(c, true)); }
    return painted.get(from);
  };

  // Effects of skins: code that is on the server, or that is being written now.
  const effects = new Map(), texts = new Map(); let known = null;
  const effectText = async id => { if (texts.has(id)) return texts.get(id); known = known || api('effects').then(r => { for (const e of r.list) if (!texts.has(e.id)) texts.set(e.id, e.text); }).finally(() => { known = null; }); await known; return texts.get(id); };
  const effectOf = async finish => { const text = finish.code ?? (finish.effect && await effectText(finish.effect)); if (!text) return null; if (!effects.has(text)) { if (effects.size > 30) effects.clear(); effects.set(text, Fx.make(gl, text)); } return effects.get(text); };

  function shape(points, indices, stride, attributes) {
    const array = gl.createVertexArray(), buffer = gl.createBuffer(), order = gl.createBuffer(); gl.bindVertexArray(array);
    gl.bindBuffer(gl.ARRAY_BUFFER, buffer); gl.bufferData(gl.ARRAY_BUFFER, points, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, order); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, indices, gl.STATIC_DRAW);
    for (const [at, size, type, norm, whole, offset] of attributes) { gl.enableVertexAttribArray(at); whole ? gl.vertexAttribIPointer(at, size, type, stride, offset) : gl.vertexAttribPointer(at, size, type, !!norm, stride, offset); }
    gl.bindVertexArray(null);
    return { array, buffer, count: indices.length, wide: indices.BYTES_PER_ELEMENT === 4 };
  }
  const model = name => once(models, name, async () => {
    if (name.startsWith('file:')) return ownModel(name.slice(5));
    if (name.startsWith('gun-file:')) return ownModel(name.slice(9), true);
    const m = await words(index.models[name]);
    m.parts = await Promise.all(m.draws.map(async d => {
      const [points, order, colors, ...more] = await Promise.all([load(d.points[0]), load(d.indices[0]), d.colors && load(d.colors[1]), ...Object.values(d.moving).map(v => load(v[0]))]);
      const bytes = rows(points, d.stride), steps = rows(order, d.indices[2]), Kind = d.indices[2] === 4 ? Uint32Array : Uint16Array, indices = new Kind(steps.buffer);
      for (let i = 1; i < indices.length; i++) indices[i] += indices[i - 1];
      const moving = {}; Object.entries(d.moving).forEach(([k, [, n, frames]], i) => { moving[k] = { all: new Float32Array(rows(more[i], 4).buffer), n, frames, now: new Float32Array(n) }; });
      const textures = await Promise.all(Object.entries(d.pictures).map(async ([k, [n, repeat]]) => [UNIT[k], await picture(n, repeat)]));
      return { ...d, bytes, moving, textures, colorBytes: colors, shape: shape(bytes, indices, d.stride, d.attributes), painted: '' };
    }));
    return m;
  });

  // ---------------------------------------------------------------- models that the admin put in
  // gun: a weapon of the gun maker. It has its place and size already.
  async function ownModel(name, gun) {
    let data;
    if (name.startsWith('blob:')) data = given.get(name);
    else { const r = await fetch('/admin/file?name=' + encodeURIComponent(name)); if (!r.ok) throw new Error('The 3D model is not on the server'); data = new Uint8Array(await r.arrayBuffer()); }
    const d = new DataView(data.buffer, data.byteOffset, data.byteLength), long = d.getUint32(12, true), j = JSON.parse(new TextDecoder().decode(data.subarray(20, 20 + long))), bin = data.slice(28 + long).buffer;
    const KIND = { 5120: Int8Array, 5121: Uint8Array, 5122: Int16Array, 5123: Uint16Array, 5125: Uint32Array, 5126: Float32Array }, WIDE = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 }, MOST = { 5120: 127, 5121: 255, 5122: 32767, 5123: 65535, 5125: 4294967295 };
    const read = i => {
      const a = j.accessors[i], K = KIND[a.componentType], w = WIDE[a.type], out = new Float32Array(a.count * w); if (a.bufferView === undefined) return out;
      const v = j.bufferViews[a.bufferView], step = v.byteStride || w * K.BYTES_PER_ELEMENT, from = (v.byteOffset || 0) + (a.byteOffset || 0), scale = a.normalized ? MOST[a.componentType] : 1, size = K.BYTES_PER_ELEMENT;
      const raw = from % size === 0 && step % size === 0 ? new K(bin, from, (a.count - 1) * step / size + w) : null; if (!raw) throw new Error('This 3D model is damaged');
      for (let n = 0; n < a.count; n++) for (let k = 0; k < w; k++) out[n * w + k] = raw[n * step / size + k] / scale;
      return out;
    };
    const image = async i => { const m = j.images[i], v = j.bufferViews[m.bufferView]; const b = await createImageBitmap(new Blob([new Uint8Array(bin, v.byteOffset || 0, v.byteLength)], { type: m.mimeType }), PLAIN); const k = Math.min(1, 2048 / Math.max(b.width, b.height)); return k < 1 ? createImageBitmap(b, { ...PLAIN, resizeWidth: Math.round(b.width * k), resizeHeight: Math.round(b.height * k) }) : b; };
    const known = {}, tex = async t => t === undefined || j.textures[t.index]?.source === undefined ? white() : known[j.textures[t.index].source] = known[j.textures[t.index].source] || texture(await image(j.textures[t.index].source), true);
    const skin = (j.skins || [])[0], joints = skin ? skin.joints : [], inverse = skin && skin.inverseBindMatrices !== undefined ? read(skin.inverseBindMatrices) : null, parent = {}; j.nodes.forEach((n, i) => (n.children || []).forEach(c => { parent[c] = i; }));
    const base = index.programs.findIndex(p => p[0].includes('#define PLAIN 1')), like = (await words(index.models['clothes-angel'])).draws.find(x => x.program === base), parts = [], noise = await picture(...like.pictures.uNoise);
    const lows = j.nodes.some(n => /lod0/i.test(n.name || ''));
    for (const [n, node] of j.nodes.entries()) {
      if (node.mesh === undefined || (lows && /lod[1-9]/i.test(node.name || ''))) continue;
      for (const q of j.meshes[node.mesh].primitives) {
        const A = q.attributes, P = read(A.POSITION), count = P.length / 3, N = A.NORMAL !== undefined ? read(A.NORMAL) : null, U = A.TEXCOORD_0 !== undefined ? read(A.TEXCOORD_0) : null, J = A.JOINTS_0 !== undefined ? read(A.JOINTS_0) : null, W = A.WEIGHTS_0 !== undefined ? read(A.WEIGHTS_0) : null;
        const I = q.indices !== undefined ? Uint32Array.from(read(q.indices)) : Uint32Array.from({ length: count }, (_, i) => i), buffer = new ArrayBuffer(count * 56), f = new Float32Array(buffer), b = new Uint8Array(buffer);
        const flat = N || new Float32Array(count * 3);
        if (!N) for (let i = 0; i < I.length; i += 3) { const [x, y, z] = [I[i] * 3, I[i + 1] * 3, I[i + 2] * 3], a = [0, 1, 2].map(k => P[y + k] - P[x + k]), c = [0, 1, 2].map(k => P[z + k] - P[x + k]), m = [a[1] * c[2] - a[2] * c[1], a[2] * c[0] - a[0] * c[2], a[0] * c[1] - a[1] * c[0]]; for (const v of [x, y, z]) for (let k = 0; k < 3; k++) flat[v + k] += m[k]; }
        for (let i = 0; i < count; i++) {
          f.set(P.subarray(i * 3, i * 3 + 3), i * 14); f.set(flat.subarray(i * 3, i * 3 + 3), i * 14 + 3); f.set([1, 0, 0, 1], i * 14 + 6); if (U) f.set(U.subarray(i * 2, i * 2 + 2), i * 14 + 10);
          if (J && W) for (let k = 0; k < 4; k++) { b[i * 56 + 48 + k] = J[i * 4 + k]; b[i * 56 + 52 + k] = Math.round(W[i * 4 + k] * 255); } else { b[i * 56 + 48] = joints.length; b[i * 56 + 52] = 255; }
        }
        const m = j.materials?.[q.material] || {}, r = m.pbrMetallicRoughness || {};
        parts.push({ ...like, program: 'own', moving: {}, tints: {}, colors: undefined, node: J ? -1 : n, shape: shape(b, I, 56, like.attributes), wear: gun ? -1 : 0,
          numbers: { ...like.numbers, uColor: [0, r.baseColorFactor || [1, 1, 1, 1]], uGlow: [0, m.emissiveFactor || [0, 0, 0]], uForm: [0, [r.metallicFactor ?? 1, r.roughnessFactor ?? 1, m.alphaMode === 'MASK' ? m.alphaCutoff ?? .5 : 0, 0]], uBareHead: [0, [-1]], uHair: [0, [0, 0, 0, 0]] },
          textures: [[UNIT.uColorPicture, await tex(r.baseColorTexture)], [UNIT.uMetalPicture, await tex(r.metallicRoughnessTexture)], [UNIT.uGlowPicture, await tex(m.emissiveTexture)], [UNIT.uNormalPicture, white()], [UNIT.uNoise, noise]] });
      }
    }
    if (!parts.length) throw new Error('This 3D model is empty');
    // The clip where it just stands, or the first one.
    const clip = (j.animations || []).find(a => /idle|stand|breath/i.test(a.name || '')) || (j.animations || [])[0], moves = clip ? clip.channels.filter(c => c.target.node !== undefined && c.target.path !== 'weights').map(c => { const s = clip.samplers[c.sampler]; return { node: c.target.node, path: c.target.path, at: read(s.input), to: read(s.output), way: s.interpolation }; }) : [], length = Math.max(.01, ...moves.map(m => m.at[m.at.length - 1]));
    const pose = seconds => {
      const own2 = j.nodes.map(n => ({ t: n.translation || [0, 0, 0], r: n.rotation || [0, 0, 0, 1], s: n.scale || [1, 1, 1], m: n.matrix })), t = clip ? seconds % length : 0;
      for (const m of moves) {
        let i = 0; while (i < m.at.length - 1 && m.at[i + 1] <= t) i++;
        const w = m.path === 'rotation' ? 4 : 3, cubic = m.way === 'CUBICSPLINE', at = k => { const o = (cubic ? k * 3 + 1 : k) * w; return m.to.subarray(o, o + w); }, a = at(i), b = at(Math.min(i + 1, m.at.length - 1)), span = (m.at[i + 1] ?? 0) - m.at[i], k = m.way === 'STEP' || span <= 0 ? 0 : Math.max(0, Math.min(1, (t - m.at[i]) / span)), sign = w === 4 && a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0 ? -1 : 1, v = Array.from(a, (x, n) => x + (b[n] * sign - x) * k);
        if (w === 4) { const l = Math.hypot(...v) || 1; own2[m.node].r = v.map(x => x / l); } else own2[m.node][m.path === 'scale' ? 's' : 't'] = v; own2[m.node].m = null;
      }
      const done = [], world = n => done[n] = done[n] || (parent[n] === undefined ? matrix(own2[n]) : times(world(parent[n]), matrix(own2[n])));
      return world;
    };
    // How tall it is, from where the points really are when it stands.
    const world = pose(0), least = [9e9, 9e9, 9e9], most = [-9e9, -9e9, -9e9], list = joints.map((n, i) => inverse ? times(world(n), inverse.subarray(i * 16, i * 16 + 16)) : world(n)), I4 = matrix({ t: [0, 0, 0], r: [0, 0, 0, 1], s: [1, 1, 1] });
    for (const [n, node] of j.nodes.entries()) if (node.mesh !== undefined) for (const q of j.meshes[node.mesh].primitives) { const P = read(q.attributes.POSITION), J = q.attributes.JOINTS_0 !== undefined ? read(q.attributes.JOINTS_0) : null; for (let i = 0; i < P.length / 3; i += 7) { const m = J ? list[J[i * 4]] || I4 : world(n); for (let k = 0; k < 3; k++) { const v = m[k] * P[i * 3] + m[k + 4] * P[i * 3 + 1] + m[k + 8] * P[i * 3 + 2] + m[k + 12]; least[k] = Math.min(least[k], v); most[k] = Math.max(most[k], v); } } }
    const tall = most[1] - least[1] || 1, k = 1.78 / tall, whole = gun ? I4 : [k, 0, 0, 0, 0, k, 0, 0, 0, 0, k, 0, -(least[0] + most[0]) / 2 * k, -least[1] * k, -(least[2] + most[2]) / 2 * k, 1], bones = new Float32Array((joints.length + 1) * 12), sheet = gl.createTexture();
    gl.activeTexture(gl.TEXTURE0 + UNIT.uBones); gl.bindTexture(gl.TEXTURE_2D, sheet); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    const before = (seconds, part) => {
      const at = pose(seconds), put2 = (m, i) => { for (let r = 0; r < 3; r++) for (let c = 0; c < 4; c++) bones[i * 12 + r * 4 + c] = m[c * 4 + r]; };
      joints.forEach((n, i) => put2(times(whole, inverse ? times(at(n), inverse.subarray(i * 16, i * 16 + 16)) : at(n)), i)); put2(times(whole, part.node >= 0 ? at(part.node) : I4), joints.length);
      gl.activeTexture(gl.TEXTURE0 + UNIT.uBones); gl.bindTexture(gl.TEXTURE_2D, sheet); gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA32F, bones.length / 4, 1, 0, gl.RGBA, gl.FLOAT, bones);
    };
    return gun ? { middle: (least[2] + most[2]) / 2, size: (most[2] - least[2]) / 2, parts, before } : { middle: .9, size: 1, parts, before };
  }
  let whiteOne = null, whiteOf = null;
  const white = () => { if (whiteOf !== gl) { whiteOf = gl; const c = document.createElement('canvas'); c.width = c.height = 1; const g = c.getContext('2d'); g.fillStyle = '#fff'; g.fillRect(0, 0, 1, 1); whiteOne = texture(c, true); } return whiteOne; };
  const given = new Map();
  const matrix = ({ t, r, s, m }) => { if (m) return m; const [x, y, z, w] = r; return [(1 - 2 * (y * y + z * z)) * s[0], 2 * (x * y + z * w) * s[0], 2 * (x * z - y * w) * s[0], 0, 2 * (x * y - z * w) * s[1], (1 - 2 * (x * x + z * z)) * s[1], 2 * (y * z + x * w) * s[1], 0, 2 * (x * z + y * w) * s[2], 2 * (y * z - x * w) * s[2], (1 - 2 * (x * x + y * y)) * s[2], 0, t[0], t[1], t[2], 1]; };
  const times = (a, b) => { const o = new Array(16); for (let c = 0; c < 4; c++) for (let r = 0; r < 4; r++) o[c * 4 + r] = a[r] * b[c * 4] + a[r + 4] * b[c * 4 + 1] + a[r + 8] * b[c * 4 + 2] + a[r + 12] * b[c * 4 + 3]; return o; };

  // ---------------------------------------------------------------- one picture
  // How much of the two colors is in every number was measured with black and white.
  const mixed = (v, main, accent) => v[0].map((x, i) => i < 3 ? x + (v[1][i] - x) * main[i] + (v[2][i] - x) * accent[i] : x);
  function repaint(part, tint) {
    const key = tint ? tint.main + tint.accent : ''; if (part.painted === key || !part.colors) return; part.painted = key;
    const bytes = part.bytes.slice(), places = part.colors[0], n = bytes.length / part.stride, all = part.colorBytes, at = part.attributes.map(a => a[5]).sort((a, b) => a - b);
    if (tint) { const main = light(tint.main), accent = light(tint.accent); places.forEach((p, i) => { const c = (p - at.filter(o => o <= p).at(-1)) % 4; if (c > 2) return; for (let k = 0; k < n; k++) { const base = all[i * n + k], a = all[(places.length + i) * n + k], b = all[(2 * places.length + i) * n + k]; bytes[k * part.stride + p] = Math.max(0, Math.min(255, base + (a - base) * main[c] + (b - base) * accent[c])); } }); }
    gl.bindBuffer(gl.ARRAY_BUFFER, part.shape.buffer); gl.bufferData(gl.ARRAY_BUFFER, bytes, gl.STATIC_DRAW);
  }
  function draw(m, spec, cover, w, h, view, seconds, effect, power = 0) {
    if (effect && spec.finish.pattern === 'code') cover = Fx.paint(effect, spec.finish, seconds, power);
    cover = cover || white();
    if (canvas.width < w || canvas.height < h) { canvas.width = Math.max(canvas.width, w); canvas.height = Math.max(canvas.height, h); }
    gl.viewport(0, canvas.height - h, w, h); gl.disable(gl.SCISSOR_TEST); gl.depthMask(true); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT); gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LEQUAL);
    const long = spec.model.startsWith('gun-'), f = 1 / Math.tan(7 * Math.PI / 180), wide = w / h, size = m.size * (long ? 1.06 : 1.08) / view.zoom, need = long ? Math.max(size / wide, size * .42) : Math.max(size, size * .62 / wide), far = need * f + m.size * .3;
    const cy = Math.cos(view.yaw), sy = Math.sin(view.yaw), cp = Math.cos(view.nod), sp = Math.sin(view.nod), back = [sy * cp, sp, cy * cp], right = [cy, 0, -sy], up = [-sy * sp, cp, -cy * sp], middle = long ? [0, 0, m.middle] : [0, m.middle + (view.lift || 0) * m.size, 0], eye = middle.map((v, i) => v + back[i] * far), dot = a => -(a[0] * eye[0] + a[1] * eye[1] + a[2] * eye[2]);
    const near = Math.max(.02, far - m.size * 3), end = far + m.size * 4, a = -(end + near) / (end - near), b = -2 * end * near / (end - near), fx = f / wide;
    const look = new Float32Array([right[0] * fx, up[0] * f, back[0] * a, -back[0], right[1] * fx, up[1] * f, back[1] * a, -back[1], right[2] * fx, up[2] * f, back[2] * a, -back[2], dot(right) * fx, dot(up) * f, dot(back) * a + b, -dot(back)]);
    const finish = spec.finish, paint = finish && { uFinish: [Math.max(0, PATTERN.indexOf(finish.pattern))], uFinishDark: light(finish.dark), uFinishMain: light(finish.main), uFinishLight: light(finish.light), uFinishForm: [+finish.size, +finish.metal] };
    for (const part of m.parts) {
      const n = part.numbers, dragon = 'uGrow' in n;
      if (dragon && !(finish && finish.dragon)) continue;
      const p = program(part.program); gl.useProgram(p.p);
      if (m.before) m.before(seconds, part);
      for (const k in n) set(p, k, n[k][1]);
      for (const k in part.moving) { const v = part.moving[k], t = seconds / .14 % (2 * (v.frames - 1)), s = t < v.frames - 1 ? t : 2 * (v.frames - 1) - t, i = Math.min(v.frames - 2, Math.floor(s)), q = s - i; for (let c = 0; c < v.n; c++) { const x = v.all[i * v.n + c]; v.now[c] = x + (v.all[(i + 1) * v.n + c] - x) * q; } set(p, k, v.now); }
      if (spec.tint) for (const k in part.tints) set(p, k, mixed(part.tints[k], light(spec.tint.main), light(spec.tint.accent)));
      if (part.colors) repaint(part, spec.tint);
      set(p, 'uFinish', [0]); set(p, 'uFinishLight', [0, 0, 0]);
      if (paint && part.wear >= 0) { for (const k in paint) set(p, k, paint[k]); set(p, 'uFinishOn', [part.wear]); if ('uAura' in n) set(p, 'uAura', paint.uFinishLight.map(v => v * (.12 + .16 * (finish.quality || 0)))); }
      if (dragon) set(p, 'uColor', light(finish.light).map(v => v * 1.45));
      if (n.uSun) { const s = n.uSun[1]; set(p, 'uSun', [s[0] * cy + s[2] * sy, s[1], s[2] * cy - s[0] * sy]); }
      set(p, 'uViewProjection', look); set(p, 'uEye', eye); set(p, 'uTime', [seconds]);
      for (const [unit, t] of part.textures) { gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, t); }
      gl.activeTexture(gl.TEXTURE0 + UNIT.uFinishPicture); gl.bindTexture(gl.TEXTURE_2D, cover);
      gl.activeTexture(gl.TEXTURE0 + UNIT.uShadowMap); gl.bindTexture(gl.TEXTURE_2D, dummy);
      if (part.blend) { gl.enable(gl.BLEND); part.to === 1 ? gl.blendFuncSeparate(gl.ONE, gl.ONE, gl.ZERO, gl.ONE) : gl.blendFuncSeparate(part.from, part.to, gl.ONE, gl.ONE_MINUS_SRC_ALPHA); } else gl.disable(gl.BLEND);
      gl.depthMask(!!part.depth); part.cull ? gl.enable(gl.CULL_FACE) : gl.disable(gl.CULL_FACE);
      for (const i of p.inputs) if (!part.attributes.some(x => x[0] === i)) gl.vertexAttribI4ui(i, 0, 0, 0, 1);
      gl.bindVertexArray(part.shape.array); gl.drawElements(gl.TRIANGLES, part.shape.count, part.shape.wide ? gl.UNSIGNED_INT : gl.UNSIGNED_SHORT, 0);
    }
    gl.bindVertexArray(null); gl.depthMask(true);
    if (effect) Fx.sparks(effect, spec.finish, seconds, power, look, h * .5 * f, long ? 0 : spec.model === 'blade' ? 2 : 1, long ? m.middle + m.size * .42 : 1.85);
  }

  // ---------------------------------------------------------------- which model belongs to a thing
  const START = { gun: [1.3, .1], clothes: [.34, .03], hair: [.45, .02], pack: [-.42, .16], blade: [.5, 0], turtle: [.85, .2], charm: [.4, .1] };
  const startOf = name => { const [yaw, nod] = START[name.split('-')[0]] || START.clothes; return { yaw, nod, zoom: 1 }; };
  const finishOf = (id, more) => { const e = (more || []).find(x => x.kind === 'finish' && x.fields.id === id); if (e) return finishFrom(e.fields); const f = index.looks['finish/' + id]; return f && { ...f, pattern: PATTERN[f.pattern] }; };
  const BODY = { 1: 'gun-qbz', 2: 'gun-ak', 3: 'gun-khmer' };
  const GRADE = { rare: 0, epic: 1, legendary: 2, mythic: 3 };
  const finishFrom = f => ({ pattern: PATTERN.includes(f.pattern) ? f.pattern : 'paint', dark: hue(f.dark, '#101010'), main: hue(f.main, '#808080'), light: hue(f.light, '#ffffff'), size: +(f.size || 6), metal: +(f.metal || .3), quality: GRADE[f.quality] ?? 0, dragon: +f.dragon === 1 ? 1 : 0, body: +(f.body || 0), model: f.model && /^[a-z0-9]+$/.test(f.model) ? `gun-file:models/${f.model}.glb` : undefined, picture: f.pattern === 'picture' ? f.picture : undefined, effect: f.effect || undefined, code: f.code });
  const hue = (c, other) => /^#[0-9a-f]{6}$/i.test(c || '') ? c : other;
  // kind and fields as in the catalog; entries: all own things, for clothes that wear an own skin.
  async function specOf(kind, fields, entries, on) {
    await getIndex();
    const looks = index.looks, two = (l, main, accent) => ({ main: hue(main, l?.main || '#808080'), accent: hue(accent, l?.accent || '#ffffff') });
    if (kind === 'clothes' || kind === 'outfit') {
      const l = looks['outfit/' + fields.like] || looks['outfit/angkor'], file = fields.model || l.model, name = file ? Object.keys(looks).find(k => k.startsWith('outfit/') && looks[k].model === file && index.models['clothes-' + k.slice(7)]) : 'outfit/' + l.like, dress = fields.dress || (fields.like && !fields.model ? l.dress : '');
      const model2 = name && index.models['clothes-' + name.slice(7)] ? 'clothes-' + name.slice(7) : file ? `file:characters/${file}.glb` : 'clothes-crimson', first = looks['outfit/' + model2.slice(8)], tint = two(l, fields.main, fields.accent);
      return { model: model2, finish: dress ? finishOf(dress, entries) : undefined, tint: first && first.main === tint.main && first.accent === tint.accent ? undefined : tint };
    }
    if (kind === 'finish') {
      const f = finishFrom(fields), model2 = on || f.model || (BODY[f.body] || 'gun-rifle');
      return { model: model2, finish: f };
    }
    if (kind === 'pack') { const l = looks['pack/' + fields.like] || looks['pack/dragon'], first = looks['pack/' + l.like], tint = two(l, fields.main, fields.accent); return { model: 'pack-' + l.like, tint: first.main === tint.main && first.accent === tint.accent ? undefined : tint }; }
    if (kind === 'blade') return { model: 'blade', tint: two(null, fields.main, fields.accent) };
    if (kind === 'hair') return { model: 'hair', tint: two(null, fields.main, fields.accent) };
    if (kind === 'charm') return index.models['charm-' + fields.id] ? { model: 'charm-' + fields.id } : null;
    return null;
  }
  // A thing of the shop by its key, inside the app or an own one.
  async function specOfKey(key, entries) {
    await getIndex();
    const [kind, id] = key.split('/'), e = (entries || []).find(x => (x.kind === 'clothes' ? 'outfit' : x.kind) === kind && x.fields.id === id); if (e) return specOf(e.kind, e.fields, entries);
    const l = index.looks[key];
    if (kind === 'finish') { const f = finishOf(id); return f && { model: f.model || BODY[f.body] || 'gun-rifle', finish: f }; }
    if (kind === 'charm') return specOf('charm', { id });
    return l ? specOf(kind, kind === 'outfit' ? { like: id } : { like: l.like, main: l.main, accent: l.accent }, entries) : null;
  }

  // ---------------------------------------------------------------- live views and still pictures
  const size2 = c => { const r = Math.min(2, devicePixelRatio || 1), w = Math.max(16, Math.round(c.clientWidth * r)), h = Math.max(16, Math.round(c.clientHeight * r)); if (c.width !== w || c.height !== h) { c.width = w; c.height = h; } return [w, h]; };
  async function ready(spec) { await getIndex(); await start(); const m = await model(spec.model), cover = spec.finish && spec.finish.picture ? await skinPicture(spec.finish.picture) : null, effect = spec.finish ? await effectOf(spec.finish) : null; return [m, cover, effect]; }
  let running = 0;
  function loop(now) {
    running = 0; let any = false;
    for (const v of views) {
      if (!v.canvas.isConnected) { if (v.seen) views.delete(v); else any = true; continue; }
      v.seen = true; any = true;
      if (document.hidden || !v.model || !gl || now - v.last < 15) continue;
      const box = v.canvas.getBoundingClientRect(); if (box.bottom < 0 || box.top > innerHeight) continue;
      v.last = now;
      if (!v.held && !v.touched) v.view.yaw += .004;
      const [w, h] = size2(v.canvas); draw(v.model, v.spec, v.cover, w, h, v.view, now / 1000, v.effect, v.shot ? Math.max(0, 1 - (now - v.shot) / 260) : 0);
      const g = v.canvas.getContext('2d'); g.clearRect(0, 0, w, h); g.drawImage(canvas, 0, 0, w, h, 0, 0, w, h);
    }
    if (any) running = requestAnimationFrame(loop);
  }
  // A view that can be turned with a finger. set(spec) changes what it shows.
  function live(canvas2, onState) {
    const v = { canvas: canvas2, view: startOf('clothes'), last: 0, held: false, touched: false }, points = new Map(); let turn = 0, gap = 0;
    canvas2.addEventListener('pointerdown', e => { canvas2.setPointerCapture(e.pointerId); points.set(e.pointerId, [e.clientX, e.clientY]); v.held = v.touched = true; gap = 0; });
    canvas2.addEventListener('pointermove', e => { const was = points.get(e.pointerId); if (!was) return; points.set(e.pointerId, [e.clientX, e.clientY]);
      if (points.size === 2) { const [a, b] = [...points.values()], d = Math.hypot(a[0] - b[0], a[1] - b[1]); if (gap) v.view.zoom = Math.max(.7, Math.min(5, v.view.zoom * d / gap)); gap = d; return; }
      v.view.yaw -= (e.clientX - was[0]) * .011; if (v.view.zoom > 1.25 && v.model && !v.spec.model.startsWith('gun-')) v.view.lift = Math.max(-.9, Math.min(.9, (v.view.lift || 0) + (e.clientY - was[1]) * .004 / v.view.zoom)); else v.view.nod = Math.max(-.5, Math.min(1.2, v.view.nod + (e.clientY - was[1]) * .006)); });
    for (const n of ['pointerup', 'pointercancel']) canvas2.addEventListener(n, e => { points.delete(e.pointerId); gap = 0; v.held = points.size > 0; });
    canvas2.addEventListener('wheel', e => { e.preventDefault(); v.touched = true; v.view.zoom = Math.max(.7, Math.min(5, v.view.zoom * Math.exp(-e.deltaY * .0012))); }, { passive: false });
    canvas2.addEventListener('dblclick', () => { v.view = startOf(v.spec.model); v.touched = false; });
    v.set = async spec => {
      const mine = ++turn, other = !v.spec || v.spec.model !== spec.model; if (other) onState?.('Loading the 3D model …');
      try { const [m, cover, effect] = await ready(spec); if (mine !== turn) return; if (other) { const old = v.view; v.view = startOf(spec.model); if (v.spec && v.spec.model.split('-')[0] === spec.model.split('-')[0]) v.view.yaw = old.yaw; } Object.assign(v, { spec, model: m, cover, effect }); onState?.(''); views.add(v); if (!running) running = requestAnimationFrame(loop); }
      catch (x) { if (mine === turn) onState?.(x.message); }
    };
    v.shoot = () => { v.shot = performance.now(); };
    v.face = () => { v.view = { ...startOf(v.spec?.model || 'clothes'), zoom: 3.6, lift: .74 }; v.touched = true; };
    v.whole = () => { v.view = startOf(v.spec?.model || 'clothes'); v.touched = true; };
    return v;
  }
  // One picture after the other, only for what is on the screen.
  const wanted = []; let busy = false, eyes = null;
  async function work() {
    if (busy) return; busy = true;
    while (wanted.length) { const [c, get] = wanted.shift(); if (!c.isConnected) continue; try { const spec = await get(); if (!spec) { c.dispatchEvent(new Event('none')); continue; } const [m, cover, effect] = await ready(spec), [w, h] = size2(c), view = startOf(spec.model); if (spec.model.startsWith('clothes')) view.zoom = 1; draw(m, spec, cover, w, h, view, 1, effect); c.getContext('2d').drawImage(canvas, 0, 0, w, h, 0, 0, w, h); c.classList.add('ready'); } catch { c.dispatchEvent(new Event('none')); } await new Promise(r => setTimeout(r)); }
    busy = false;
  }
  function still(get) {
    const c = document.createElement('canvas'); c.className = 'still';
    eyes = eyes || new IntersectionObserver(list => { for (const e of list) if (e.isIntersecting) { eyes.unobserve(e.target); wanted.push([e.target, e.target.get]); work(); } }, { rootMargin: '200px' });
    c.get = get; eyes.observe(c);
    return c;
  }
  const useFile = (name, data) => { const key = 'blob:' + name + ':' + data.length; given.set(key, data); return { model: 'file:' + key }; };
  const useGun = (name, data) => { const key = 'blob:' + name + ':' + data.length; given.set(key, data); return { model: 'gun-file:' + key }; };
  return { live, still, specOf, specOfKey, finishFrom, useFile, useGun, index: getIndex, PATTERN, forget: id => texts.delete(id) };
})();
