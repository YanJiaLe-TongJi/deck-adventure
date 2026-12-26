// Heavy guardian. Exposed combustion grille, three flues and a telescoping
// impact ram give the machine a different rhythm from the smith's hammer.
'use strict'
const {colors,dark,at,dot,stroke,l,p,e,r,rivet,link,outline,fire}=require('./forge-enemy-ink.cjs')
const {iron:I,shade:S,brass:B,fire:F,gold:G}=colors
const M=[0x100e1c,0x1d192b,0x292841,0x393c54,0x505675,0x717894,0x939fb5,0xb7bdc8,0xf9dcba]
function plate(x,y,w,h,c=M){
  at(x,y,0,()=>{
    const m=Math.min(5,Math.floor(h*.3),Math.floor(w*.27))
    p(dark,m,0,w-m,0,w,m,w,h-m,w-m,h,m,h,0,h-m,0,m)
    p(c[3],m,1,w-m,1,w-1,m,w-1,h-m,w-m,h-1,m,h-1,1,h-m,1,m)
    p(c[2],w-m,2,w-1,m,w-1,h-m,w-m,h-2,m,h-2,3,h-m,w-m,h-m)
    p(c[5],1,m,m,1,w-m,1,w-3,m,m,m,1,h-m)
    l(c[6],1,m,m,1,w-m,1)
    l(c[4],2,h-m,m,h-2,w-m,h-2)
    dot(c[7],m,1)
  })
}
function duct(x,y,h,t) {
  at(x,y,-9,()=>{
    fire(0,-h+1,12,h*.54,t,7)
    r(dark,-6,-h,13,h);r(M[2],-5,-h,11,h)
    r(M[4],-4,-h+2,4,h-3);r(M[5],-3,-h+2,1,h-3)
    plate(-7,-h-1,14,6,B)
    for(let i=0;i<3;i++){
      r(M[1],-6,-h+7+i*5,13,3)
      r(F[3],-5,-h+8+i*5,10,1)
      r(F[6],-3,-h+8+i*5,4,1)
    }
    plate(-8,-6,16,7)
  })
}
function leg(x,y,toe,near){
  const c=near?M:S
  stroke(dark,12,x,y,toe,135);stroke(c[3],10,x,y,toe,135)
  link([x,y],[toe,135],d=>{
    for(let i=0;i<3;i++)l(c[1],d*i*.25,-9,d*i*.25,9)
    l(c[5],0,6,d,6)
  })
  at(toe,134,0,()=>{
    plate(-11,-4,24,22,c)
    plate(-13,-9,26,14,c)
    plate(-11,-6,16,11,B)
    r(dark,-7,-3,9,5);r(F[4],-6,-2,7,2);r(F[7],-5,-2,4,1)
    rivet(9,-2)
    p(c[1],-16,15,-12,5,-2,6,8,6,15,16,15,23,-21,23,-21,18)
    p(c[3],-15,15,-11,7,-2,8,7,7,13,17,-13,19)
    l(c[5],-11,10,6,10);l(c[2],-11,12,6,12)
    plate(-22,14,37,10,c)
    for(let i=0;i<3;i++){
      const u=-20+i*9
      l(c[1],u,23,u,19,u+4,14);l(c[6],u+1,20,u+5,15)
    }
    r(B[3],-19,22,31,1)
    rivet(9,19)
  })
}
function clamp(x,y,rot,front,t) {
  at(x,y,rot,()=>{
    const c=front?M:I
    const h=front?6:3
    plate(-16,-17,29,33,c)
    plate(-7,-18,16,35,B)
    for(let i=0;i<4;i++){
      const v=-16+i*8
      plate(-19,v,15,9,c)
      l(c[6],-16,v+3,-10,v+3)
      l(F[3],-4,v+3,0,v+3)
      dot(F[h],-2,v+3)
      dot(F[4],-16,v+7)
    }
    plate(-9,-18,9,17,c)
    plate(4,-16,12,30,c)
    rivet(10,-10);rivet(10,8)
    r(c[1],6,-6,7,10)
    for(let j=0;j<3;j++)r(F[3+((t+j)%3)],7,-5+3*j,5,1)
    l(G[5],5,-14,5,10,8,13)
    p(c[1],-6,13,-4,9,2,7,4,11,2,15,-2,16)
  },front?1:.85)
}
function piston(a,k,b,near){
  stroke(dark,10,...a,...k);stroke(M[3],8,...a,...k)
  link(a,k,d=>{
    for(let i=0;i<4;i++){
      const x=i*d/4
      l(M[1],x,-8,x,8)
      l(M[5],x+1,-6,x+1,7)
    }
    l(B[4],0,5,d-1,5)
  })
  stroke(dark,9,...k,...b)
  link(k,b,d=>{
    r(M[3],-1,-8,d+2,17)
    for(const v of [-7,1]){
      r(M[1],1,v,d-1,7)
      r(M[4],0,v+2,d,4)
      r(M[6],0,v+4,d,1)
      l(F[3],0,v+1,d,v+1)
    }
    plate(-5,-10,16,20,M)
    for(let j=0;j<3;j++)l(M[1],j*3,-7,j*3,7)
    plate(d-19,-11,15,22,B)
    r(dark,d-16,-6,8,12)
    r(F[3],d-15,-5,6,10);r(F[6],d-13,-4,2,8)
    l(B[5],d-17,8,d-6,8)
  })
  e(dark,...k,10);e(near?M[4]:M[3],...k,8);e(B[3],...k,6);e(M[1],...k,4)
  l(B[7],k[0]-5,k[1]+1,k[0]-3,k[1]-4,k[0],k[1]-5)
  rivet(...k,M)
}
function shoulder(x,y,angle,near) {
  at(x,y,angle,()=>{
    p(dark,-20,-8,-7,-20,10,-19,18,-13,23,1,20,17,5,10,-12,14,-18,8)
    p(M[3],-18,-8,-6,-18,10,-17,17,-12,21,2,19,14,5,8,-12,12,-16,7)
    p(M[4],-17,-7,-6,-17,10,-16,15,-12,5,-11,-6,-9,-10,-4,-16,5)
    p(M[2],8,-11,16,-9,20,0,19,13,11,8,10,-3)
    l(M[7],-17,-8,-7,-18,3,-18)
    l(M[6],-11,-8,-8,-11,6,-13)
    l(M[2],-16,-7,-11,-2,3,-7,11,-5)
    l(B[4],-18,-3,-14,10,-9,12,4,8,20,14)
    l(B[6],-17,-1,-14,9,-9,11,4,7,13,10)
    for(let i=0;i<3;i++){
      const u=-11+i*6,v=2-i
      p(M[1],u,v,u+5,v-2,u+3,v+5,u-2,v+6)
      l(F[4],u+2,v,u,v+4)
      dot(F[7],u+1,v+2)
    }
    rivet(-12,-7);rivet(8,-11);rivet(15,5)
    for(let i=0;i<2;i++){
      const u=7+i*8,v=-16+i*6
      p(dark,u-4,v+3,u+6,v-7,u+3,v+4)
      p(B[4],u-2,v+2,u+5,v-5,u+2,v+3)
      l(G[7],u-2,v+1,u+5,v-6)
    }
  },near?1:.84)
}
function core(x,y,t,power) {
  at(x,y,-7,()=>{
    p(dark,-21,-18,-8,-27,4,-27,22,-16,24,9,13,23,-15,21,-22,10)
    p(M[4],-19,-18,-8,-25,4,-25,20,-15,22,8,12,21,-14,20,-20,10)
    p(M[2],-19,-9,-12,-18,6,-19,18,-13,22,7,12,20,-13,19,-20,8)
    l(M[7],-19,-15,-8,-25,2,-25)
    e(dark,-3,-1,17,19);e(B[3],-3,-1,16,18)
    e(B[5],-4,-2,14,17);e(M[1],-3,-1,13,15)
    e(F[2],-3,0,11,13);e(F[4],-3,2,10,10)
    fire(-3,9,17,18+power,t,-1)
    e(F[7],-3,4,6,5);e(F[8],-3,5,4,3)
    for(let i=0;i<4;i++){
      const u=-12+6*i
      r(M[1],u,-11,3,22)
      l(I[4],u,-10,u,-5);l(B[2],u,3,u,9)
    }
    l(B[7],-17,-6,-12,-14,-6,-18,0,-18)
    for(let j=0;j<3;j++)l(B[4],11+j*3,-6,13+j*3,6)
    rivet(-15,10);rivet(6,12);rivet(3,-16)
    plate(-15,14,25,8,M);l(B[5],-12,15,6,15)
  })
}
function helm(x,y,tilt,t,shut){
  at(x,y,tilt,()=>{
    p(dark,-20,-6,-11,-18,3,-19,14,-11,16,1,9,14,-10,17,-20,8)
    p(M[3],-18,-6,-10,-16,3,-17,13,-10,14,0,8,12,-10,15,-18,8)
    p(M[5],-17,-7,-10,-16,2,-16,11,-10,0,-12,-9,-10)
    l(M[7],-13,-13,-9,-16,-3,-16)
    p(B[3],-13,-8,-7,-17,-2,-18,-7,-7)
    l(G[7],-12,-9,-6,-17)
    p(dark,-20,-7,-10,-5,11,-11,9,-6,6,0,-8,4,-20,1)
    p(F[3],-18,-4,-11,-2,6,-6,2,-2,-9,2,-18,0)
    if(!shut){
      l(F[7],-18,-2,-10,0,3,-4)
      l(F[8],-10,-1,-5,-2)
    }
    p(M[2],-20,2,-9,5,6,0,3,10,-9,16,-17,12)
    l(B[5],-18,4,-10,7,3,2)
    for(let i=0;i<4;i++){
      const u=-15+i*4,v=i<2?7+i:10-i
      l(M[1],u,v,u+1,v+5)
      l(M[5],u+1,v,u+2,v+4)
    }
    p(B[3],-11,-5,-8,-5,-9,4,-13,2)
    l(B[6],-13,-4,-13,1)
    rivet(10,-4)
  })
}
function sentinel(a,t) {
  const q=(...keys)=>keys[a][t]
  const dx=q([0,0,0,1,1,1,0,0],[4,9,8,-13,-12,-8,-5,-2],[8,14,13,8,5,2,0,-1])
  const dy=q([0,-1,-2,-2,-1,0,2,1],[-2,-2,1,3,5,6,3,1],[-1,-4,-1,3,6,5,3,1])
  const x=103+dx,y=96+dy
  const pitch=q([0,1,1,0,-1,0,1,0],[4,8,5,-12,-8,-6,-4,-2],[8,13,11,6,2,1,0,-1])
  const lift=q([0,1,2,1,0,-2,-3,-1],[2,7,14,31,26,14,8,3],[5,9,7,3,-2,-4,-1,0])
  const shift=q([0,0,1,1,0,-1,-1,-1],[9,17,-1,-99,-96,-58,-21,-4],[6,11,8,6,3,2,1,0])
  const hand=[125+shift,119-lift]
  const elbow=[x+42+Math.min(shift*.6,6),y+6-lift*.46]
  leg(x-10,y+13,74,false);leg(x+13,y+13,128,true)
  const left=[58+dx,118+dy+lift*.22]
  piston([x-22,y-17],[x-40,y+1],left,false)
  clamp(...left,-34,false,t)
  shoulder(x-24,y-15,pitch,false)
  at(x,y,pitch,()=>{
    duct(-1,-27,26,t)
    duct(10,-23,39,t+4)
    duct(22,-17,38,t+2)
    plate(-24,-23,50,52,M)
    for(let j=0;j<3;j++)plate(-21+j,-2+10*j,47,12,M)
    plate(-22,14,45,12,B);rivet(17,20);rivet(-15,20)
    plate(-10,17,17,13,M)
    r(F[3],-6,21,9,4);r(F[6],-4,22,4,2)
  })
  core(x-9,y-4,t,lift*.13)
  helm(x-8+pitch*.4,y-33,pitch,t,a===2&&t<3)
  piston([x+20,y-14],elbow,hand,true)
  shoulder(x+21,y-15,pitch,true)
  clamp(...hand,-45+lift*1.40,true,t)
  outline()
}
module.exports=sentinel
