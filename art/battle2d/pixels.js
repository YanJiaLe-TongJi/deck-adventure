// Integer tools for authoring low resolution, separate indexed colour layers.
// 'paint' is optional. Piskel uses it to draw directly into an editable Frame.
function pixels(seed, paint) {
  const w=320,h=180, layers=[], palette=[null], colors=new Map();
  let page=null, state=(seed+1)*199021>>>0;
  function layer(name) {
    page={name, data:new Uint16Array(w*h)};
    layers.push(page);
    if(paint)paint.add(name);
  }
  function ink(c) {
    if(!c) return 0;
    if(colors.has(c))return colors.get(c);
    const id=palette.length;
    if (!/^#[0-9a-f]{6}$/i.test(c)) throw Error('bad pixel colour '+c);
    palette.push(c);colors.set(c,id);
    return id;
  }
  function point(x,y,k){
    if(x>=0&&x<w&&y>=0&&y<h){
      page.data[y*w+x]=k;
      if(paint) paint.dot(x,y,palette[k]);
    }
  }
  function pixel(x,y,c){point(Math.round(x),Math.round(y),ink(c));}
  function rect(x,y,a,b,c) {
    const x1=Math.min(w,Math.round(x+a)),y1=Math.min(h,Math.round(y+b)),k=ink(c);
    x=Math.max(0,Math.round(x));y=Math.max(0,Math.round(y));
    if(x1<=x||y1<=y)return;
    for(let j=y;j<y1;j++){
      page.data.fill(k,j*w+x,j*w+x1);
      if(paint)for(let i=x;i<x1;i++)paint.dot(i,j,palette[k]);
    }
  }
  function line(x,y,a,b,c) {
    x=Math.round(x);y=Math.round(y);a=Math.round(a);b=Math.round(b);
    const dx=Math.abs(a-x),dy=-Math.abs(b-y), sx=x<a?1:-1,sy=y<b?1:-1,k=ink(c);
    let d=dx+dy;
    for(let i=0;i<=dx-dy;i++){
      point(x,y,k);
      if(x===a&&y===b)break;
      const prev=2*d;
      if(prev>=dy){d+=dy;x+=sx}
      if(prev<=dx){d+=dx;y+=sy}
    }
  }
  function poly(pts,c) {
    const ps=pts.map(([a,b])=>[Math.round(a),Math.round(b)]);
    const ys=ps.map(p=>p[1]),top=Math.max(0,Math.min(...ys)),last=Math.min(h-1,Math.max(...ys));
    for(let y=top;y<=last;y++){
      const edges=[];
      for(let i=0;i<ps.length;i++){
        let [x1,y1]=ps[i], [x2,y2]=ps[(i+1)%ps.length];
        if((y1<=y)!==(y2<=y))edges.push(x1+(x2-x1)*(y-y1)/(y2-y1));
      }
      edges.sort((a,b)=>a-b);
      for(let i=0;i+1<edges.length;i+=2){
        const x=Math.round(edges[i]);rect(x,y,Math.round(edges[i+1])-x+1,1,c);
      }
    }
    ps.forEach(([x,y],i)=>line(x,y,...ps[(i+1)%ps.length],c));
  }
  function ellipse(x,y,a,b,c) {
    x=Math.round(x);y=Math.round(y);a=Math.round(a);b=Math.round(b);
    if(b===0)return rect(x-a,y,2*a+1,1,c);
    for(let j=-b;j<=b;j++){
      const r=Math.round(a*Math.sqrt(Math.max(0,1-(j/b)**2)));
      rect(x-r,y+j,2*r+1,1,c);
    }
  }
  function circle(x,y,r,c){ellipse(x,y,r,r,c)}
  function band(y0,y1,list){
    for(let y=y0;y<=y1;y++)rect(0,y,w,1,list[Math.floor((y-y0)*list.length/(y1+1-y0))]);
  }
  function rand(min,max){
    state=(Math.imul(1664525,state)+1013904223)>>>0;
    return min+Math.floor(state*(max-min+1)/4294967296);
  }
  function flat(){
    const merged=new Uint16Array(w*h);
    for(const l of layers) for(let i=0;i<merged.length;i++) if(l.data[i])merged[i]=l.data[i];
    return merged;
  }
  return {layer,pixel,rect,line,poly,circle,ellipse,band,rand,flat,layers,palette};
}
