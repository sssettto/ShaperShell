// Put the installers' addresses here on release day.
const downloads = { mac: null, win: null };
for (const [os, url] of Object.entries(downloads)) {
  if (!url) continue;
  const line = document.querySelector(`[data-download=${os}]`), link = document.createElement('a');
  link.className = 'button';
  link.href = url;
  link.textContent = `Download for ${line.querySelector('h2').textContent}`;
  line.querySelector('.status').replaceWith(link);
}
// The line about what's still to come: about both, then the one that's left, then gone.
const pending = document.querySelector('.pending'), waitingFor = Object.keys(downloads).filter(os => !downloads[os]);
if (!waitingFor.length) pending.remove();
else if (waitingFor.length === 1) {
  const name = document.querySelector(`[data-download=${waitingFor[0]}] h2`).textContent;
  pending.firstChild.data = `When the ${name} version is ready, it’ll be here and on `;
}

// The landscape. Everything is drawn once, then moved by the browser's compositor, so nothing is
// redrawn while it drifts. The front hill is made the way you'd draw a shape in a volume shaper:
// points on a grid of beats, joined by curves. Around it is a spectrogram, as in spectralHaze: each beat
// falls through the ridge and bends as it sinks, notes hang above, and hits kick up dust.
const BEATS = 16;
const front = [   // each point: the beat it's on, its height, and the bend of the curve leading to it
  [0, .14], [2, .80], [4, .30], [5, .52, .5], [7, .20],
  [9, 1], [11, .36], [12, .54, .55], [14, .12], [15, .60, .5], [16, .14],
].map(([beat, ...rest]) => [beat / BEATS, ...rest]);
// Without a bend, a curve eases out of one point and into the next, which is what makes a hill.
const notes = [   // each held note: first beat, last beat, height above the ground in hills, strength
  [0, 3, 1.04, .8], [0, 4, 1.21, .5], [1, 4, 1.38, .35], [2, 4, 1.62, .25],
  [4, 8, .93, .9], [4, 8, 1.12, .65], [4, 7, 1.29, .75], [4, 8, 1.47, .4], [5, 8, 1.71, .3], [4, 8, 1.90, .2],
  [8, 11, 1.12, .55], [8, 12, 1.24, .8], [9, 12, 1.42, .4], [8, 12, 1.58, .3],
  [12, 16, .86, .6], [12, 15, 1.04, .9], [12, 16, 1.17, .5], [13, 16, 1.33, .45], [12, 16, 1.54, .3], [14, 16, 1.80, .2],
];
const tune = [[1, 1.21], [4, .93], [6, 1.29], [8, 1.12], [10, 1.24], [12.5, 1.04], [15, 1.17]];   // beat, height
const hits = [3, 7, 11, 15];   // beats that kick up dust
const force = beat => [1, .4, .75, .55][beat % 4];   // so the beats have a rhythm, not just a spacing
const sky = document.getElementById('sky'), ground = document.querySelector('.ground');
const still = matchMedia('(prefers-reduced-motion: reduce)');
const TAU = Math.PI * 2;
const chance = n => { const v = Math.sin(n * 127.1 + 11.7) * 43758.5453; return v - Math.floor(v); };   // the same every visit

function frontHeight(u) {
  const i = Math.max(1, front.findIndex(p => p[0] >= u)), [x0, y0] = front[i - 1], [x1, y1, bend] = front[i];
  const t = (u - x0) / (x1 - x0);
  return y0 + (y1 - y0) * (bend ? t ** bend : (1 - Math.cos(Math.PI * t)) / 2);
}
function backHeight(u) {
  return .5 + .27 * Math.sin(TAU * u + 1) + .15 * Math.sin(TAU * 2 * u + 4) + .07 * Math.sin(TAU * 5 * u);
}

