'use strict';
// ------------------------------------------------------------------ effects that are code
// The same programs around the code as in the game: render/live_effects.cpp and render/effects.cpp.
// test/effects.mjs checks that they are really the same.
const Fx = (() => {
  const TOOLS = `
uniform float uTime;
uniform float uPower;
uniform vec3 cDark;
uniform vec3 cMain;
uniform vec3 cLight;
const float PI = 3.14159265;
const float TAU = 6.2831853;
float hash(float n) { return fract(sin(mod(n, 6151.0) * 12.9898) * 43758.547); }
float hash2(vec2 p) { return fract(sin(dot(mod(p, 289.0), vec2(12.9898, 78.233))) * 43758.547); }
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash2(i), hash2(i + vec2(1.0, 0.0)), f.x), mix(hash2(i + vec2(0.0, 1.0)), hash2(i + vec2(1.0, 1.0)), f.x), f.y);
}
float cloud(vec2 p) { return noise(p) * 0.53 + noise(p * 2.03 + 7.1) * 0.27 + noise(p * 4.01 + 3.7) * 0.14 + noise(p * 8.05) * 0.06; }
vec2 turn(vec2 p, float a) { float s = sin(a); float c = cos(a); return vec2(p.x * c - p.y * s, p.x * s + p.y * c); }
vec3 rainbow(float x) { return 0.5 + 0.5 * cos(TAU * (x + vec3(0.0, 0.33, 0.67))); }
float line(vec2 p, vec2 a, vec2 b) { vec2 d = b - a; return length(p - a - d * clamp(dot(p - a, d) / max(dot(d, d), 0.0001), 0.0, 1.0)); }
float glowing(float d, float r) { return exp(-max(d, 0.0) * max(d, 0.0) / max(r * r, 0.000001)); }
`;
  const PAINT_HEAD = `#version 300 es
precision highp float;
precision highp int;
in vec2 vPlace;
out vec4 fragColor;
`;
  const PAINT_MAIN = `
void main() {
    vec4 c = paint(vPlace, uTime, uPower);
    // Numbers that are none would stay in the picture for ever.
    c = mix(c, vec4(0.0), vec4(isnan(c)));
    fragColor = clamp(c, 0.0, 1.0);
}
`;
  const PAINT_VERTEX = `#version 300 es
out vec2 vPlace;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vPlace = p * 2.0 - 1.0;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
`;
  const SPARK_HEAD = `#version 300 es
precision highp float;
precision highp int;
uniform mat4 uViewProjection;
uniform mat4 uPlace;
uniform float uPixels;
uniform float uCount;
uniform float uLength;
uniform float uAmount;
uniform int uAround;
out vec4 vColor;
flat out vec3 vForm;
// at: meters from the hand or the feet. shape: 0 ember, 1 snow, 2 ice, 3 petal, 4 star, 5 streak
struct Spark { vec3 at; float size; vec4 color; float turn; float shape; };
`;
  const SPARK_TOOLS = `
#define count uCount
// A place around the gun, the hero or the blade: a goes around it, b from 0 to 1 along it, r is how far away.
vec3 around(float a, float b, float r) {
    if (uAround == 0) return vec3(cos(a) * r, sin(a) * r + 0.02, mix(-0.15, uLength, b));
    if (uAround == 1) return vec3(sin(a) * (0.28 + r), b * 1.85, cos(a) * (0.28 + r));
    return vec3(cos(a) * r, mix(0.16, 1.04, b), sin(a) * r);
}
`;
  const SPARK_MAIN = `
void main() {
    float n = float(gl_VertexID);
    Spark s = Spark(vec3(0.0), 0.03, vec4(cLight, 1.0), 0.0, 0.0);
    spark(n, uTime, uPower, s);
    vec3 at = clamp(s.at, vec3(-6.0), vec3(6.0));
    gl_Position = uViewProjection * uPlace * vec4(at, 1.0);
    float size = clamp(s.size, 0.0, 0.6) * uPixels / max(gl_Position.w, 0.1);
    gl_PointSize = clamp(size, 1.0, 120.0);
    vColor = vec4(clamp(s.color.rgb, 0.0, 4.0), clamp(s.color.a, 0.0, 1.0) * min(size, 1.0) * uAmount);
    vForm = vec3(cos(s.turn), sin(s.turn), clamp(s.shape, 0.0, 5.0));
}
`;
  const SPARK_LOOK = `#version 300 es
precision highp float;
in vec4 vColor;
flat in vec3 vForm;
out vec4 fragColor;
void main() {
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    p = vec2(p.x * vForm.x - p.y * vForm.y, p.x * vForm.y + p.y * vForm.x);
    float r = length(p);
    float glow = max(0.0, 1.0 - r);
    float light;
    vec3 white = vec3(0.0);
    if (vForm.z < 0.5) {
        // Ember: a small white hot grain, its light fades quickly around it.
        light = pow(glow, 3.0) * 0.55 + pow(glow, 9.0) * 0.8;
        white = vec3(pow(glow, 14.0));
    } else if (vForm.z < 1.5) {
        // Snow, a little out of focus and never quite round.
        float a = atan(p.y, p.x);
        float edge = 0.62 + 0.10 * sin(a * 3.0 + vForm.x * 9.0) + 0.06 * sin(a * 7.0 + vForm.y * 5.0);
        light = (1.0 - smoothstep(edge * 0.35, edge, r)) * 0.62 + glow * glow * 0.10;
        white = vec3(light * 0.25);
    } else if (vForm.z < 2.5) {
        // A splinter of ice: mostly clear, one face mirrors the light when it turns.
        float body = abs(p.x) * (2.7 + p.y * 0.9) + abs(p.y + p.x * 0.35) * 1.05;
        float inside = 1.0 - smoothstep(0.70, 0.92, body);
        float glint = pow(abs(vForm.x), 14.0);
        float face = smoothstep(-0.25, 0.25, p.x + p.y * 0.3);
        light = inside * (0.10 + 0.22 * face + glint * face * 1.3) + smoothstep(0.45, 0.80, body) * inside * 0.35;
        white = vec3(inside * glint * face * 0.7);
    } else if (vForm.z < 3.5) {
        // Petal: thin, bent, it turns over in the air.
        float open = 0.30 + 0.70 * abs(vForm.x);
        vec2 q = vec2(p.x * 1.45 / open, p.y);
        float wide = 0.66 * sqrt(max(0.0, 1.0 - q.y * q.y)) * (0.75 + 0.35 * q.y);
        float body = 1.0 - smoothstep(wide - 0.16, wide, abs(q.x));
        body *= 1.0 - (1.0 - smoothstep(0.0, 0.14, length(vec2(q.x * 1.3, q.y - 0.96))));
        float vein = 0.86 + 0.14 * sin(q.x * 26.0 / (1.2 + q.y));
        light = body * vein * (0.34 + 0.24 * p.y + 0.22 * q.x);
        white = vec3(body * 0.10 * open);
    } else if (vForm.z < 4.5) {
        // A bright grain. The eye sees short soft rays around it.
        float rays = exp(-abs(p.x) * 26.0) * pow(max(0.0, 1.0 - abs(p.y)), 3.0) + exp(-abs(p.y) * 26.0) * pow(max(0.0, 1.0 - abs(p.x)), 3.0);
        light = rays * 0.22 + pow(glow, 4.0) * 0.55;
        white = vec3(pow(glow, 16.0) * 1.1);
    } else {
        // A spark that is too fast for the eye: a thin line, hot in front, cooling down behind.
        float along = clamp(p.y * 0.5 + 0.5, 0.0, 1.0);
        float line = exp(-p.x * p.x * (260.0 - 120.0 * along)) * smoothstep(0.0, 0.85, along) * (1.0 - smoothstep(0.90, 1.0, along));
        light = line * 1.15 + exp(-p.x * p.x * 26.0) * smoothstep(0.1, 0.9, along) * (1.0 - smoothstep(0.80, 1.0, along)) * 0.12;
        white = vec3(line * smoothstep(0.45, 0.95, along) * 0.85);
    }
    fragColor = vec4((vColor.rgb * light + white * 0.8) * vColor.a, 1.0);
}
`;

  const light = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16) / 255);
  // The parts of a file effects/NAME.txt.
  function read(text) {
    const e = { name: '', size: 256, count: 60, paint: '', spark: '' }; let part = '';
    for (const raw of text.split('\n')) {
      const l = raw.replace(/\r$/, '');
      if (l.startsWith('---')) part = l.includes('paint') ? 'paint' : l.includes('spark') ? 'spark' : 'none';
      else if (part) { if (part !== 'none') e[part] += l + '\n'; }
      else { const m = /^(name|size|count)=(.*)$/.exec(l.trim()); if (m) e[m[1]] = m[1] === 'name' ? m[2] : +m[2]; }
    }
    e.size = Math.max(64, Math.min(512, e.size || 256)); e.count = Math.max(1, Math.min(160, e.count || 60));
    return e;
  }
  const write = e => `name=${e.name.replace(/[^ -~]/g, '').slice(0, 40)}\nsize=${e.size}\ncount=${e.count}\n${e.paint.trim() ? '--- paint\n' + e.paint.trimEnd() + '\n' : ''}${e.spark.trim() ? '--- spark\n' + e.spark.trimEnd() + '\n' : ''}`;

  function build(gl, vertex, fragment, before, what) {
    const p = gl.createProgram();
    for (const [kind, text] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]]) {
      const s = gl.createShader(kind); gl.shaderSource(s, text); gl.compileShader(s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) {
        // The lines of the admin begin after those of the game.
        const all = (gl.getShaderInfoLog(s) || '').split('\n').map(l => /^ERROR: \d+:(\d+): (.*)$/.exec(l.replace(/\0/g, ''))).filter(Boolean), m = all[0], x = new Error(m ? `${what}, line ${Math.max(1, m[1] - before)}: ${m[2]}` : `${what}: the code does not work`);
        x.line = m ? Math.max(1, m[1] - before) : 1; throw x;
      }
      gl.attachShader(p, s); gl.deleteShader(s);
    }
    gl.linkProgram(p); if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(`${what}: ${gl.getProgramInfoLog(p)}`);
    const at = {}; for (let i = 0; i < gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS); i++) { const u = gl.getActiveUniform(p, i); at[u.name] = gl.getUniformLocation(p, u.name); }
    return { p, at };
  }
  const lines = t => t.split('\n').length - 1;
  // Makes the programs of an effect for one drawing context. Throws what is wrong, with the line.
  function make(gl, text) {
    const e = read(text), out = { ...e, gl, empty: gl.createVertexArray(), paint: null, spark: null };
    if (e.paint.trim()) {
      out.paint = build(gl, PAINT_VERTEX, PAINT_HEAD + TOOLS + e.paint + PAINT_MAIN, lines(PAINT_HEAD + TOOLS), 'Picture');
      const u = gl.getParameter(gl.ACTIVE_TEXTURE); out.texture = gl.createTexture(); gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, out.texture);
      gl.texStorage2D(gl.TEXTURE_2D, Math.floor(Math.log2(e.size)) + 1, gl.RGBA8, e.size, e.size);
      for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.MIRRORED_REPEAT], [gl.TEXTURE_WRAP_T, gl.MIRRORED_REPEAT]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
      out.buffer = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, out.buffer); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, out.texture, 0); gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.activeTexture(u);
    }
    if (e.spark.trim()) out.spark = build(gl, SPARK_HEAD + TOOLS + SPARK_TOOLS + e.spark + SPARK_MAIN, SPARK_LOOK, lines(SPARK_HEAD + TOOLS + SPARK_TOOLS), 'Lights');
    return out;
  }
  function numbers(gl, u, colors, seconds, power) {
    gl.uniform1f(u.uTime, seconds % 1800); gl.uniform1f(u.uPower, Math.max(0, Math.min(1, power)));
    gl.uniform3fv(u.cDark, light(colors.dark)); gl.uniform3fv(u.cMain, light(colors.main)); gl.uniform3fv(u.cLight, light(colors.light));
  }
  // Paints the picture of an effect into its texture, or on the canvas.
  function paint(e, colors, seconds, power, screen) {
    const gl = e.gl; if (!e.paint) return null;
    for (const k of [gl.BLEND, gl.DEPTH_TEST, gl.CULL_FACE, gl.SCISSOR_TEST]) gl.disable(k);
    if (screen) { gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(...screen); } else { gl.bindFramebuffer(gl.FRAMEBUFFER, e.buffer); gl.viewport(0, 0, e.size, e.size); }
    gl.useProgram(e.paint.p); numbers(gl, e.paint.at, colors, seconds, power); gl.bindVertexArray(e.empty); gl.drawArrays(gl.TRIANGLES, 0, 3); gl.bindVertexArray(null); gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    if (!screen) { gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, e.texture); gl.generateMipmap(gl.TEXTURE_2D); }
    return e.texture;
  }
  const ONE = new Float32Array([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]);
  // around: 0 gun, 1 hero, 2 blade
  function sparks(e, colors, seconds, power, view, pixels, around, length) {
    const gl = e.gl; if (!e.spark) return; const u = e.spark.at;
    gl.useProgram(e.spark.p); numbers(gl, u, colors, seconds, power); gl.uniformMatrix4fv(u.uViewProjection, false, view); gl.uniformMatrix4fv(u.uPlace, false, ONE);
    gl.uniform1f(u.uPixels, pixels); gl.uniform1f(u.uCount, e.count); gl.uniform1f(u.uLength, length); gl.uniform1f(u.uAmount, 1); gl.uniform1i(u.uAround, around);
    gl.enable(gl.BLEND); gl.blendFuncSeparate(gl.ONE, gl.ONE, gl.ZERO, gl.ONE); gl.depthMask(false); gl.bindVertexArray(e.empty); gl.drawArrays(gl.POINTS, 0, e.count); gl.bindVertexArray(null); gl.depthMask(true); gl.disable(gl.BLEND);
  }

  // One small context for all flat pictures: the wheel, the boxes and the list of effects.
  let flat = null, sheet = null; const made = new Map();
  function flatPicture(text, colors, seconds, power, size = 256) {
    if (!flat) { sheet = document.createElement('canvas'); sheet.width = sheet.height = 512; flat = sheet.getContext('webgl2', { premultipliedAlpha: false, preserveDrawingBuffer: true }); if (!flat) throw new Error('This browser cannot show effects.'); sheet.addEventListener('webglcontextlost', x => { x.preventDefault(); flat = null; made.clear(); }); }
    if (!made.has(text)) { let e; try { e = make(flat, text); } catch (x) { e = { bad: x }; } if (made.size > 40) made.clear(); made.set(text, e); }
    const e = made.get(text); if (e.bad) throw e.bad; if (!e.paint) return null;
    paint(e, colors, seconds, power, [0, 512 - size, size, size]);
    return sheet; // the picture is in its corner, size x size
  }
  return { read, write, make, paint, sparks, flatPicture, parts: { TOOLS, PAINT_HEAD, PAINT_MAIN, PAINT_VERTEX, SPARK_HEAD, SPARK_TOOLS, SPARK_MAIN, SPARK_LOOK } };
})();
