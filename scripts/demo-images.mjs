// Draws the demo articles' pictures (screenshots/demo/img/*.jpg) as grayscale
// vector illustrations. Needs sharp: run it from a folder where sharp is
// installed, or pass that node_modules folder:
//   node scripts/demo-images.mjs ../pocketbook-rss-reader-site/node_modules
import { createRequire } from 'node:module';
import { mkdirSync } from 'node:fs';
import { join, dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const require = createRequire(join(resolve(process.argv[2] ?? join(here, '..', 'node_modules')), 'x.js'));
const sharp = require('sharp');
const out = join(here, '..', 'screenshots', 'demo', 'img');
mkdirSync(out, { recursive: true });

const W = 800, H = 500;
const svg = (body, bg = '#e9e9e9') =>
  `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}"><rect width="${W}" height="${H}" fill="${bg}"/>${body}</svg>`;
const range = (n) => [...Array(n).keys()];
// A repeatable "random" so the pictures stay the same on every run.
let seed = 7;
const rnd = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);

const pics = {
  // An e-reader on a windowsill in the sun.
  'reader-sun': svg(`
    <rect x="0" y="0" width="800" height="330" fill="#d4d4d4"/>
    <rect x="70" y="40" width="660" height="290" fill="#f7f7f7" stroke="#555" stroke-width="10"/>
    <line x1="400" y1="40" x2="400" y2="330" stroke="#555" stroke-width="10"/>
    <line x1="70" y1="185" x2="730" y2="185" stroke="#555" stroke-width="8"/>
    <circle cx="590" cy="115" r="42" fill="#fff" stroke="#888" stroke-width="4"/>
    ${range(12).map((i) => { const a = (i * Math.PI) / 6; return `<line x1="${590 + 55 * Math.cos(a)}" y1="${115 + 55 * Math.sin(a)}" x2="${590 + 72 * Math.cos(a)}" y2="${115 + 72 * Math.sin(a)}" stroke="#999" stroke-width="5" stroke-linecap="round"/>`; }).join('')}
    <rect x="0" y="330" width="800" height="40" fill="#8a8a8a"/>
    <rect x="0" y="370" width="800" height="130" fill="#bdbdbd"/>
    <g transform="rotate(-8 330 300)">
      <rect x="250" y="160" width="170" height="245" rx="16" fill="#2a2a2a"/>
      <rect x="250" y="160" width="170" height="20" rx="8" fill="#555"/>
      ${range(8).map((i) => `<rect x="${256 + i * 20}" y="164" width="16" height="12" fill="#777"/>`).join('')}
      <rect x="265" y="190" width="140" height="185" fill="#f2f2f2"/>
      ${range(11).map((i) => `<rect x="278" y="${204 + i * 15}" width="${i % 4 === 3 ? 70 : 114}" height="5" fill="#666"/>`).join('')}
    </g>`),
  // A crossroads with traffic lights, from above.
  crossroads: svg(`
    <rect width="800" height="500" fill="#cfcfcf"/>
    <rect x="320" y="0" width="160" height="500" fill="#5c5c5c"/>
    <rect x="0" y="170" width="800" height="160" fill="#5c5c5c"/>
    ${range(10).map((i) => `<rect x="${i * 80 + 10}" y="246" width="40" height="8" fill="#e5e5e5"/>`).filter((_, i) => i < 4 || i > 5).join('')}
    ${range(7).map((i) => `<rect x="396" y="${i * 75}" width="8" height="40" fill="#e5e5e5"/>`).filter((_, i) => i < 2 || i > 4).join('')}
    ${range(8).map((i) => `<rect x="${330 + i * 19}" y="135" width="12" height="30" fill="#f4f4f4"/>`).join('')}
    ${range(8).map((i) => `<rect x="${330 + i * 19}" y="335" width="12" height="30" fill="#f4f4f4"/>`).join('')}
    ${[[285, 110], [490, 360]].map(([x, y]) => `<rect x="${x}" y="${y}" width="26" height="70" rx="6" fill="#1c1c1c"/><circle cx="${x + 13}" cy="${y + 14}" r="8" fill="#fff"/><circle cx="${x + 13}" cy="${y + 35}" r="8" fill="#666"/><circle cx="${x + 13}" cy="${y + 56}" r="8" fill="#666"/>`).join('')}
    <rect x="120" y="190" width="90" height="48" rx="10" fill="#efefef"/><rect x="140" y="198" width="50" height="32" rx="4" fill="#9a9a9a"/>
    <rect x="600" y="262" width="90" height="48" rx="10" fill="#2e2e2e"/><rect x="620" y="270" width="50" height="32" rx="4" fill="#777"/>
    <rect x="410" y="30" width="48" height="90" rx="10" fill="#a8a8a8"/><rect x="418" y="50" width="32" height="50" rx="4" fill="#d8d8d8"/>
    ${range(6).map((i) => `<circle cx="${60 + i * 40}" cy="80" r="22" fill="#9e9e9e"/>`).join('')}
    ${range(5).map((i) => `<circle cx="${560 + i * 45}" cy="420" r="24" fill="#9e9e9e"/>`).join('')}`),
  // Battery cells and recovered metal plates.
  battery: svg(`
    <rect x="0" y="380" width="800" height="120" fill="#c2c2c2"/>
    ${range(5).map((i) => { const x = 80 + i * 75; return `<rect x="${x}" y="150" width="55" height="230" rx="10" fill="${i % 2 ? '#3a3a3a' : '#575757'}"/><rect x="${x + 17}" y="136" width="21" height="16" rx="3" fill="#9a9a9a"/><rect x="${x}" y="190" width="55" height="26" fill="#f0f0f0"/><text x="${x + 27}" y="209" font-family="sans-serif" font-size="18" font-weight="700" text-anchor="middle" fill="#333">+</text>`; }).join('')}
    <path d="M500 380 L520 230 L740 230 L760 380 Z" fill="#a9a9a9" stroke="#555" stroke-width="5"/>
    <path d="M512 290 L748 290 L760 380 L500 380 Z" fill="#d7d7d7"/>
    ${range(14).map(() => `<circle cx="${525 + rnd() * 210}" cy="${300 + rnd() * 70}" r="${3 + rnd() * 5}" fill="#fff" opacity="0.9"/>`).join('')}
    ${range(3).map((i) => `<rect x="${560 + i * 55}" y="190" width="14" height="150" fill="#6e6e6e"/>`).join('')}
    <path d="M540 190 L720 190" stroke="#444" stroke-width="6"/>`),
  // Runners in the rain on a harbour road.
  runners: svg(`
    <rect width="800" height="270" fill="#bdbdbd"/>
    <rect x="0" y="230" width="800" height="40" fill="#8f8f8f"/>
    ${range(6).map((i) => `<rect x="${40 + i * 130}" y="${150 - (i % 3) * 25}" width="${70 + (i % 2) * 30}" height="${80 + (i % 3) * 25}" fill="#a4a4a4"/>`).join('')}
    <rect x="0" y="270" width="800" height="230" fill="#6d6d6d"/>
    ${range(9).map((i) => `<rect x="${i * 95}" y="380" width="55" height="8" fill="#d0d0d0"/>`).join('')}
    ${[[200, 1], [330, 0.85], [450, 0.7]].map(([x, s]) => `<g transform="translate(${x} ${470 - 200 * s}) scale(${s})" fill="#1e1e1e" stroke="#1e1e1e" stroke-linecap="round">
      <circle cx="40" cy="20" r="17"/>
      <line x1="40" y1="40" x2="30" y2="110" stroke-width="22"/>
      <line x1="34" y1="58" x2="78" y2="88" stroke-width="10"/><line x1="34" y1="58" x2="0" y2="92" stroke-width="10"/>
      <line x1="30" y1="108" x2="70" y2="150" stroke-width="13"/><line x1="70" y1="150" x2="62" y2="198" stroke-width="12"/>
      <line x1="30" y1="108" x2="6" y2="160" stroke-width="13"/><line x1="6" y1="160" x2="-30" y2="178" stroke-width="12"/>
      <rect x="18" y="62" width="30" height="22" fill="#eee" stroke="none"/></g>`).join('')}
    ${range(90).map(() => { const x = rnd() * 820, y = rnd() * 500; return `<line x1="${x}" y1="${y}" x2="${x - 8}" y2="${y + 26}" stroke="#f4f4f4" stroke-width="2" opacity="0.75"/>`; }).join('')}`, '#bdbdbd'),
  // A football pitch with a goal and a ball.
  pitch: svg(`
    <rect width="800" height="160" fill="#d9d9d9"/>
    ${range(14).map((i) => `<path d="M${i * 60} 160 q30 -${40 + (i % 3) * 18} 60 0" fill="#a7a7a7"/>`).join('')}
    <rect x="0" y="160" width="800" height="340" fill="#8c8c8c"/>
    ${range(8).map((i) => `<rect x="0" y="${160 + i * 42}" width="800" height="21" fill="#979797"/>`).join('')}
    <path d="M60 480 L250 200 L550 200 L740 480" fill="none" stroke="#f2f2f2" stroke-width="5"/>
    <path d="M230 230 L570 230 M260 200 L230 230 M540 200 L570 230" stroke="#f2f2f2" stroke-width="5" fill="none"/>
    <rect x="300" y="125" width="200" height="75" fill="none" stroke="#fff" stroke-width="8"/>
    ${range(9).map((i) => `<line x1="${310 + i * 22}" y1="128" x2="${310 + i * 22}" y2="198" stroke="#e8e8e8" stroke-width="2"/>`).join('')}
    ${range(3).map((i) => `<line x1="303" y1="${145 + i * 18}" x2="497" y2="${145 + i * 18}" stroke="#e8e8e8" stroke-width="2"/>`).join('')}
    <circle cx="420" cy="400" r="34" fill="#fafafa" stroke="#222" stroke-width="3"/>
    <path d="M420 382 l15 11 -6 18 -18 0 -6 -18 z" fill="#222"/>
    <path d="M420 382 L420 366 M435 393 L452 387 M429 411 L440 426 M411 411 L400 426 M405 393 L388 387" stroke="#222" stroke-width="3"/>`),
  // A basketball hoop and a ball in the air.
  hoop: svg(`
    <rect width="800" height="500" fill="#cfcfcf"/>
    ${range(9).map((i) => `<rect x="0" y="${380 + i * 14}" width="800" height="7" fill="#b9b9b9"/>`).join('')}
    <rect x="0" y="372" width="800" height="8" fill="#8d8d8d"/>
    <rect x="560" y="60" width="16" height="312" fill="#444"/>
    <rect x="420" y="70" width="150" height="100" fill="#f7f7f7" stroke="#333" stroke-width="6"/>
    <rect x="465" y="110" width="60" height="45" fill="none" stroke="#333" stroke-width="4"/>
    <ellipse cx="495" cy="170" rx="44" ry="9" fill="none" stroke="#1d1d1d" stroke-width="6"/>
    ${range(7).map((i) => `<line x1="${453 + i * 14}" y1="172" x2="${465 + i * 10}" y2="240" stroke="#555" stroke-width="2"/>`).join('')}
    <path d="M464 205 Q495 215 526 205 M468 225 Q495 233 522 225" stroke="#555" stroke-width="2" fill="none"/>
    <circle cx="300" cy="130" r="40" fill="#5a5a5a"/>
    <path d="M260 130 H340 M300 90 V170 M272 102 Q300 130 272 158 M328 102 Q300 130 328 158" stroke="#1d1d1d" stroke-width="4" fill="none"/>
    <path d="M150 330 Q200 160 262 145" stroke="#9a9a9a" stroke-width="4" stroke-dasharray="10 12" fill="none"/>
    <circle cx="170" cy="345" r="45" fill="none" stroke="#2a2a2a" stroke-width="10"/>
    <circle cx="170" cy="345" r="6" fill="#2a2a2a"/>`),
  // A comet over dark hills.
  comet: svg(`
    ${range(70).map(() => `<circle cx="${rnd() * 800}" cy="${rnd() * 330}" r="${0.8 + rnd() * 1.8}" fill="#fff" opacity="${0.5 + rnd() * 0.5}"/>`).join('')}
    <defs><linearGradient id="tail" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#fff" stop-opacity="0.85"/></linearGradient></defs>
    <path d="M200 40 Q420 120 560 190 L548 206 Q400 150 190 52 Z" fill="url(#tail)"/>
    <path d="M260 40 Q440 130 562 196" stroke="#ddd" stroke-width="2" fill="none" opacity="0.6"/>
    <circle cx="560" cy="198" r="11" fill="#fff"/>
    <path d="M0 360 Q120 300 240 345 T480 330 T800 320 V500 H0 Z" fill="#3b3b3b"/>
    <path d="M0 410 Q160 370 330 405 T800 395 V500 H0 Z" fill="#1f1f1f"/>
    <g fill="#111"><rect x="600" y="360" width="60" height="45"/><path d="M590 362 L630 330 L670 362 Z"/><rect x="618" y="378" width="12" height="12" fill="#aaa"/></g>`, '#2c2c2c'),
  // A backyard telescope.
  telescope: svg(`
    ${range(40).map(() => `<circle cx="${rnd() * 800}" cy="${rnd() * 300}" r="${1 + rnd() * 1.5}" fill="#fff" opacity="0.8"/>`).join('')}
    <path d="M0 420 H800 V500 H0 Z" fill="#555"/>
    <g transform="rotate(-32 400 300)"><rect x="250" y="260" width="320" height="64" rx="8" fill="#efefef"/><rect x="560" y="250" width="40" height="84" rx="6" fill="#bbb"/><rect x="300" y="250" width="22" height="84" fill="#888"/></g>
    <circle cx="400" cy="300" r="14" fill="#666"/>
    <path d="M400 300 L330 420 M400 300 L470 420 M400 300 L400 425" stroke="#c9c9c9" stroke-width="9" stroke-linecap="round"/>
    <path d="M140 420 V330 M140 360 L110 335 M140 345 L170 325" stroke="#2d2d2d" stroke-width="9" stroke-linecap="round"/>`, '#3a3a3a'),
  // A drawing of the comet's path past the planets.
  orbit: svg(`
    <circle cx="400" cy="250" r="26" fill="#333"/>
    ${[70, 120, 175].map((r) => `<circle cx="400" cy="250" r="${r}" fill="none" stroke="#999" stroke-width="2"/>`).join('')}
    <circle cx="470" cy="250" r="7" fill="#555"/><circle cx="330" cy="160" r="9" fill="#555"/><circle cx="520" cy="380" r="10" fill="#555"/>
    <path d="M-20 40 Q380 140 430 245 Q470 340 820 470" fill="none" stroke="#1a1a1a" stroke-width="4" stroke-dasharray="14 10"/>
    <circle cx="170" cy="100" r="9" fill="#1a1a1a"/><path d="M170 100 L110 86" stroke="#1a1a1a" stroke-width="4"/>
    <path d="M430 245 l14 -18 M430 245 l20 6" stroke="#1a1a1a" stroke-width="3"/>`, '#f2f2f2'),
  // A rooftop garden with flowers and a bee.
  rooftop: svg(`
    <rect width="800" height="500" fill="#dedede"/>
    ${range(5).map((i) => `<rect x="${i * 170 - 10}" y="${120 + (i % 2) * 40}" width="140" height="${380}" fill="#bcbcbc"/>`).join('')}
    ${range(5).map((i) => range(4).map((j) => `<rect x="${i * 170 + 15}" y="${150 + (i % 2) * 40 + j * 55}" width="30" height="30" fill="#d0d0d0"/><rect x="${i * 170 + 70}" y="${150 + (i % 2) * 40 + j * 55}" width="30" height="30" fill="#d0d0d0"/>`).join('')).join('')}
    <rect x="0" y="330" width="800" height="170" fill="#7c7c7c"/>
    <rect x="0" y="320" width="800" height="16" fill="#5a5a5a"/>
    ${range(26).map((i) => { const x = 15 + i * 30 + rnd() * 12, h = 50 + rnd() * 70, y = 330 - h; return `<line x1="${x}" y1="336" x2="${x}" y2="${y}" stroke="#3c3c3c" stroke-width="3"/>${range(5).map((k) => { const a = (k * 2 * Math.PI) / 5; return `<circle cx="${x + 8 * Math.cos(a)}" cy="${y + 8 * Math.sin(a)}" r="6" fill="${i % 3 ? '#f6f6f6' : '#a2a2a2'}"/>`; }).join('')}<circle cx="${x}" cy="${y}" r="5" fill="#2c2c2c"/>`; }).join('')}
    <g transform="translate(560 120)"><ellipse cx="0" cy="0" rx="26" ry="16" fill="#2a2a2a"/>${range(3).map((i) => `<rect x="${-14 + i * 10}" y="-15" width="5" height="30" fill="#d8d8d8"/>`).join('')}<ellipse cx="-6" cy="-24" rx="16" ry="11" fill="#fff" opacity="0.85"/><ellipse cx="10" cy="-22" rx="14" ry="10" fill="#fff" opacity="0.85"/><circle cx="28" cy="-2" r="8" fill="#2a2a2a"/></g>
    <path d="M440 210 Q480 150 530 128" stroke="#666" stroke-width="2" stroke-dasharray="6 7" fill="none"/>`),
  // Ocean waves above and a sound wave in the deep.
  waves: svg(`
    <rect width="800" height="120" fill="#e3e3e3"/>
    <path d="M0 120 ${range(17).map((i) => `Q${i * 50 + 25} ${100 + (i % 2) * 10} ${i * 50 + 50} 120`).join(' ')} V500 H0 Z" fill="#8a8a8a"/>
    <rect x="0" y="260" width="800" height="240" fill="#5e5e5e"/>
    <rect x="0" y="380" width="800" height="120" fill="#3c3c3c"/>
    <path d="M60 330 ${range(70).map((i) => `L${60 + i * 10} ${330 + Math.sin(i * 0.9) * (8 + 34 * Math.exp(-((i - 35) ** 2) / 180))}`).join(' ')}" fill="none" stroke="#f0f0f0" stroke-width="3"/>
    <line x1="400" y1="120" x2="400" y2="300" stroke="#ccc" stroke-width="2"/>
    <rect x="386" y="290" width="28" height="64" rx="12" fill="#e6e6e6"/>
    <path d="M520 200 q60 -40 130 -10 q30 14 50 -4 l-6 26 q-16 -8 -40 6 q-70 40 -134 -18 z" fill="#2c2c2c"/>
    <circle cx="545" cy="198" r="3" fill="#ddd"/>`, '#e3e3e3'),
};

for (const [name, s] of Object.entries(pics)) {
  await sharp(Buffer.from(s)).grayscale().jpeg({ quality: 82 }).toFile(join(out, `${name}.jpg`));
}
console.log(`${Object.keys(pics).length} pictures written to ${out}`);