function layer(width, height, draw, most = 2) {
  const canvas = document.createElement('canvas'), scale = Math.min(devicePixelRatio || 1, most);
  canvas.width = width * scale; canvas.height = height * scale;
  canvas.style.width = width + 'px'; canvas.style.height = height + 'px';
  const ctx = canvas.getContext('2d');
  ctx.scale(scale, scale);
  draw(ctx);
  return canvas;
}
function move(canvas, from, to, secs, direction = 'normal') {
  if (still.matches) { canvas.style.transform = from; return; }
  canvas.animate([{ transform: from }, { transform: to }], {
    duration: secs * 1000, iterations: Infinity, direction, easing: direction === 'normal' ? 'linear' : 'ease-in-out',
  }).startTime = 0;   // keeps its place when the window is resized
}
function outline(ctx, width, period, height, y) {
  ctx.beginPath();
  for (let x = 0; x <= width; x++) ctx.lineTo(x, y(height((x % period) / period)));
}
function fill(ctx, width, tall, top, colours) {
  ctx.lineTo(width, tall); ctx.lineTo(0, tall); ctx.closePath();
  const g = ctx.createLinearGradient(0, top, 0, tall);
  colours.forEach((c, i) => g.addColorStop(i / (colours.length - 1), c));
  ctx.fillStyle = g; ctx.fill();
}

// The light. Each piece is drawn sharp, then laid over itself blurred, so it blooms into the fog.
// The blur is only a trip through a small canvas, which works in every browser.
function glow(ctx, width, height, draw) {
  const sharp = layer(width, height, draw);
  const small = n => { const c = document.createElement('canvas'); c.width = Math.ceil(width / n); c.height = Math.ceil(height / n); return c; };
  const half = small(3), tiny = small(9);
  half.getContext('2d').drawImage(sharp, 0, 0, half.width, half.height);
  tiny.getContext('2d').drawImage(half, 0, 0, tiny.width, tiny.height);
  ctx.drawImage(sharp, 0, 0, width, height);
  ctx.drawImage(half, 0, 0, width, height);
  ctx.globalAlpha = .8; ctx.drawImage(tiny, 0, 0, width, height); ctx.globalAlpha = 1;
}
function fade(ctx, x0, y0, x1, y1, stops) {
  const g = ctx.createLinearGradient(x0, y0, x1, y1);
  for (const [at, a] of stops) g.addColorStop(at, `rgba(255,255,255,${a})`);
  return g;
}
function note(ctx, from, to, y, strength) {   // starts sharply on its beat, then dies away
  ctx.fillStyle = fade(ctx, from, 0, to, 0, [[0, strength], [.55, strength * .7], [1, strength * .1]]);
  if (strength > .3 && strength < .5) for (let x = from; x < to; x += 7) ctx.fillRect(x, y, 4.5, 1);
  else ctx.fillRect(from, y, to - from, strength > .7 ? 1.6 : 1);
}
function melody(ctx, points) {   // run flat, then step at 45° into the next note
  ctx.strokeStyle = '#ffffff80'; ctx.lineWidth = 1; ctx.beginPath();
  points.forEach(([x, y], i) => {
    if (!i) return ctx.moveTo(x, y);
    const [px, py] = points[i - 1];
    ctx.lineTo(Math.max(px, x - Math.abs(y - py)), py); ctx.lineTo(x, y);
  });
  ctx.stroke();
  points.forEach(([x, y], i) => glint(ctx, x, y, i % 3 ? 5 : 9));
}
function glint(ctx, x, y, size) {
  const g = ctx.createRadialGradient(x, y, 0, x, y, size);
  g.addColorStop(0, '#ffffffe6'); g.addColorStop(.3, '#ffffff66'); g.addColorStop(1, '#fff0');
  ctx.fillStyle = g; ctx.fillRect(x - size, y - size, size * 2, size * 2);
  const reach = size * 2.2;
  ctx.fillStyle = fade(ctx, x - reach, 0, x + reach, 0, [[0, 0], [.5, 1], [1, 0]]); ctx.fillRect(x - reach, y - .6, reach * 2, 1.2);
  ctx.fillStyle = fade(ctx, 0, y - reach, 0, y + reach, [[0, 0], [.5, 1], [1, 0]]); ctx.fillRect(x - .6, y - reach, 1.2, reach * 2);
}
function beam(ctx, x, foot, hills, force) {   // a beat, coming down to the ridge
  const top = foot - hills * 1.15;
  ctx.fillStyle = fade(ctx, 0, top, 0, foot, [[0, 0], [.6, .16 * force], [1, .55 * force]]); ctx.fillRect(x - .5, top, 1, foot - top);
  ctx.fillStyle = fade(ctx, 0, foot - hills * .4, 0, foot, [[0, 0], [.7, .5 * force], [1, .3 * force]]); ctx.fillRect(x - 2.5, foot - hills * .4, 5, hills * .4);
}
function sink(ctx, x, foot, hills, force) {   // and carrying on below it, bending as its pitch falls
  const length = hills * 1.9, bend = d => x + hills * .3 * d ** 2.4;
  for (let i = 0; i < 60; i++) {
    const a = i / 60, b = (i + 1) / 60;
    for (const [w, strength] of [[7, .07], [3.5, .1], [1.2, .15]]) {
      ctx.strokeStyle = `rgba(226,236,222,${strength * force * (1 - a) ** 1.3})`; ctx.lineWidth = w;
      ctx.beginPath(); ctx.moveTo(bend(a), foot + a * length); ctx.lineTo(bend(b), foot + b * length); ctx.stroke();
    }
  }
}
function dust(ctx, x, foot, hills, seed) {
  for (let i = 0; i < 260; i++) {
    const r = n => chance(seed * 997 + i * 5 + n), up = r(1) - .35, spread = hills * (.05 + .3 * r(2) * r(3));
    const size = .7 + 1.1 * r(4);
    ctx.fillStyle = `rgba(255,255,255,${(.25 + .65 * r(0)) * (1 - Math.abs(up))})`;
    ctx.fillRect(x + spread * Math.cos(TAU * r(3)) + hills * .12 * up, foot - hills * 1.15 * up, size, size);
  }
}
function smear(ctx, x, y, length, strength) {
  ctx.save(); ctx.translate(x, y); ctx.scale(length, 34);
  const g = ctx.createRadialGradient(0, 0, 0, 0, 0, 1);
  g.addColorStop(0, `rgba(190,208,182,${strength})`); g.addColorStop(1, 'rgba(190,208,182,0)');
  ctx.fillStyle = g; ctx.fillRect(-1, -1, 2, 2); ctx.restore();
}
// Only on what's already drawn, so it sits in the hill and not the sky. It thins out below `from`, to meet the ground.
function grain(ctx, width, height, amount, from) {
  const n = 256, speck = document.createElement('canvas'); speck.width = speck.height = n;
  const c = speck.getContext('2d'), image = c.createImageData(n, n);
  for (let i = 0; i < n * n; i++) { const v = chance(i) * 255; image.data.set([v, v, v, 46], i * 4); }
  c.putImageData(image, 0, 0);
  ctx.save(); ctx.globalCompositeOperation = 'source-atop'; ctx.fillStyle = ctx.createPattern(speck, 'repeat');
  for (let y = 0; y < height; y += 6) {
    ctx.globalAlpha = amount * Math.min(1, (height - y) / (height - from)); ctx.fillRect(0, y, width, 6);
  }
  ctx.restore();
}

