// Pixel layers authored on the 94 x 106 swordsman's grid.
// The separate head grids and expression keys are in swordsman-face.cjs.
module.exports = function front({poly,line,dot,rgb,oval}){
  const I=0x1a101b, B=0x341827, C=0x54303a, J=0x161320
  const navy=0x252537, blue=0x374055, steel=0x536078, edge=0x8891a1
  const brown=0x683835,copper=0xa05b3d,brass=0xdc904c,gold=0xffcd72,sun=0xffebac
  const r0=0x380f20,r1=0x6c1428,r2=0x9e2130,r3=0xd23935,r4=0xf6663e
  const points=xy=>Array.from({length:xy.length/2},(_,i)=>xy.slice(i*2,i*2+2))
  function p(c,...xy){poly(c,...points(xy))}
  function l(c,...xy){
    const v=points(xy)
    for(let j=1;j<v.length;j++)line(v[j-1],v[j],c)
  }
  function d(c,x,y){dot(x,y,rgb(c))}
  function plate(){
    // Far pauldron sits under the breastplate trim.
    p(J,50,27,57,27,63,33,65,38,62,40,59,39,53,43,50,37)
    p(0x4a3741,51,29,57,28,62,33,64,37,60,36,55,39)
    p(0x85645a,53,28,57,28,61,32,62,35,57,34,54,36)
    p(0xbf8f6d,55,28,57,28,61,32,57,30)
    l(0xf0c192,56,28,59,30,60,32)
    l(copper,54,38,58,35,63,36);l(gold,58,35,60,35)
    l(brown,55,41,61,38,63,38)
    // Deep blue gambeson, faceted steel cuirass with a centre seam on the
    // lit side. No diagonal back straps on the visible side.
    p(J,30,31,40,26,52,26,56,34,57,40,54,45,53,53,47,57,32,54,31,43,28,38)
    p(navy,31,34,41,28,51,28,55,34,56,39,52,45,52,53,47,55,33,53,33,43)
    p(blue,35,35,43,33,54,33,56,39,53,43,49,45,38,43)
    p(steel,37,33,45,35,49,35,52,32,54,33,50,38,49,43,45,40,38,39)
    p(0x727787,40,34,47,35,49,37,44,36)
    p(0x536071,51,37,54,33,56,38,51,42)
    l(0xbab1a5,55,35,56,38,55,40)
    l(0x868481,39,36,42,37,43,38)
    l(0x7d7b7c,45,40,47,42);d(0x9a9792,52,39)
    l(J,34,41,39,42,46,44,49,46,53,43)
    l(copper,35,40,43,42,49,45,54,41)
    l(gold,43,42,48,44,51,43)
    l(J,34,45,41,46,48,49,53,46)
    l(steel,36,44,42,45,48,48,52,45)
    l(blue,36,47,46,50,49,50,51,48)
    l(edge,45,47,48,48);d(gold,53,43)
    // A gold-edged enamel crest points down the centre of the chest.
    p(J,41,34,49,36,54,33,53,37,50,39,49,42,47,40,46,38,42,37)
    l(brass,42,35,46,36,49,38,53,35)
    l(gold,43,35,46,36,48,38);d(sun,52,36)
    p(brass,47,36,49,35,51,37,49,41)
    l(gold,48,36,48,38,49,40);d(sun,49,36)
    d(0x30384d,49,37);d(0x60ece0,49,38)
  }
  function coat(){
    // Split front coat, inner red lining, belt facing outwards, brass clasp.
    p(J,29,50,51,50,55,55,65,63,64,66,53,72,48,67,45,75,39,74,29,71,21,72,25,64,28,59)
    p(0x47182a,28,63,61,62,53,70,48,65,42,73,34,70,24,70)
    p(0x932531,31,63,45,64,52,68,47,67,45,71,40,70,29,68)
    p(navy,32,52,53,53,56,57,63,63,53,68,48,63,45,72,36,69,24,69,29,59)
    p(blue,34,55,46,54,45,65,42,71,34,68,27,68)
    p(steel,37,57,41,57,34,64,28,67)
    p(steel,43,57,45,57,43,68,39,68)
    l(0x737882,43,58,42,62,40,66);l(0x3e4558,33,66,35,65,38,61)
    l(0x262737,35,65,38,63,38,64);l(0x8d694f,27,68,31,68)
    l(0x766361,46,58,44,69);d(gold,44,69)
    p(blue,49,54,52,54,62,63,54,66,49,61)
    p(steel,51,55,53,56,60,62,55,61)
    l(copper,24,69,35,69,44,73,48,56,52,66,54,67,63,64)
    l(gold,34,69,42,72,44,72,46,63)
    l(brass,50,60,53,66,60,64)
    l(J,32,50,43,51,52,50,53,54,50,56,38,56,31,54)
    p(0x41212a,31,50,48,52,53,50,53,54,45,56,32,54)
    l(copper,32,51,40,52,48,53,53,51)
    l(brown,32,53,43,55,52,53)
    p(I,42,51,49,50,51,51,51,56,48,57,42,56)
    p(brass,43,51,49,51,50,55,44,56)
    p(0x45252c,44,52,48,52,49,54,45,55)
    l(gold,43,52,43,51,49,51);d(sun,44,51);l(gold,47,53,50,53)
    l(copper,38,51,38,54);d(gold,40,53);d(brass,35,52)
    p(I,27,52,34,52,36,54,35,60,30,62,25,59)
    p(brown,28,53,34,53,35,55,34,59,29,60,26,58)
    l(copper,28,53,33,53,34,54)
    l(I,26,55,30,57,34,55);d(gold,30,56);d(brass,30,57)
  }
  function shoulder(){
    // The broad shoulder on screen left is closest to the viewer.
    p(I,21,40,22,34,25,29,31,26,36,27,39,31,40,38,37,43,31,44,27,41)
    p(0x453039,22,38,24,32,30,28,34,28,38,32,39,38,35,42,30,42,28,39)
    p(0x634846,23,36,26,31,31,28,35,29,38,33,37,38,32,36,29,34)
    p(0x94705c,24,35,27,30,32,28,36,30,37,35,32,33,28,33)
    p(0xbe9374,28,31,32,29,35,30,36,32,32,31)
    l(0xedd2a5,30,30,33,29,35,30);d(0xffe7b3,34,30)
    l(I,22,37,28,34,32,35,37,39)
    l(brass,22,36,28,33,32,34,38,38)
    l(gold,27,34,29,33,32,34);d(sun,30,34)
    l(0x805046,23,39,28,36,33,38,35,40)
    l(0xb68662,25,39,29,37,33,39)
    d(gold,36,35);d(brass,26,36);d(brass,31,40)
    l(0x745047,23,41,28,39,32,42)
  }
  function scarf(){
    p(I,32,25,39,22,44,23,51,26,55,25,56,29,53,33,46,36,41,34,36,32,36,29)
    p(r0,34,25,41,23,49,26,54,26,55,29,51,33,45,35,39,32,36,28)
    p(r1,34,25,40,24,49,27,54,26,53,30,49,33,44,33,39,30)
    p(r2,36,25,41,24,48,27,54,27,50,29,44,30,40,28)
    p(r3,39,25,42,25,47,27,44,28)
    l(r4,42,25,47,27,50,27);l(r3,52,27,54,26)
    l(r0,38,28,44,30,49,30,53,28)
    l(r3,40,30,44,32,49,31,54,29)
    l(r2,44,33,49,32);d(r4,49,31)
    oval([37,30],3,3,I);oval([37,30],2,2,brass);oval([37,30],1,1,r0)
    l(gold,35,29,37,28,38,28);d(sun,36,29);d(r4,37,30)
  }
  // Mirrored foreshortening of the knees. The rear foot presents its toe
  // to the viewer and the leading foot points towards the opposing side.
  function leg(left,knee,ankle){
    const [x,y]=knee.map(Math.round), [u,v]=ankle.map(Math.round)
    const q=left?-1:1
    const K=(col,...xy)=>poly(col,...points(xy).map(([a,b])=>[x+a*q,y+b]))
    const S=(col,...xy)=>l(col,...points(xy).flatMap(([a,b])=>[x+a*q,y+b]))
    const stitch=(col,...xy)=>l(col,...points(xy).flatMap(([a,b])=>[u+a,v+b]))
    const toe=(col,...xy)=>poly(col,...points(xy).map(([a,b])=>[u+a,v+b]))
    K(J,-6,-3,-3,-6,2,-7,6,-4,6,1,2,5,-3,4,-6,1)
    K(navy,-5,-3,-2,-5,2,-6,5,-4,5,0,1,4,-2,3,-5,1)
    K(blue,-4,-2,-1,-5,2,-5,4,-3,1,2,-2,1)
    K(steel,-2,-4,2,-5,4,-3,2,0,1,1)
    S(0xad9982,0,-5,2,-5,4,-3)
    S(0x895141,-5,0,-1,2,1,3,5,0)
    S(0xd9a062,0,2,2,3,4,1)
    S(0xe4bd86,-4,-2,-3,-2)
    // Upper leather strap on the greave.
    const a=Math.round(x*.60+u*.40),b=y+6
    l(I,a-5,b-1,a,b-2,a+4,b-1)
    l(0x9d6041,a-5,b,a,b-1,a+4,b)
    l(0xba7950,a-1,b-1,a+2,b-1);d(gold,a+(left?-3:3),b)
    l(0x965643,a,b+2,u+(left?0:1),v-1)
    l(0xb17256,u+2,v-3,u+2,v)
    if(left){
      // Angle the rear toe out slightly. It stays planted through the hit.
      toe(I,-4,-1,4,-1,5,5,4,8,-4,9,-9,9,-9,6,-6,3)
      toe(0x402129,-3,-1,3,-1,4,4,3,6,-7,7,-8,6,-5,3)
      toe(0x71382b,-2,-1,2,-1,1,3,-3,6,-7,6)
      toe(0x8c503a,-2,0,1,0,-1,3,-4,4)
      stitch(0x4c2830,-4,0,1,1,4,0)
      stitch(0xb6744b,-4,-1,0,0,3,-1)
      stitch(0xd79d63,-1,0,1,0)
      stitch(0x201421,-8,6,-5,3,-1,3,2,5,3,6)
      stitch(0xc48b62,-6,5,-4,4,-1,4,1,5)
      stitch(0x8c573e,-8,7,-4,7,1,7,4,6)
      stitch(0x533034,-7,8,-1,8)
    }else{
      toe(I,-5,0,4,0,5,3,10,4,12,6,12,8,1,9,-5,9)
      toe(0x4a2828,-4,0,3,0,5,4,10,5,11,7,2,8,-4,7)
      toe(0x77402d,-3,-1,3,-1,4,4,9,5,9,6,-2,6)
      stitch(0xb1764c,1,0,2,2,6,4,9,5)
      stitch(0x42242d,-4,0,0,1,4,0)
      stitch(0xbc7953,-4,-1,1,0,4,-1)
      stitch(0x291823,3,6,5,4,8,4,10,5)
      stitch(0xdf9f64,6,5,8,5,10,6)
      stitch(0x99543b,-4,7,1,8,11,7)
      stitch(0x532d2b,-3,8,1,8)
    }
  }
  function bracer(a,b){
    const L=Math.hypot(b[0]-a[0],b[1]-a[1])||1
    const at=(t,r)=>[a[0]+(b[0]-a[0])*t-(b[1]-a[1])*r/L,
                      a[1]+(b[1]-a[1])*t+(b[0]-a[0])*r/L]
    const edge=(c,...xy)=>poly(c,...points(xy).map(([x,y])=>at(x,y)))
    edge(I,.07,-4,.66,-4,.79,-2,.74,3,.22,4,.07,3)
    edge(0x5a3029,.13,-3,.59,-3,.67,-1,.65,2,.24,3,.16,2)
    edge(0x8e4e31,.13,-3,.60,-3,.52,0,.2,1)
    line(at(.2,-3),at(.64,-3),0xd29153)
    line(at(.13,-3),at(.23,3),0x2f1923)
    line(at(.22,-3),at(.31,3),0xb87c52)
    line(at(.61,-3),at(.69,2),0xd59552)
    line(at(.36,-2),at(.45,-2),0xffca81)
    dot(...at(.65,-1),rgb(gold))
  }
  return {plate,coat,shoulder,scarf,leg,bracer}
}
