// The SVG artboards are editable originals. Export textures for the native renderer.
const fs = require('node:fs/promises');
const path = require('node:path');
const sharp = require('sharp');

const assets = path.join(__dirname, '..', 'assets');
const boards = [
  { name: 'cards', cols: 8, rows: 5, tile: [144, 104], count: 40, scale: 1.75 },
  { name: 'items', cols: 6, rows: 5, tile: [100, 100], count: 30, scale: 2 },
  { name: 'events-1', cols: 6, rows: 5, tile: [320, 180], count: 30, scale: 4, folder: 'events', offset: 0 },
  { name: 'events-2', cols: 6, rows: 5, tile: [320, 180], count: 28, scale: 4, folder: 'events', offset: 30 },
  { name: 'scenes', cols: 4, rows: 4, tile: [320, 180], count: 16, scale: 4, folder: 'scenes', offset: 0 },
  { name: 'hero', scale: 3 },
  { name: 'spire', scale: 3 }
];

async function pixels(image) {
  return sharp(image).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
}

async function render(svg, target, scale, check) {
  const png = await sharp(Buffer.from(svg), { density: 72 * scale })
    .png({ compressionLevel: 9 }).toBuffer();
  if (!check) {
    await fs.writeFile(target, png);
    return;
  }
  const previous = await pixels(await fs.readFile(target));
  const current = await pixels(png);
  if (previous.info.width !== current.info.width || previous.info.height !== current.info.height ||
      !previous.data.equals(current.data)) {
    throw new Error(target + ' differs from its SVG source');
  }
}

async function exportBoard(board, check) {
  const source = await fs.readFile(path.join(assets, 'illustrations', board.name + '.svg'), 'utf8');
  const output = path.join(assets, board.name === 'spire' ? 'menu' : 'adventure');
  if (board.tile) {
    const ids = [...source.matchAll(/<svg\b[^>]*\bid="tile-([^"]+)"/g)].map(match => match[1]);
    const size = await sharp(Buffer.from(source)).metadata();
    if (ids.length !== board.count || new Set(ids).size !== board.count ||
        size.width !== board.cols * board.tile[0] || size.height !== board.rows * board.tile[1]) {
      throw new Error('Unexpected atlas layout in ' + board.name);
    }
  }
  if (!board.folder) {
    await render(source, path.join(output, board.name + '.png'), board.scale, check);
  } else {
    // Crop in SVG coordinates before rasterization. Each full-screen scene becomes one
    // 1280 x 720 texture, so displaying an event doesn't load dozens of adjacent scenes.
    const [width, height] = board.tile;
    const drawing = source.slice(source.indexOf('<svg'));
    const dir = path.join(output, board.folder);
    if (!check) await fs.mkdir(dir, { recursive: true });
    for (let i = 0; i < board.count; ++i) {
      const x = (i % board.cols) * width;
      const y = Math.floor(i / board.cols) * height;
      const viewport = '<svg xmlns="http://www.w3.org/2000/svg" width="' + width +
        '" height="' + height + '" viewBox="' + [x, y, width, height].join(' ') + '">';
      const name = String(board.offset + i).padStart(2, '0') + '.png';
      await render(viewport + drawing + '</svg>', path.join(dir, name), board.scale, check);
    }
  }
  console.log(board.name + (board.folder ? '  ' + board.count + ' individual 1280 x 720 scenes' : '  OK'));
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length > 1 || (args.length && args[0] !== '--check')) {
    throw new Error('Usage: node tools/export_illustrations.cjs [--check]');
  }
  for (const board of boards) await exportBoard(board, args.includes('--check'));
}
main().catch(error => { console.error(error.message); process.exitCode = 1; });