// Soft cloud: smoothed random noise at a few sizes, kept small and stretched, which blurs it for free.
function mist(width, height, seed) {
  const w = 160, h = 90, small = document.createElement('canvas');
  small.width = w; small.height = h;
  const ctx = small.getContext('2d'), image = ctx.createImageData(w, h);
  const random = (x, y) => { const n = Math.sin(x * 127.1 + y * 311.7 + seed * 74.7) * 43758.5453; return n - Math.floor(n); };
  const ease = t => t * t * (3 - 2 * t);
  for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) {
    let n = 0;
    for (let size = 40, amount = .54; size >= 5; size /= 2, amount /= 2) {
      const x = i / size, y = j / size * 1.7, x0 = Math.floor(x), y0 = Math.floor(y), u = ease(x - x0), v = ease(y - y0);
      n += amount * ((random(x0, y0) * (1 - u) + random(x0 + 1, y0) * u) * (1 - v) + (random(x0, y0 + 1) * (1 - u) + random(x0 + 1, y0 + 1) * u) * v);
    }
    const edge = Math.sin(Math.PI * i / w) * Math.sin(Math.PI * j / h);   // fades out before the canvas ends
    image.data.set([255, 255, 255, 255 * ease(Math.min(1, Math.max(0, (n - .34) / .4))) * Math.sqrt(edge)], (j * w + i) * 4);
  }
  ctx.putImageData(image, 0, 0);
  small.style.width = width + 'px'; small.style.height = height + 'px';
  return small;
}

