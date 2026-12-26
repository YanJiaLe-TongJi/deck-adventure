// Run node art/battle2d/forge-enemies.cjs from the repository root with
// Node 22.2+ (built-in PNG deflate/CRC). Optional arguments are actor IDs.
// The three transparent 8-frame strips in each atlas are the exact Piskel
// source chunks. The first pose is cropped symmetrically about foot x=96.
'use strict'
const {exportSet}=require('./forge-enemy-ink.cjs')
const cast={
  FORGE_IMP:require('./forge-enemy-imp.cjs'),
  FORGE_BEETLE:require('./forge-enemy-beetle.cjs'),
  FORGE_SMITH:require('./forge-enemy-smith.cjs'),
  FORGE_SENTINEL:require('./forge-enemy-sentinel.cjs'),
  FORGE_DRAGON:require('./forge-enemy-dragon.cjs')
}
const ids=process.argv.slice(2)
for (const id of ids) if(!Object.hasOwn(cast,id)) throw new Error('Unknown forge enemy '+id)
exportSet(cast,ids)
