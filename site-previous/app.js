{
// Put the installers' addresses here on release day.
const downloads = { mac: null, win: null };
for (const [os, url] of Object.entries(downloads)) {
  if (!url) continue;
  const line = document.querySelector(`[data-download=${os}]`), name = line.querySelector('b');
  const link = document.createElement('a');
  link.href = url;
  link.textContent = `Download for ${name.textContent}`;
  name.replaceChildren(link);
  line.querySelector('span').remove();
}

// The hills are each drawn once, then slid sideways by the browser's compositor, so nothing is
// redrawn while they move. Each one repeats after `period`, which makes the loop seamless.
const hills = [   // period and height as parts of the window, seconds per loop, colour, opacity, wave
  { period: 1.5, height: .54, secs: 260, color: '176,192,180', alpha: .50, wave: [1, .35, .12], turn: 0 },
  { period: 1.2, height: .38, secs: 170, color: '157,176,174', alpha: .50, wave: [1, -.3, .2], turn: 2 },
  { period: 1.7, height: .24, secs: 190, color: '132,154,139', alpha: .55, wave: [1, .4, -.15], turn: 4 },
];
const fog = document.getElementById('fog');
const still = matchMedia('(prefers-reduced-motion: reduce)');
let builtFor = 0;

function build() {
  const W = innerWidth, H = innerHeight, scale = Math.min(devicePixelRatio || 1, 2);
  builtFor = W;
  fog.replaceChildren(...hills.map(h => {
    const period = Math.round(Math.max(W, 700) * h.period), tall = Math.round(H * h.height), width = W + period;
    const canvas = document.createElement('canvas'), ctx = canvas.getContext('2d');
    canvas.width = width * scale; canvas.height = tall * scale;
    canvas.style.width = width + 'px'; canvas.style.height = tall + 'px';
    ctx.scale(scale, scale);
    const sum = h.wave.reduce((a, b) => a + Math.abs(b), 0);
    ctx.beginPath(); ctx.moveTo(0, tall);
    for (let x = 0; x <= width; x += 2) {
      const p = x / period * 2 * Math.PI;
      const v = h.wave.reduce((a, amount, i) => a + amount * Math.sin(p * (i + 1) + h.turn * (i + 1)), 0) / sum;
      ctx.lineTo(x, tall * (.45 - .42 * v));
    }
    ctx.lineTo(width, tall); ctx.closePath();
    const fill = ctx.createLinearGradient(0, 0, 0, tall);
    fill.addColorStop(0, `rgba(${h.color},${h.alpha})`); fill.addColorStop(1, `rgba(${h.color},.08)`);
    ctx.fillStyle = fill; ctx.fill();
    if (!still.matches) {
      const slide = canvas.animate([{ transform: 'translate3d(0,0,0)' }, { transform: `translate3d(${-period}px,0,0)` }],
        { duration: h.secs * 1000, iterations: Infinity });
      slide.startTime = 0;   // keeps its place when the window is resized
    }
    return canvas;
  }));
}
let waiting;
addEventListener('resize', () => {   // phones change height while scrolling; that needs no rebuild
  if (innerWidth === builtFor) return;
  clearTimeout(waiting); waiting = setTimeout(build, 150);
});
still.addEventListener('change', build);
build();
}
