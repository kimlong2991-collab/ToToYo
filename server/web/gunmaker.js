'use strict';
// ------------------------------------------------------------------ gun maker: any 3D model becomes a weapon of the game
// Everything is done here in the browser: it turns the model the right way, makes it light in three steps, takes the
// magazine and the sight apart, and paints where flames burn. The game reads the result as models/NAME.glb.
const GunMaker = (() => {
  // How far weapons reach in front of the hand and behind it, in meters. The same as in game/weapons.h.
  const KINDS = { ar: ['Rifles (AR)', .66, .36], smg: ['SMG', .46, .30], sr: ['Snipers (SR)', .96, .42], dmr: ['DMR', .80, .40], sg: ['Shotguns', .62, .36], lmg: ['Machine guns (LMG)', .77, .38], pistol: ['Pistols', .22, .07] };
  const STEPS = [6500, 2000, 600];  // triangles near, further away and far

  // ---------------------------------------------------------------- reading
  const KIND = { 5120: Int8Array, 5121: Uint8Array, 5122: Int16Array, 5123: Uint16Array, 5125: Uint32Array, 5126: Float32Array }, WIDE = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 }, MOST = { 5120: 127, 5121: 255, 5122: 32767, 5123: 65535, 5125: 4294967295 };
  const matrixOf = n => {
    if (n.matrix) return n.matrix;
    const t = n.translation || [0, 0, 0], [x, y, z, w] = n.rotation || [0, 0, 0, 1], s = n.scale || [1, 1, 1];
    return [(1 - 2 * (y * y + z * z)) * s[0], 2 * (x * y + z * w) * s[0], 2 * (x * z - y * w) * s[0], 0, 2 * (x * y - z * w) * s[1], (1 - 2 * (x * x + z * z)) * s[1], 2 * (y * z + x * w) * s[1], 0, 2 * (x * z + y * w) * s[2], 2 * (y * z - x * w) * s[2], (1 - 2 * (x * x + y * y)) * s[2], 0, t[0], t[1], t[2], 1];
  };
  const times = (a, b) => { const o = new Array(16); for (let c = 0; c < 4; c++) for (let r = 0; r < 4; r++) o[c * 4 + r] = a[r] * b[c * 4] + a[r + 4] * b[c * 4 + 1] + a[r + 8] * b[c * 4 + 2] + a[r + 12] * b[c * 4 + 3]; return o; };

  // All triangles of a file in one list, and its materials.
  async function read(data) {
    const d = new DataView(data.buffer, data.byteOffset, data.byteLength);
    if (data.length < 20 || d.getUint32(0, true) !== 0x46546c67) throw new Error('This is no GLB model');
    const long = d.getUint32(12, true); let j; try { j = JSON.parse(new TextDecoder().decode(data.subarray(20, 20 + long))); } catch { throw new Error('This 3D model is damaged'); }
    const packed = (j.extensionsRequired || []).find(e => /draco|meshopt|basisu/i.test(e)); if (packed) throw new Error(`This model uses ${packed}. Export it without compression.`);
    const bin = data.slice(28 + long).buffer;
    const numbers = i => {
      const a = j.accessors[i], K = KIND[a.componentType], w = WIDE[a.type], out = new Float32Array(a.count * w); if (a.bufferView === undefined) return out;
      const v = j.bufferViews[a.bufferView], size = K.BYTES_PER_ELEMENT, step = v.byteStride || w * size, from = (v.byteOffset || 0) + (a.byteOffset || 0), most = a.normalized ? MOST[a.componentType] : 1;
      if (from % size || step % size || from + (a.count - 1) * step + w * size > bin.byteLength) throw new Error('This 3D model is damaged');
      const raw = new K(bin, from, (a.count - 1) * step / size + w); for (let n = 0; n < a.count; n++) for (let k = 0; k < w; k++) out[n * w + k] = raw[n * step / size + k] / most;
      return out;
    };
    const nodes = j.nodes || [], parent = {}, done = []; nodes.forEach((n, i) => (n.children || []).forEach(c => { parent[c] = i; }));
    const world = n => done[n] = done[n] || (parent[n] === undefined ? matrixOf(nodes[n]) : times(world(parent[n]), matrixOf(nodes[n])));
    const lows = nodes.some(n => /lod0/i.test(n.name || '')), P = [], N = [], U = [], C = [], M = []; let bare = false;
    for (const [n, node] of nodes.entries()) {
      if (node.mesh === undefined || (lows ? /lod[1-9]/i : /lod[1-9]|collision/i).test(node.name || '')) continue;
      const skin = node.skin === undefined ? null : j.skins[node.skin], inverse = skin && skin.inverseBindMatrices !== undefined ? numbers(skin.inverseBindMatrices) : null;
      const bones = skin && skin.joints.map((k, i) => inverse ? times(world(k), Array.from(inverse.subarray(i * 16, i * 16 + 16))) : world(k));
      for (const q of j.meshes[node.mesh].primitives) {
        if ((q.mode ?? 4) !== 4) continue;
        const A = q.attributes, p = numbers(A.POSITION), count = p.length / 3, m = A.NORMAL === undefined ? null : numbers(A.NORMAL), c = A.COLOR_0 === undefined ? null : numbers(A.COLOR_0), wide = c ? c.length / count : 0, J = bones && A.JOINTS_0 !== undefined ? numbers(A.JOINTS_0) : null;
        const material = j.materials?.[q.material] || {}, base = material.pbrMetallicRoughness?.baseColorTexture || material.extensions?.KHR_materials_pbrSpecularGlossiness?.diffuseTexture, set = A['TEXCOORD_' + (base?.texCoord || 0)] ?? A.TEXCOORD_0, u = set === undefined ? null : numbers(set), move = base?.extensions?.KHR_texture_transform, painted = !base && c;
        const pick = q.indices === undefined ? null : numbers(q.indices), sum = pick ? pick.length : count; bare = bare || !m;
        for (let i = 0; i + 2 < sum; i += 3) {
          for (let k = 0; k < 3; k++) {
            const v = pick ? pick[i + k] : i + k, t = J ? bones[J[v * 4]] || world(n) : world(n), x = p[v * 3], y = p[v * 3 + 1], z = p[v * 3 + 2];
            P.push(t[0] * x + t[4] * y + t[8] * z + t[12], t[1] * x + t[5] * y + t[9] * z + t[13], t[2] * x + t[6] * y + t[10] * z + t[14]);
            if (m) { const a = m[v * 3], b = m[v * 3 + 1], e = m[v * 3 + 2]; N.push(t[0] * a + t[4] * b + t[8] * e, t[1] * a + t[5] * b + t[9] * e, t[2] * a + t[6] * b + t[10] * e); } else N.push(0, 0, 0);
            const us = u ? u[v * 2] : 0, vs = u ? u[v * 2 + 1] : 0; U.push(us * (move?.scale?.[0] ?? 1) + (move?.offset?.[0] ?? 0), vs * (move?.scale?.[1] ?? 1) + (move?.offset?.[1] ?? 0));
            if (painted) C.push(c[v * wide], c[v * wide + 1], c[v * wide + 2]); else C.push(-1, -1, -1);
          }
          M.push(q.material ?? -1);
        }
      }
    }
    if (!M.length) throw new Error('This 3D model is empty');
    if (M.length > 1200000) throw new Error('This model has more than a million triangles. Make it lighter first.');
    const picture = async t => {
      const from = t === undefined ? undefined : j.textures[t.index], i = from?.source ?? from?.extensions?.EXT_texture_webp?.source; if (i === undefined) return null;
      const image = j.images[i], v = j.bufferViews[image.bufferView]; if (!v) throw new Error('The pictures are not inside the GLB file');
      return readPicture(new Blob([data.subarray(28 + long + (v.byteOffset || 0), 28 + long + (v.byteOffset || 0) + v.byteLength)], { type: image.mimeType }));
    };
    const known = new Map(), once = t => { if (t === undefined) return null; if (!known.has(t.index)) known.set(t.index, picture(t)); return known.get(t.index); };
    const materials = [];
    for (const m of [...(j.materials || []), {}]) {
      const r = m.pbrMetallicRoughness || {}, old = m.extensions?.KHR_materials_pbrSpecularGlossiness;
      materials.push({ color: r.baseColorFactor || old?.diffuseFactor || [1, 1, 1, 1], metal: r.metallicFactor ?? (old ? .3 : 1), rough: r.roughnessFactor ?? (old ? .5 : 1), glow: m.emissiveFactor || [0, 0, 0], holes: m.alphaMode && m.alphaMode !== 'OPAQUE' ? m.alphaCutoff ?? .5 : 0, colorPicture: await once(r.baseColorTexture || old?.diffuseTexture), metalPicture: await once(r.metallicRoughnessTexture), glowPicture: await once(m.emissiveTexture), normalPicture: await once(m.normalTexture) });
    }
    const mesh = { P: new Float32Array(P), N: new Float32Array(N), U: new Float32Array(U), C: new Float32Array(C), M: Int32Array.from(M, m => m < 0 ? materials.length - 1 : m), materials };
    if (bare) flatNormals(mesh);
    materials.forEach(m => { m.at = sampler(m); });
    return seen(mesh);
  }
  // The color of a material at a place of its picture: red, green, blue and alpha, all from 0 to 255.
  function sampler(m) {
    const c = m.color.map(v => v * 255); if (!m.colorPicture) return () => c;
    const k = Math.min(1, 1024 / Math.max(m.colorPicture.width, m.colorPicture.height)), w = Math.max(1, Math.round(m.colorPicture.width * k)), h2 = Math.max(1, Math.round(m.colorPicture.height * k)), d = cover(m.colorPicture, w, h2).getContext('2d').getImageData(0, 0, w, h2).data;
    return (u, v) => { const x = Math.min(w - 1, Math.floor((u - Math.floor(u)) * w)), y = Math.min(h2 - 1, Math.floor((v - Math.floor(v)) * h2)), i = (y * w + x) * 4; return [d[i], d[i + 1], d[i + 2], d[i + 3]]; };
  }
  // Without the triangles that the picture makes invisible. Some models are a flat card with a clear background.
  function seen(mesh) {
    const { U, M, materials } = mesh; if (!M.some(m => materials[m].holes && materials[m].colorPicture)) return mesh;
    const keep = []; for (let t = 0; t < M.length; t++) {
      const m = materials[M[t]]; if (!m.holes || !m.colorPicture) { keep.push(t); continue; }
      const c = [0, 1, 2].map(k => [U[t * 6 + k * 2], U[t * 6 + k * 2 + 1]]); let there = false;
      for (const w of [[1, 0, 0], [0, 1, 0], [0, 0, 1], [.34, .33, .33], [.6, .2, .2], [.2, .6, .2], [.2, .2, .6], [.5, .5, 0], [0, .5, .5], [.5, 0, .5]]) if (m.at(...[0, 1].map(k => w[0] * c[0][k] + w[1] * c[1][k] + w[2] * c[2][k]))[3] >= m.holes * 255) { there = true; break; }
      if (there) keep.push(t);
    }
    if (!keep.length || keep.length === M.length) return mesh;
    const cut = (a, n) => { const o = new a.constructor(keep.length * n); keep.forEach((t, i) => o.set(a.subarray(t * n, t * n + n), i * n)); return o; };
    return { ...mesh, P: cut(mesh.P, 9), N: cut(mesh.N, 9), U: cut(U, 6), C: cut(mesh.C, 9), M: cut(M, 1) };
  }
  function flatNormals({ P, N }) {
    for (let i = 0; i < P.length; i += 9) {
      const a = P[i + 3] - P[i], b = P[i + 4] - P[i + 1], c = P[i + 5] - P[i + 2], d = P[i + 6] - P[i], e = P[i + 7] - P[i + 1], f = P[i + 8] - P[i + 2], x = b * f - c * e, y = c * d - a * f, z = a * e - b * d, l = Math.hypot(x, y, z) || 1;
      for (let k = 0; k < 9; k += 3) if (!N[i + k] && !N[i + k + 1] && !N[i + k + 2]) { N[i + k] = x / l; N[i + k + 1] = y / l; N[i + k + 2] = z / l; }
    }
  }

  // ---------------------------------------------------------------- which way it lies
  // Three axes of the file for right, up and front of the game. A weapon is long, flat and has its parts below the barrel.
  function guess({ P }) {
    const low = [9e9, 9e9, 9e9], high = [-9e9, -9e9, -9e9]; for (let i = 0; i < P.length; i++) { const k = i % 3; if (P[i] < low[k]) low[k] = P[i]; if (P[i] > high[k]) high[k] = P[i]; }
    const size = low.map((v, k) => high[k] - v), order = [0, 1, 2].sort((a, b) => size[b] - size[a]), z = order[0], y = order[1];
    // The middle of the surface is above the middle of the box, and the barrel is the thin end.
    let area = 0, mean = 0; const ends = [[9e9, -9e9], [9e9, -9e9]];
    for (let i = 0; i < P.length; i += 9) {
      const v = [0, 1, 2].map(k => [P[i + k * 3], P[i + k * 3 + 1], P[i + k * 3 + 2]]), a = [0, 1, 2].map(k => v[1][k] - v[0][k]), b = [0, 1, 2].map(k => v[2][k] - v[0][k]), s = Math.hypot(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]);
      area += s; mean += s * (v[0][y] + v[1][y] + v[2][y]) / 3;
      for (const q of v) { const t = (q[z] - low[z]) / size[z], e = t < .16 ? ends[0] : t > .84 ? ends[1] : null; if (e) { e[0] = Math.min(e[0], q[y]); e[1] = Math.max(e[1], q[y]); } }
    }
    const up = mean / area > (low[y] + high[y]) / 2 ? 1 : -1, front = ends[1][1] - ends[1][0] <= ends[0][1] - ends[0][0] ? 1 : -1;
    return { z, y, up, front, low, high };
  }
  // form: what guess() found, changed by the buttons. move: { long, front, up } in meters and parts.
  function turned(mesh, form, kind, move) {
    const [, reach, back] = KINDS[kind], { z, y, up, front, low, high } = form, x = 3 - z - y, k = (reach + back) * move.long / (high[z] - low[z]);
    // Right, up and front must not become a mirror picture.
    const even = (y - x + 3) % 3 === 1 ? 1 : -1, side = up * front * even, n = mesh.M.length * 3, P = new Float32Array(n * 3), N = new Float32Array(n * 3);
    const end = front > 0 ? high[z] : -low[z], middle = (low[x] + high[x]) / 2 * side;
    // The barrel is at the height of the barrel of the game: 5.5 cm above the hand.
    let least = 9e9, most = -9e9; for (let i = 0; i < n; i++) if (end - mesh.P[i * 3 + z] * front < (high[z] - low[z]) * .035) { const v = mesh.P[i * 3 + y] * up; least = Math.min(least, v); most = Math.max(most, v); }
    const bore = (least + most) / 2;
    for (let i = 0; i < n; i++) {
      P[i * 3] = (mesh.P[i * 3 + x] * side - middle) * k; P[i * 3 + 1] = (mesh.P[i * 3 + y] * up - bore) * k + .055 + move.up; P[i * 3 + 2] = (mesh.P[i * 3 + z] * front - end) * k + reach + move.front;
      const a = mesh.N[i * 3 + x] * side, b = mesh.N[i * 3 + y] * up, c = mesh.N[i * 3 + z] * front, l = Math.hypot(a, b, c) || 1; N[i * 3] = a / l; N[i * 3 + 1] = b / l; N[i * 3 + 2] = c / l;
    }
    return { ...mesh, P, N };
  }

  // ---------------------------------------------------------------- lighter
  // Points of the surface (places) go into each other where it is seen least. A place can have several corners, because the
  // picture is cut into pieces. A corner goes along the same piece of the picture, so nothing is torn.
  async function lighter(mesh, steps, tell) {
    const n = mesh.M.length * 3; let size = 0; for (let i = 0; i < n * 3; i++) size = Math.max(size, Math.abs(mesh.P[i]));
    // Very fine models are made coarser first: points in one small cube are one point.
    const grid = mesh.M.length > 160000 ? 420 : 60000, places = new Map(), corners = new Map(), place = [], X = [], first = [], T = new Int32Array(n);
    for (let i = 0; i < n; i++) {
      const q = [0, 1, 2].map(k => Math.round(mesh.P[i * 3 + k] / size * grid)), key = q.join(); let p = places.get(key);
      if (p === undefined) { p = X.length / 3; places.set(key, p); X.push(mesh.P[i * 3], mesh.P[i * 3 + 1], mesh.P[i * 3 + 2]); }
      const t = i / 3 | 0, c = `${p},${mesh.M[t]},${Math.round(mesh.U[i * 2] * 4096)},${Math.round(mesh.U[i * 2 + 1] * 4096)},${grid === 420 ? '' : [0, 1, 2].map(k => Math.round(mesh.N[i * 3 + k] * 3))},${mesh.C[i * 3] < 0 ? '' : [0, 1, 2].map(k => Math.round(mesh.C[i * 3 + k] * 24))}`; let w = corners.get(c);
      if (w === undefined) { w = first.length; corners.set(c, w); first.push(i); place.push(p); }
      T[i] = w;
    }
    places.clear(); corners.clear();
    const count = X.length / 3, Q = new Float64Array(count * 10), around = Array.from({ length: count }, () => []), dead = new Uint8Array(mesh.M.length), stamp = new Uint32Array(count), out = []; let alive = 0;
    const at = (t, k) => place[T[t * 3 + k]], cross = (a, b, c) => { const ax = X[b * 3] - X[a * 3], ay = X[b * 3 + 1] - X[a * 3 + 1], az = X[b * 3 + 2] - X[a * 3 + 2], bx = X[c * 3] - X[a * 3], by = X[c * 3 + 1] - X[a * 3 + 1], bz = X[c * 3 + 2] - X[a * 3 + 2]; return [ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx]; };
    const plane = (p, a, b, c, d, w) => { p *= 10; Q[p] += w * a * a; Q[p + 1] += w * a * b; Q[p + 2] += w * a * c; Q[p + 3] += w * a * d; Q[p + 4] += w * b * b; Q[p + 5] += w * b * c; Q[p + 6] += w * b * d; Q[p + 7] += w * c * c; Q[p + 8] += w * c * d; Q[p + 9] += w * d * d; };
    const edges = new Map();
    for (let t = 0; t < dead.length; t++) {
      const v = [at(t, 0), at(t, 1), at(t, 2)]; if (v[0] === v[1] || v[1] === v[2] || v[0] === v[2]) { dead[t] = 1; continue; }
      alive++; for (const p of v) around[p].push(t);
      const m = cross(...v), l = Math.hypot(...m); if (l > 0) { const [a, b, c] = m.map(x => x / l), d = -(a * X[v[0] * 3] + b * X[v[0] * 3 + 1] + c * X[v[0] * 3 + 2]); for (const p of v) plane(p, a, b, c, d, l); }
      for (let k = 0; k < 3; k++) { const a = v[k], b = v[(k + 1) % 3], key = a < b ? a * count + b : b * count + a; edges.set(key, (edges.get(key) || 0) + 1); }
    }
    // Open edges stay where they are.
    for (let t = 0; t < dead.length; t++) if (!dead[t]) for (let k = 0; k < 3; k++) {
      const a = at(t, k), b = at(t, (k + 1) % 3); if (edges.get(a < b ? a * count + b : b * count + a) !== 1) continue;
      const m = cross(at(t, 0), at(t, 1), at(t, 2)), e = [0, 1, 2].map(i => X[b * 3 + i] - X[a * 3 + i]), s = [e[1] * m[2] - e[2] * m[1], e[2] * m[0] - e[0] * m[2], e[0] * m[1] - e[1] * m[0]], l = Math.hypot(...s); if (!l) continue;
      const [x, y, z] = s.map(v => v / l), d = -(x * X[a * 3] + y * X[a * 3 + 1] + z * X[a * 3 + 2]), w = 6 * (e[0] ** 2 + e[1] ** 2 + e[2] ** 2); plane(a, x, y, z, d, w); plane(b, x, y, z, d, w);
    }
    const error = (u, v) => { const a = u * 10, b = v * 10, x = X[v * 3], y = X[v * 3 + 1], z = X[v * 3 + 2], q = i => Q[a + i] + Q[b + i]; return Math.max(0, q(0) * x * x + 2 * q(1) * x * y + 2 * q(2) * x * z + 2 * q(3) * x + q(4) * y * y + 2 * q(5) * y * z + 2 * q(6) * y + q(7) * z * z + 2 * q(8) * z + q(9)); };
    // Where each corner of u goes when u goes into v, or null. Also how much of the picture would be torn.
    const goes = (u, v) => {
      const to = new Map(), both = []; for (const t of around[u]) if (!dead[t]) { let a = -1, b = -1; for (let k = 0; k < 3; k++) { const p = at(t, k); if (p === u) a = T[t * 3 + k]; else if (p === v) b = T[t * 3 + k]; } if (b >= 0) { both.push(t); if (!to.has(a)) to.set(a, b); } }
      let torn = 0;
      for (const t of around[u]) if (!dead[t] && !both.includes(t)) {
        const v3 = [at(t, 0), at(t, 1), at(t, 2)], k = v3.indexOf(u), a = T[t * 3 + k], old = cross(...v3); v3[k] = v; if (v3[(k + 1) % 3] === v || v3[(k + 2) % 3] === v) return null;
        const now = cross(...v3), l = Math.hypot(...old) * Math.hypot(...now); if (l <= 0 || (old[0] * now[0] + old[1] * now[1] + old[2] * now[2]) < .25 * l) return null;
        if (!to.has(a)) {
          const i = first[a]; let best = -1, near = 9e9;
          for (const s of around[v]) if (!dead[s] && mesh.M[s] === mesh.M[t]) for (let q = 0; q < 3; q++) if (at(s, q) === v) { const w = T[s * 3 + q], o = first[w], far = Math.hypot(mesh.U[i * 2] - mesh.U[o * 2], mesh.U[i * 2 + 1] - mesh.U[o * 2 + 1]); if (far < near) { near = far; best = w; } }
          if (best < 0) return null; to.set(a, best); torn += near;
        }
      }
      return { to, both, torn };
    };
    const heap = [], up = i => { const e = heap[i]; while (i) { const p = i - 1 >> 1; if (heap[p][0] <= e[0]) break; heap[i] = heap[p]; i = p; } heap[i] = e; }, pop = () => { const e = heap[0], l = heap.pop(); if (heap.length) { let i = 0; for (;;) { let c = i * 2 + 1; if (c >= heap.length) break; if (c + 1 < heap.length && heap[c + 1][0] < heap[c][0]) c++; if (heap[c][0] >= l[0]) break; heap[i] = heap[c]; i = c; } heap[i] = l; } return e; };
    const push = (a, b) => { const x = error(a, b), y = error(b, a), [u, v, e] = x <= y ? [a, b, x] : [b, a, y]; heap.push([e, u, v, stamp[u] + stamp[v] * 4294967296, 0]); up(heap.length - 1); };
    for (const key of edges.keys()) push(Math.floor(key / count), key % count);
    edges.clear(); let turns = 0; const start = alive;
    const keep = () => { const list = []; for (let t = 0; t < dead.length; t++) if (!dead[t]) list.push(first[T[t * 3]], first[T[t * 3 + 1]], first[T[t * 3 + 2]], t); out.push(list); };
    for (const step of steps) {
      while (alive > step && heap.length) {
        if (++turns % 6000 === 0) { tell?.(1 - (alive - steps.at(-1)) / Math.max(1, start - steps.at(-1))); await new Promise(r => setTimeout(r)); }
        const [e, u, v, was, tried] = pop(); if (was !== stamp[u] + stamp[v] * 4294967296) continue;
        const way = goes(u, v), extra = way ? way.torn * way.torn * 1e-4 + way.torn * 1e-6 : 0;
        if (!way) { if (!tried) { const o = error(v, u); heap.push([o, v, u, stamp[v] + stamp[u] * 4294967296, 1]); up(heap.length - 1); } continue; }
        if (tried < 2 && extra > 0) { heap.push([e + extra, u, v, was, 2]); up(heap.length - 1); continue; }  // a torn picture comes later
        for (const t of way.both) { dead[t] = 1; alive--; }
        for (const t of around[u]) if (!dead[t]) { for (let k = 0; k < 3; k++) if (at(t, k) === u) T[t * 3 + k] = way.to.get(T[t * 3 + k]); around[v].push(t); }
        around[u] = []; stamp[u]++; stamp[v]++; for (let i = 0; i < 10; i++) Q[v * 10 + i] += Q[u * 10 + i];
        around[v] = around[v].filter(t => !dead[t]); const near = new Set(); for (const t of around[v]) for (let k = 0; k < 3; k++) if (at(t, k) !== v) near.add(at(t, k)); for (const o of near) push(v, o);
      }
      keep();
    }
    return out;  // for each step: three corners and the triangle that they come from
  }

  // ---------------------------------------------------------------- writing
  // Which part a triangle belongs to: 0 body, 1 magazine, 2 sight.
  const partOf = (y, z, cut) => cut.magazine && z > cut.magazine[0] && z < cut.magazine[1] && y < cut.magazine[2] ? 1 : cut.sight && z > cut.sight[0] && z < cut.sight[1] && y > cut.sight[2] ? 2 : 0;
  async function write(mesh, steps, cut) {
    const chunks = [], views = [], accessors = []; let sum = 0;
    const add = (bytes, target) => { const pad = (4 - sum % 4) % 4; if (pad) { chunks.push(new Uint8Array(pad)); sum += pad; } views.push({ buffer: 0, byteOffset: sum, byteLength: bytes.byteLength, ...(target && { target }) }); chunks.push(new Uint8Array(bytes.buffer, bytes.byteOffset, bytes.byteLength)); sum += bytes.byteLength; return views.length - 1; };
    const list = (data, type, kind, more) => { accessors.push({ bufferView: add(data, more?.index ? 34963 : 34962), componentType: kind, count: data.length / WIDE[type], type, ...(more?.normalized && { normalized: true }), ...(more?.limits && { min: more.limits[0], max: more.limits[1] }) }); return accessors.length - 1; };
    const used = [...new Set(mesh.M)], dyed = mesh.C.some(c => c >= 0), nodes = [], meshes = [], palette = [], paletteOf = new Map(), most = used.length > 2 ? 512 : used.length > 1 ? 1024 : 2048;
    for (const [level, corners] of steps.entries()) {
      const primitives = [];
      for (const m of used) {
        const P = [], N = [], G = [], U = [], J = [], I = [], known = new Map(), material = mesh.materials[m], bumps = !!material.normalPicture;
        for (let q = 0; q < corners.length; q += 4) {
          if (mesh.M[corners[q + 3]] !== m) continue;
          const c = [corners[q], corners[q + 1], corners[q + 2]], mean = k => (mesh.P[c[0] * 3 + k] + mesh.P[c[1] * 3 + k] + mesh.P[c[2] * 3 + k]) / 3, part = partOf(mean(1), mean(2), cut), flat = mesh.C[c[0] * 3] >= 0;
          let cell = -1; if (flat) { const rgb = [0, 1, 2].map(k => Math.round((mesh.C[c[0] * 3 + k] + mesh.C[c[1] * 3 + k] + mesh.C[c[2] * 3 + k]) / 3 * 31)), key = rgb.join(); if (!paletteOf.has(key) && palette.length < 4096) { paletteOf.set(key, palette.length); palette.push(rgb.map(v => v / 31)); } cell = paletteOf.get(key) ?? 0; }
          let tangent = [1, 0, 0]; if (bumps) { const e = (a, k) => mesh.P[c[a] * 3 + k] - mesh.P[c[0] * 3 + k], u1 = mesh.U[c[1] * 2] - mesh.U[c[0] * 2], v1 = mesh.U[c[1] * 2 + 1] - mesh.U[c[0] * 2 + 1], u2 = mesh.U[c[2] * 2] - mesh.U[c[0] * 2], v2 = mesh.U[c[2] * 2 + 1] - mesh.U[c[0] * 2 + 1], d = u1 * v2 - u2 * v1; if (Math.abs(d) > 1e-12) tangent = [0, 1, 2].map(k => (e(1, k) * v2 - e(2, k) * v1) / d); }
          for (const i of c) {
            const key = i + ',' + part + ',' + cell; let v = known.get(key);
            if (v === undefined) { v = P.length / 3; known.set(key, v); for (let k = 0; k < 3; k++) { P.push(mesh.P[i * 3 + k]); N.push(mesh.N[i * 3 + k]); } G.push(0, 0, 0); if (flat) U.push((cell % 64 + .5) / 64, ((cell / 64 | 0) + .5) / 64); else U.push(mesh.U[i * 2], mesh.U[i * 2 + 1]); J.push(part, 0, 0, 0); }
            for (let k = 0; k < 3; k++) G[v * 3 + k] += tangent[k]; I.push(v);
          }
        }
        if (!I.length) continue;
        const limits = [[9e9, 9e9, 9e9], [-9e9, -9e9, -9e9]]; P.forEach((v, i) => { limits[0][i % 3] = Math.min(limits[0][i % 3], Math.fround(v)); limits[1][i % 3] = Math.max(limits[1][i % 3], Math.fround(v)); });
        const attributes = { POSITION: list(new Float32Array(P), 'VEC3', 5126, { limits }), NORMAL: list(new Float32Array(N), 'VEC3', 5126), TEXCOORD_0: list(new Float32Array(U), 'VEC2', 5126), JOINTS_0: list(new Uint8Array(J), 'VEC4', 5121), WEIGHTS_0: list(Uint8Array.from({ length: J.length }, (_, i) => i % 4 ? 0 : 255), 'VEC4', 5121, { normalized: true }) };
        if (bumps) { const T = new Float32Array(P.length / 3 * 4); for (let v = 0; v < P.length / 3; v++) { const g = [0, 1, 2].map(k => G[v * 3 + k]), l = Math.hypot(...g) || 1; T.set([g[0] / l, g[1] / l, g[2] / l, 1], v * 4); } attributes.TANGENT = list(T, 'VEC4', 5126); }
        primitives.push({ attributes, indices: list(P.length / 3 > 65535 ? new Uint32Array(I) : new Uint16Array(I), 'SCALAR', P.length / 3 > 65535 ? 5125 : 5123, { index: true }), material: used.indexOf(m) });
      }
      nodes.push({ name: level ? 'gun_LOD' + level : 'gun', mesh: meshes.length, skin: 0 }); meshes.push({ name: level ? 'gun_LOD' + level : 'gun', primitives });
    }
    const images = [], textures = [], made = new Map();
    const picture = async (image, limit) => {
      if (!image) return undefined; const key = image; if (made.has(key)) return made.get(key);
      const k = Math.min(1, limit / Math.max(image.width, image.height)), c = image.getContext && k === 1 ? image : cover(image, Math.max(1, Math.round(image.width * k)), Math.max(1, Math.round(image.height * k)));
      images.push({ bufferView: add(new Uint8Array(await (await pngOf(c)).arrayBuffer())), mimeType: 'image/png' }); textures.push({ source: images.length - 1 }); const t = { index: textures.length - 1 }; made.set(key, t); return t;
    };
    let colors = null; if (dyed) { colors = canvasOf(64, 64); const g = colors.getContext('2d'); palette.forEach((v, i) => { g.fillStyle = `rgb(${v.map(x => Math.round((x <= .0031308 ? x * 12.92 : 1.055 * x ** (1 / 2.4) - .055) * 255))})`; g.fillRect(i % 64, i / 64 | 0, 1, 1); }); }
    const materials = [];
    for (const m of used) {
      const a = mesh.materials[m], painted = !a.colorPicture && colors, base = await picture(a.colorPicture || colors, most), metal = await picture(a.metalPicture, most / 2), glow = await picture(a.glowPicture, most / 2), bump = await picture(a.normalPicture, most / 2);
      // All metal would be black in the shade of the game.
      materials.push({ pbrMetallicRoughness: { baseColorFactor: painted ? [1, 1, 1, 1] : a.color, metallicFactor: Math.min(.7, a.metal), roughnessFactor: Math.max(.25, a.rough), ...(base && { baseColorTexture: base }), ...(metal && { metallicRoughnessTexture: metal }) }, emissiveFactor: a.glow, ...(glow && { emissiveTexture: glow }), ...(bump && { normalTexture: bump }), ...(a.holes && a.colorPicture && { alphaMode: 'MASK', alphaCutoff: a.holes }), doubleSided: true });
    }
    const inverse = new Float32Array(48); for (let i = 0; i < 3; i++) for (let k = 0; k < 4; k++) inverse[i * 16 + k * 5] = 1;
    const bind = list(inverse, 'MAT4', 5126), bones = nodes.length; for (const name of ['gun.body', 'gun.magazine', 'gun.sight'].slice(0, cut.sight ? 3 : 2)) nodes.push({ name });
    accessors[bind].count = nodes.length - bones;
    const j = { asset: { version: '2.0', generator: 'ToToYo gun maker' }, scene: 0, scenes: [{ nodes: nodes.map((_, i) => i) }], nodes, meshes, skins: [{ joints: nodes.slice(bones).map((_, i) => bones + i), inverseBindMatrices: bind }], materials, ...(images.length && { images, textures }), accessors, bufferViews: views, buffers: [{ byteLength: sum }] };
    let head = new TextEncoder().encode(JSON.stringify(j)); if (head.length % 4) { const p = new Uint8Array(Math.ceil(head.length / 4) * 4).fill(32); p.set(head); head = p; }
    const tail = (4 - sum % 4) % 4, all = new Uint8Array(28 + head.length + sum + tail), d = new DataView(all.buffer);
    d.setUint32(0, 0x46546c67, true); d.setUint32(4, 2, true); d.setUint32(8, all.length, true); d.setUint32(12, head.length, true); d.setUint32(16, 0x4e4f534a, true); all.set(head, 20); d.setUint32(20 + head.length, sum + tail, true); d.setUint32(24 + head.length, 0x004e4942, true);
    let at = 28 + head.length; for (const c of chunks) { all.set(c, at); at += c.length; }
    return all;
  }

  // ---------------------------------------------------------------- flames
  // A picture of the weapon from the side: its alpha says where a flame begins. The first pixel is at the front.
  const FIRE = 512;
  function fire(mesh, corners, cut, amount) {
    const low = [9e9, 9e9], high = [-9e9, -9e9]; for (let q = 0; q < corners.length; q += 4) for (let k = 0; k < 3; k++) for (const a of [1, 2]) { const v = mesh.P[corners[q + k] * 3 + a]; low[a - 1] = Math.min(low[a - 1], v); high[a - 1] = Math.max(high[a - 1], v); }
    const edge = .05, wide = high[1] - low[1] + edge * 2, tall = high[0] - low[0] + edge * 2, h2 = Math.max(16, Math.round(FIRE * tall / wide)), c = canvasOf(FIRE, h2), g = c.getContext('2d', { willReadFrequently: true }), at = i => [(high[1] + edge - mesh.P[i * 3 + 2]) / wide * FIRE, (high[0] + edge - mesh.P[i * 3 + 1]) / tall * h2];
    g.fillStyle = '#fff'; g.beginPath();
    for (let q = 0; q < corners.length; q += 4) { const v = [corners[q], corners[q + 1], corners[q + 2]], y = v.reduce((s, i) => s + mesh.P[i * 3 + 1], 0) / 3, z = v.reduce((s, i) => s + mesh.P[i * 3 + 2], 0) / 3; if (partOf(y, z, cut)) continue;
      // All the same way round, or the left and the right side would cancel each other.
      const [a, b, e] = v.map(at), turn = (b[0] - a[0]) * (e[1] - a[1]) - (b[1] - a[1]) * (e[0] - a[0]) < 0; g.moveTo(...a); g.lineTo(...(turn ? e : b)); g.lineTo(...(turn ? b : e)); g.closePath(); }
    g.fill(); const image = g.getImageData(0, 0, FIRE, h2), d = image.data; let a = new Float32Array(FIRE * h2); for (let i = 0; i < a.length; i++) a[i] = Math.min(1, d[i * 4 + 3] / 128);
    const blur = r => { const b = new Float32Array(a.length); for (let y = 0; y < h2; y++) for (let x = 0, s = 0; x < FIRE + r; x++) { if (x < FIRE) s += a[y * FIRE + x]; if (x > 2 * r) s -= a[y * FIRE + x - 2 * r - 1]; if (x >= r) b[y * FIRE + x - r] = s / (2 * r + 1); } const e = new Float32Array(a.length); for (let x = 0; x < FIRE; x++) for (let y = 0, s = 0; y < h2 + r; y++) { if (y < h2) s += b[y * FIRE + x]; if (y > 2 * r) s -= b[(y - 2 * r - 1) * FIRE + x]; if (y >= r) e[(y - r) * FIRE + x] = s / (2 * r + 1); } a = e; };
    blur(4); blur(4);
    const cell = (x, y) => { const s = Math.sin(x * 127.1 + y * 311.7) * 43758.5453; return s - Math.floor(s); }, noise = (x, y) => { const i = Math.floor(x), j = Math.floor(y), f = curve(x - i), q = curve(y - j); return (cell(i, j) * (1 - f) + cell(i + 1, j) * f) * (1 - q) + (cell(i, j + 1) * (1 - f) + cell(i + 1, j + 1) * f) * q; };
    for (let y = 0; y < h2; y++) for (let x = 0; x < FIRE; x++) { const i = y * FIRE + x, v = a[i], rim = Math.min(1, 4 * v * (1 - v) * 1.25), patch = curve((noise(x / 46 + 3, y / 30) * .75 + noise(x / 17, y / 13 + 9) * .25 - (1 - amount) * .85) * 4); d[i * 4] = d[i * 4 + 1] = d[i * 4 + 2] = 255; d[i * 4 + 3] = Math.round(255 * rim * patch); }
    g.putImageData(image, 0, 0);
    return { canvas: c, box: [wide, tall, (low[0] + high[0]) / 2, (low[1] + high[1]) / 2] };
  }

  // ---------------------------------------------------------------- the picture from the side
  function side(canvas, mesh, corners, cut, kind, flames, color) {
    const w = canvas.width = Math.round((canvas.clientWidth || 340) * Math.min(2, devicePixelRatio || 1)), h2 = canvas.height = Math.round(w * .56), g = canvas.getContext('2d'), k = w / 1.7, x0 = w * .5 + .14 * k, y0 = h2 * .46, X = z => x0 - z * k, Y = y => y0 - y * k, [, reach, back] = KINDS[kind];
    const sky = g.createLinearGradient(0, 0, 0, h2); sky.addColorStop(0, '#1b2450'); sky.addColorStop(1, '#0a0f26'); g.fillStyle = sky; g.fillRect(0, 0, w, h2);
    const order = []; for (let q = 0; q < corners.length; q += 4) order.push(q); order.sort((a, b) => mesh.P[corners[a] * 3] - mesh.P[corners[b] * 3]);
    for (const q of order) {
      const c = [corners[q], corners[q + 1], corners[q + 2]], y = (mesh.P[c[0] * 3 + 1] + mesh.P[c[1] * 3 + 1] + mesh.P[c[2] * 3 + 1]) / 3, z = (mesh.P[c[0] * 3 + 2] + mesh.P[c[1] * 3 + 2] + mesh.P[c[2] * 3 + 2]) / 3, part = partOf(y, z, cut), l = .35 + .3 * Math.max(0, mesh.N[c[0] * 3 + 1]) + .35 * Math.abs(mesh.N[c[0] * 3]), own = mesh.C[c[0] * 3] >= 0 ? [0, 1, 2].map(k => mesh.C[c[0] * 3 + k] * 255) : mesh.materials[mesh.M[corners[q + 3]]].at((mesh.U[c[0] * 2] + mesh.U[c[1] * 2] + mesh.U[c[2] * 2]) / 3, (mesh.U[c[0] * 2 + 1] + mesh.U[c[1] * 2 + 1] + mesh.U[c[2] * 2 + 1]) / 3), tint = part === 1 ? [255, 176, 64] : part === 2 ? [90, 230, 160] : own, rgb = own.slice(0, 3).map((v, k) => 30 + (part ? v * .35 + tint[k] * .65 : v) * 1.1);
      g.fillStyle = g.strokeStyle = `rgb(${rgb.map(v => Math.round(v * l))})`; g.beginPath(); for (const i of c) g.lineTo(X(mesh.P[i * 3 + 2]), Y(mesh.P[i * 3 + 1])); g.closePath(); g.fill(); g.stroke();
    }
    if (flames) { const t = canvasOf(flames.canvas.width, flames.canvas.height), p = t.getContext('2d'); p.drawImage(flames.canvas, 0, 0); p.globalCompositeOperation = 'source-in'; p.fillStyle = color; p.fillRect(0, 0, t.width, t.height); const [W, H, my, mz] = flames.box; g.globalCompositeOperation = 'lighter'; g.drawImage(t, X(mz + W / 2), Y(my + H / 2), W * k, H * k); g.drawImage(t, X(mz + W / 2) + w * .008, Y(my + H / 2) - w * .016, W * k, H * k); g.globalCompositeOperation = 'source-over'; }
    // Where the hands, the end of the barrel and the shoulder of the game are.
    g.font = `600 ${Math.round(w * .024)}px system-ui`; g.textAlign = 'center'; g.setLineDash([w * .008, w * .008]); g.lineWidth = Math.max(1, w * .002);
    for (const [z, y, name] of [[0, 0, 'hand'], ...(kind === 'pistol' ? [] : [[.33, .005, 'other hand'], [-back, .02, 'shoulder']]), [reach, .055, 'end of the barrel']]) { g.strokeStyle = g.fillStyle = '#ffd86a'; g.beginPath(); g.arc(X(z), Y(y), w * .014, 0, 7); g.stroke(); g.beginPath(); g.moveTo(X(z), Y(y) + w * .016); g.lineTo(X(z), h2 - w * .05); g.stroke(); g.fillText(name, Math.max(w * .07, Math.min(w * .9, X(z))), h2 - w * .02); }
    g.setLineDash([]);
  }
  return { KINDS, STEPS, read, guess, turned, lighter, write, fire, side };
})();

