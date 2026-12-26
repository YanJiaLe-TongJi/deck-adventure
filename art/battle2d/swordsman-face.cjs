// Each grid has its own brow, eyes, jaw, and hair silhouette.
// Dots are transparent. W is ivory, t is the teal iris.
const colors={
  k:0x180f20,a:0x361529,b:0x641d2b,c:0x9c3130,d:0xd05135,e:0xf0834a,
  s:0x682939,m:0xa7533d,o:0xd98658,M:0xf6b47c,L:0xffda9c,W:0xffedc4,t:0x448487,v:0x1e3949
}
const heads={
  rest:[
    '...................kk..kkk.........',
    '................kkbccbbcckkk.......',
    '...........kk..kbcccbcdedccck......',
    '...........kbkkkbcccddeedcbccck....',
    '......kkk..kkbbbccdedccbbcbbcdbk...',
    '......kbbkkabbcddedccbbcccbccddbk..',
    '.......kcbbccdeddccbbcccbdcbcbdbk..',
    '....kk.kbbbccdddcbbccddccbaccbcbk..',
    '.....kabbbcccddccbcddeccbaabccbck..',
    '......kaabbccdccbbcdccbbabbbcdcbk..',
    '..kkkaaabccbccbbcdddcbbsbbaabcbak..',
    '...kabbcccbbbabcddcbbsMmbkbabbbak..',
    '....kaabbbbaabccdbbaamoMMmmabcbak..',
    '......kaaaaabccccbbaamMMLLLmakbak..',
    '.....kaabbcbaaaabkaaasmmoMLLmabk...',
    '....kaabcbaabkbbkmossmaaoMLosabk...',
    '...kaabbbaaaMskakoMakkkaoMLakkk....',
    '.....kkkaakoMMsakoMWWtvkoMLWtvk....',
    '....kkabakkosmsakmoMMtmoMLLMtmk....',
    '......kabakkmooaamoMLLLLMLLMMok....',
    '.....kaakkaakssmasmoMMLLLomMMk.....',
    '.......kkkaakkssssmoMLLLLMMLok.....',
    '.........kaakkksssmmoMomssmok......',
    '........kakk..kasssmmooMMLMok......',
    '........kk....kaakssmmoMMook.......',
    '..............kk..kkssmoook........',
    '....................kkkkkk.........'
  ],
  strike:[
    '.................kkk....kkk......',
    '...........kk..kbccckkkbcckk.....',
    '.....kkk...kbkkkbcccbbcdedcck....',
    '.....kbbkkkabbcccdcdccdeedcck....',
    '......kcbbbbbccddedcedccbbcbbck..',
    '...kkakbbbcceeddcccccbbcccbccdbk.',
    '...kkabbbcccdddcbbccbbccbdcbdddbk',
    'kkbakkaabbccddccbcccddccbbcbcbdbk',
    '.kkaaabbccbcdccbbcddeccbaaccbcbk.',
    '..kabbcccbbccbbcdddccbbababccbck.',
    '...kaabbbbaabccdecdcbbsbbbbcdcbk.',
    '....kaaaaaabccddbbbbbsMmbkabcbak.',
    '..kkaabbcbbccccbbaamoMMmmbabbbak.',
    '.kaaabcbaaaaaabkaaamoMMMmabcbak..',
    '.kkabbbaaabkbbkmoaakbmmoLmakbak..',
    '.kkkkaakkoMskakoMmsaaaomMLLabk...',
    '..kabakkoMMsakoMakkkaaoMLokkbk...',
    '...kabakksmsakmoWWttksoMLskak....',
    '..kaakkaamooaamoMotmoMLLWtk......',
    '....kkkaakssmasmMMMLLMLLMomk.....',
    '.....kaakkkssssmoMMLMLLLMMk......',
    '....kakkkkksssmmoMLMLLomMok......',
    '....kk....kasssmoMMMsssMook......',
    '..........kaaksmmomsaWWsmk.......',
    '..........kk..ksmmoMmsmok........',
    '...............kssmooMMok........',
    '................kkssmook.........',
    '..................kkkkk..........'
  ],
  hurt:[
    '...................kkk..........',
    '...............kkkbcckkkk.......',
    '.............kkccbbdedcccckk....',
    '............kkbcbcdededcbccdbkk.',
    '...........kbcccddeccbbcbbcddbk.',
    '.......kk..kkbccedcccccbccbdbbk.',
    '........kbkbbccdccbbccbdcbcbcbk.',
    '........kkbcddedbbccdccbacccbck.',
    '...kkk.kabbeddccbccddcbaabcdcbk.',
    '...kbbkbccdddccbbddecbabbbbcbak.',
    '....kcbcbccddccbcdccbsbbaabbbak.',
    '...kkkbbcccdccbbcdcbbmbkbaabcbak',
    '..kkabbbbccdbbcddbbsMoMMmmaakbak',
    '....kaabcbccbcddcbaamoMMMLmmakk.',
    '...kaabcbbbabccdbbaamoMoMLLabkk.',
    'kkkbbcccbbaabcccbbaasmsmMLmakkk.',
    '.kaaaabbbaabcaabkmMssaasMLsmak..',
    '...kkkaaacbaabbkmoMmmoasMLkkk...',
    '....kaabbaabkakakoMMMomaMLLMMk..',
    '....kabcbbaaMssakoMakkkMLLLomk..',
    '...kaabbbakoMMsakmMmoMMLLomMok..',
    '...kakkkaakosmoaamooMMLLmssmok..',
    '.....kabakkkmoosmasmoMMLsWWsmk..',
    '....kkkakaaakasssssmmoMmsassmk..',
    '......kaakkaakkksssmmmoMmMook...',
    '........kkkaakkkasssssmmoook....',
    '..........kkk..kkaaksssmkkk.....',
    '.........kak....kk..kkkk........',
    '..........k.....................'
  ]
}

// Align the nape to (45,25). Move hair tips on a separate beat from the head.
module.exports = function paintHead(draw,pose,wind,angle) {
  const image=heads[pose]
  const left=29+(pose==='strike'?4:pose==='hurt'?-2:0)+Math.round(angle/14)
  const top=pose==='strike'?1:pose==='hurt'?-2:0
  for(let y=0;y<image.length;y++)for(let x=0;x<image[y].length;x++){
    const ink=image[y][x]
    if(ink==='.')continue
    if(!(ink in colors))throw Error('Unrecognised pixel '+ ink)
    let shift=0
    if(x<10)shift=Math.round(wind*(10-x)/27)
    draw(left+x,top+y-shift,colors[ink])
  }
}