let builtFor = 0;
function build() {
  const W = builtFor = document.documentElement.clientWidth, H = Math.max(innerHeight, 600);
  const hills = Math.min(250, Math.max(150, innerHeight * .25));   // the same as --hills in style.css
  const tall = Math.round(hills * 2.5), period = Math.round(Math.max(1150, W * 1.25)), far = Math.round(period * 1.3);

  const cloudA = mist(W * 1.5, H * .8, 1), cloudB = mist(W * 1.3, H * .55, 5);
  cloudB.style.opacity = .8;
  move(cloudA, 'translate3d(-32%,-22%,0)', 'translate3d(-4%,-30%,0)', 70, 'alternate');
  move(cloudB, 'translate3d(-2%,-12%,0)', 'translate3d(-22%,-4%,0)', 52, 'alternate');

  const back = layer(W + far, tall, ctx => {
    outline(ctx, W + far, far, backHeight, v => tall - hills * (.5 + .72 * v));
    ctx.strokeStyle = '#ffffff38'; ctx.lineWidth = 2; ctx.stroke();
    fill(ctx, W + far, tall, tall - hills * 1.2, ['#8fa08a', '#82967c', '#93a48f']);   // paler again below, where mist lies between the hills
    grain(ctx, W + far, tall, .4, tall - hills * .5);
  });
  move(back, 'translate3d(0,0,0)', `translate3d(${-far}px,0,0)`, 420);

  const width = W + period, beat = period / BEATS, y = v => tall - hills * (.2 + .74 * v);
  const ridge = x => y(frontHeight((x % period) / period));
  const repeat = draw => { for (let start = -period; start <= width; start += period) draw(start); };
  const near = layer(width, tall, ctx => {
    glow(ctx, width, tall, c => repeat(start => {
      for (const [from, to, h, a] of notes) note(c, start + from * beat, start + to * beat, tall - hills * h, a);
      melody(c, tune.map(([b, h]) => [start + b * beat, tall - hills * h]));
    }));
    glow(ctx, width, tall, c => repeat(start => {
      for (let b = 0; b < BEATS; b++) beam(c, start + b * beat, ridge(start + period + b * beat), hills, force(b));
    }));

    outline(ctx, width, period, frontHeight, y);
    ctx.strokeStyle = '#ffffff6b'; ctx.lineWidth = 2; ctx.stroke();
    fill(ctx, width, tall, tall - hills * .95, ['#486a35', '#3b5a2a', '#24381a']);
    grain(ctx, width, tall, .7, tall - hills * .6);

    glow(ctx, width, tall, c => repeat(start => {
      for (let b = 0; b < BEATS; b++) sink(c, start + b * beat, ridge(start + period + b * beat), hills, force(b));
      for (const b of hits) dust(c, start + b * beat, ridge(start + period + b * beat), hills, b);
      for (const [u, v] of front.slice(0, -1)) glint(c, start + u * period, y(v), 7 + 5 * v);
    }));
  });
  move(near, 'translate3d(0,0,0)', `translate3d(${-period}px,0,0)`, 200);

  // what the hills stand on: the same beats, still sinking, and low notes lying in the dark
  const deep = Math.min(ground.offsetHeight, 1500), under = layer(width, deep, ctx => {
    glow(ctx, width, Math.min(deep, hills * 2), c => repeat(start => {
      for (let b = 0; b < BEATS; b++) sink(c, start + b * beat, ridge(start + period + b * beat) - tall, hills, force(b));
    }));
    repeat(start => {
      for (let b = 0; b < BEATS; b++) {
        const x = start + b * beat;
        for (let i = 0; i < 6; i++) {   // the last of the dust, thinning on the way down
          const d = chance(b * 31 + i) ** 1.7 * deep;
          ctx.fillStyle = `rgba(233,238,233,${.34 * (1 - d / deep)})`;
          ctx.fillRect(x + beat * chance(b * 17 + i * 5), d, 1.5, 1.5);
        }
      }
      for (let i = 0; i < 5; i++) smear(ctx, start + period * (i * .37 % 1), hills * (.35 + .42 * i), period * (.16 + .1 * chance(i + 40)), .11 - .015 * i);
    });
  }, 1);
  move(under, 'translate3d(0,0,0)', `translate3d(${-period}px,0,0)`, 200);
  ground.querySelector('canvas')?.remove();
  ground.prepend(under);

  sky.querySelectorAll('canvas').forEach(c => c.remove());
  sky.append(cloudA, back, cloudB, near);
}
let waiting;
addEventListener('resize', () => {   // phones change height while scrolling; that needs no rebuild
  if (document.documentElement.clientWidth === builtFor && matchMedia('(pointer: coarse)').matches) return;
  clearTimeout(waiting); waiting = setTimeout(build, 150);
});
still.addEventListener('change', build);
build();