// The page. file: a model that came from the zip page.
let gunFile = null;
pages.guns = async () => {
  const [shop, fx, chests] = await Promise.all([api('shop'), api('effects'), api('chests')]), place = h('div'), file = upload('.glb,.zip');
  const open = async f => {
    place.replaceChildren(h('div.card', {}, 'Reading the model …')); await new Promise(r => setTimeout(r, 30));
    const mesh = await GunMaker.read(f.data), form = GunMaker.guess(mesh), look = colorsOf(mesh.materials.find(m => m.colorPicture)?.colorPicture || canvasOf(8, 8));
    const range = (min, max, step, value) => h('input', { type: 'range', min, max, step, value }), name = text(nameFrom(f.name), { maxlength: 24 }), kind = select('ar', Object.entries(GunMaker.KINDS).map(([k, v]) => [k, v[0]])), quality = select('mythic', GRADES.map(g => [g.toLowerCase(), g])), gems = num(0), only = check('Only in lucky boxes, the wheel and the Lucky Draw', true);
    const long = range(.6, 1.4, .01, 1), front = range(-.25, .25, .005, 0), up = range(-.15, .15, .005, 0), mag = check('The magazine comes out to reload', true), m0 = range(-.1, .5, .005, .04), m1 = range(0, .7, .005, .27), my = range(-.25, .1, .005, -.03), eye = check('It has its own sight', false), s0 = range(-.35, .4, .005, -.12), s1 = range(-.2, .6, .005, .18), sy = range(.04, .3, .005, .115);
    const burn = check('Flames around it', true), color = colorField('#2e9bff'), amount = range(.1, 1, .05, .55), effect = select('', [['', 'none'], ...fx.list.filter(e => Fx.read(e.text).spark?.trim()).map(e => [e.id, nameOf(e)])]), dragon = check('Dragon of light around it', false), box2 = select('', [['', 'no box'], ...chests.boxes.map(b => [b.id, b.name])]), weight = num(6, { min: 1, max: 1000 });
    const flat = h('canvas.sideview'), note = h('p.soft'), three = h('div'), b = h('button.main', {}, 'Put it in the game'), see = h('button', {}, 'Look at it in 3D');
    let first = null, done = null, busy = 0;
    const cut = () => ({ magazine: mag.input.checked && [+m0.value, +m1.value, +my.value], sight: eye.input.checked && [+s0.value, +s1.value, +sy.value] });
    // Light enough to draw it while a slider moves. The way it lies does not change which points stay.
    const show = () => { const now = GunMaker.turned(mesh, form, kind.value, { long: +long.value, front: +front.value, up: +up.value }), flames = burn.input.checked ? GunMaker.fire(now, first, cut(), +amount.value) : null; GunMaker.side(flat, now, first, cut(), kind.value, flames, color.value); };
    const change = () => { done = null; three.replaceChildren(); clearTimeout(busy); busy = setTimeout(show, 16); };
    const make = async () => {
      if (done) return done; note.textContent = 'Making it light for phones …';
      const now = GunMaker.turned(mesh, form, kind.value, { long: +long.value, front: +front.value, up: +up.value }), glb = await GunMaker.write(now, steps, cut()), flames = burn.input.checked ? GunMaker.fire(now, steps[0], cut(), +amount.value) : null;
      note.textContent = `${number(mesh.M.length)} triangles became ${steps.map(s => number(s.length / 4)).join(', ')} for near, middle and far. ${(glb.length / 1048576).toFixed(1)} MB.`; return done = { glb, flames };
    };
    const steps = await GunMaker.lighter(GunMaker.turned(mesh, form, 'ar', { long: 1, front: 0, up: 0 }), GunMaker.STEPS, p => { place.firstChild.textContent = `Making it light for phones … ${Math.round(p * 100)}%`; }); first = steps[0];
    const high = GunMaker.turned(mesh, form, 'ar', { long: 1, front: 0, up: 0 }).P; let top = 0; for (let i = 0; i < high.length; i += 3) if (high[i + 2] > -.1 && high[i + 2] < .2) top = Math.max(top, high[i + 1]); eye.input.checked = top > .14;
    const fields = () => ({ name: name.value, quality: quality.value, price: '5000', ...(+gems.value > 0 && { diamonds: gems.value }), pattern: 'scales', dark: look.dark, main: look.main, light: color.value, size: '22', metal: '0.8', fits: kind.value, ...(effect.value && { effect: effect.value }), ...(dragon.input.checked && { dragon: '1' }), ...(only.input.checked && { draw_only: '1' }) });
    for (const i of [kind, long, front, up, mag.input, m0, m1, my, eye.input, s0, s1, sy, burn.input, color, amount]) i.addEventListener('input', change);
    see.onclick = run(async () => { const g = await make(), view = h('canvas'), says = h('p.note'); three.replaceChildren(h('div.stage', {}, h('div.view', {}, view, says))); const live = Show.live(view, t => { says.textContent = t; says.hidden = !t; }); await live.set({ ...Show.useGun(f.name + Date.now(), g.glb), finish: { ...Show.finishFrom(fields()), dragon: dragon.input.checked ? 1 : 0 } }); });
    b.onclick = run(async () => {
      if (!name.value.trim()) throw new Error('Give it a name first');
      const g = await make(), taken = new Set([...shop.list.map(i => i.key.split('/')[1]), ...(await api('entries')).list.map(e => e.fields.id)]); let id = name.value.toLowerCase().replace(/[^a-z0-9]/g, '').slice(0, 20) || 'gun'; const base = id; for (let i = 2; taken.has(id); i++) id = base + i;
      note.textContent = 'Sending it to the server …'; await put(`models/${id}.glb`, new Blob([g.glb])); if (g.flames) await put(`models/${id}-fire.png`, await pngOf(g.flames.canvas));
      await api('entry_save', { file: '', kind: 'finish', entry: id, fields: { ...fields(), model: id, ...(g.flames && { fire: g.flames.box.map(v => v.toFixed(4)).join(' ') }) } });
      if (box2.value) { const b2 = (await api('chests')).boxes.find(x => x.id === box2.value); if (b2.prizes.length >= 12) throw new Error('The gun is ready, but this box has 12 prizes already'); await api('box_save', { ...b2, prizes: [...b2.prizes, { k: 'finish/' + id, n: 0, w: +weight.value }] }); }
      place.replaceChildren(h('div.card', {}, h('h2', {}, name.value + ' is ready'), h('p.soft', {}, 'Press Publish now. Phones download it by themselves, without a new app.'), h('div.foot', {}, h('a.button', { href: '#boxes' }, 'Lucky boxes'), h('button.main', { onclick: run(async () => publish(await api('pending'))) }, 'Publish'))));
    });
    const turn = (t, work) => h('button.small', { type: 'button', onclick: run(async () => { work(); change(); }) }, t);
    place.replaceChildren(h('div.two', {}, h('div.card', {}, flat, h('p.soft', {}, 'Bring the handle to the point "hand". ', h('b', { style: 'color:#ffb040' }, 'Orange'), ' is the magazine, ', h('b', { style: 'color:#5ae6a0' }, 'green'), ' its own sight.'),
      h('div.chips', {}, turn('Front and back', () => { form.front *= -1; }), turn('Upside down', () => { form.up *= -1; }), turn('Lay it on its side', () => { form.y = 3 - form.y - form.z; })), h('div.grid', {}, field('Weapons that get it', kind), field('How long', long), field('To the front', front), field('Up', up)),
      mag, h('div.grid', {}, field('Magazine from', m0), field('to', m1), field('below', my)), eye, h('div.grid', {}, field('Sight from', s0), field('to', s1), field('above', sy)), see, three),
    h('div.card', {}, h('div.grid', {}, field('Name', name), field('Grade', quality), field('Price in diamonds (0: coins)', gems)), only, h('h2', {}, 'Light'), burn, h('div.grid', {}, field('Color of the light', color), field('How much fire', amount), field('Effect with lights', effect)), dragon, h('h2', {}, 'Lucky box'), h('div.grid', {}, field('Put it in this box', box2), field('Chance (weight)', weight)), note, h('div.foot', {}, b)))); show();
  };
  const take = run(async () => { const f = file.input.files[0]; if (!f) return; if (/\.zip$/i.test(f.name)) { const g = (await unzip(f, n => /\.glb$/i.test(n)))[0]; if (!g) throw new Error('There is no GLB model in this zip'); await open(g); } else await open({ name: f.name, data: new Uint8Array(await f.arrayBuffer()) }); });
  file.input.addEventListener('change', async () => { await take(); if (/^Reading|^Making/.test(place.textContent)) place.replaceChildren(); });
  if (gunFile) { const f = gunFile; gunFile = null; setTimeout(run(() => open(f))); }
  return [head('Gun maker'), h('p.soft', {}, 'Choose the 3D model of a gun, as GLB or in a zip. It becomes a weapon skin with its own body, flames and reload. No new app is needed.'), h('div.card', {}, file, h('p.soft', {}, 'Use only models that you made or that are free (CC0).')), place];
};
