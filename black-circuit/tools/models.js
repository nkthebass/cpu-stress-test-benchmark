/* MODEL BUILDERS START. Pure JavaScript. tools/export_assets.mjs runs this file to make the handheld meshes.
   IMPORTED (set by the exporter) holds models converted by tools/import_models.py. */
/* 5x7 font, columns top bit first, ASCII 32-126. Shared with the handheld UI. */
const FONT5X7=[0,0,0,0,0, 0,0,95,0,0, 0,7,0,7,0, 20,127,20,127,20, 36,42,127,42,18, 35,19,8,100,98, 54,73,85,34,80, 0,5,3,0,0,
  0,28,34,65,0, 0,65,34,28,0, 8,42,28,42,8, 8,8,62,8,8, 0,80,48,0,0, 8,8,8,8,8, 0,96,96,0,0, 32,16,8,4,2,
  62,81,73,69,62, 0,66,127,64,0, 66,97,81,73,70, 33,65,69,75,49, 24,20,18,127,16, 39,69,69,69,57, 60,74,73,73,48, 1,113,9,5,3,
  54,73,73,73,54, 6,73,73,41,30, 0,54,54,0,0, 0,86,54,0,0, 8,20,34,65,0, 20,20,20,20,20, 0,65,34,20,8, 2,1,81,9,6,
  50,73,121,65,62, 126,17,17,17,126, 127,73,73,73,54, 62,65,65,65,34, 127,65,65,34,28, 127,73,73,73,65, 127,9,9,1,1, 62,65,65,81,50,
  127,8,8,8,127, 0,65,127,65,0, 32,64,65,63,1, 127,8,20,34,65, 127,64,64,64,64, 127,2,4,2,127, 127,4,8,16,127, 62,65,65,65,62,
  127,9,9,9,6, 62,65,81,33,94, 127,9,25,41,70, 70,73,73,73,49, 1,1,127,1,1, 63,64,64,64,63, 31,32,64,32,31, 127,32,24,32,127,
  99,20,8,20,99, 3,4,120,4,3, 97,81,73,69,67, 0,0,127,65,65, 2,4,8,16,32, 65,65,127,0,0, 4,2,1,2,4, 64,64,64,64,64,
  0,1,2,4,0, 32,84,84,84,120, 127,72,68,68,56, 56,68,68,68,32, 56,68,68,72,127, 56,84,84,84,24, 8,126,9,1,2, 8,20,84,84,60,
  127,8,4,4,120, 0,68,125,64,0, 32,64,68,61,0, 0,127,16,40,68, 0,65,127,64,0, 124,4,24,4,120, 124,8,4,4,120, 56,68,68,68,56,
  124,20,20,20,8, 8,20,20,24,124, 124,8,4,4,8, 72,84,84,84,32, 4,63,68,64,32, 60,64,64,32,124, 28,32,64,32,28, 60,64,48,64,60,
  68,40,16,40,68, 12,80,80,80,60, 68,100,84,76,68, 0,8,54,65,0, 0,0,127,0,0, 0,65,54,8,0, 8,4,8,16,8];
function glyphColumn(code,column){
  if(code<32||code>126) code=63;
  return FONT5X7[(code-32)*5+column];
}
const clamp=(value,min,max)=>Math.min(max,Math.max(min,value));
const channels=value=>[value>>16&255,value>>8&255,value&255];
function makeRandom(seed){
  return ()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed>>>16)/65536;};
}
/* A material is a 64x64 shade map (0-63) plus a 128-light x 64-shade colour table of [r,g,b]. */
function material(color,type="paint",emissive=0,repeat=1){
  const texture=new Uint8Array(64*64), random=makeRandom(color+97), tones=channels(color);
  const pits=Array.from({length:8},()=>[random()*64,random()*64,3+random()*10]);
  for(let y=0;y<64;y++) for(let x=0;x<64;x++){
    const grit=(random()-.5)*(type==="cloth"?9:19);
    let wear=grit;
    if(type==="concrete"||type==="stone"){
      wear+=Math.sin(x*.11+y*.18)*5+Math.sin(y*.37-x*.23)*4;
      for(const [px,py,r] of pits){const dx=x-px,dy=y-py;if(dx*dx+dy*dy<r*r) wear-=6;}
      if((y===1&&x>38)||(x===0&&y<33)) wear-=16;
    } else if(type==="tile"){
      if(!x||!y) wear-=26;
      if(x===1||y===1) wear+=11;
      if((x+y*3)%59===0) wear-=18;
    } else if(type==="metal"){
      wear+=(y%7===0?7:-3);
      if(y===1||y===62) wear-=16;
      if((x<3||x>60)&&(y<3||y>60)) wear+=24;
    } else if(type==="hazard"){
      wear+=((x+y)>>4)%2===0?12:-76;
    } else if(type==="plate"){ /* a door leaf: brushed, darker rim, a rivet in each corner */
      wear+=Math.sin(x*1.7)*2+(x<2||x>61||y<2||y>61?-14:0);
      for(const [px,py] of [[5,5],[58,5],[5,58],[58,58]]){const dx=x-px,dy=y-py;if(dx*dx+dy*dy<5) wear+=18;}
    } else if(type==="glass"){
      wear+=(y%5===0?10:-2)+Math.sin(x*.14)*5;
    } else if(type==="grate"){
      wear+=(x%8<2||y%8<2)?14:-60;
    } else if(type==="flesh"){
      wear+=Math.sin(x*.5+Math.sin(y*.3)*2)*9+(y%9<2?-12:0);
    } else if(type==="tar"){
      for(const [px,py,r] of pits){const dx=x-px,dy=y-py;if(dx*dx+dy*dy<r*r) wear+=14;}
      wear-=10;
    }
    texture[(y<<6)+x]=clamp(31+Math.round(wear*.5),0,63);
  }
  const table=new Uint8Array(128*64*3);
  for(let light=0;light<128;light++) for(let shade=0;shade<64;shade++){
    const tone=(light/77)*(1+emissive), scuff=(shade-31)*2, at=((light<<6)+shade)*3;
    table[at]=clamp(Math.round((tones[0]+scuff)*tone),1,255);
    table[at+1]=clamp(Math.round((tones[1]+scuff)*tone),1,255);
    table[at+2]=clamp(Math.round((tones[2]+scuff)*tone+(1-Math.min(1,tone))*9),1,255);
  }
  return {texture,table,repeat,emissive,sign:false};
}
/* A sign is a two-tone 64x64 texture drawn with the shared 5x7 font. */
function signage(text,ink,background){
  const texture=new Uint8Array(4096);
  const put=(x,y)=>{if(x>=0&&x<64&&y>=0&&y<64) texture[(y<<6)+x]=1;};
  for(let x=2;x<62;x++){put(x,4);put(x,59);}
  for(let y=4;y<60;y++){put(2,y);put(61,y);}
  const top=32-text.length*6+2;
  text.forEach((row,index)=>{
    const width=row.length*6-1, left=32-(width>>1), baseY=top+index*12;
    for(let c=0;c<row.length;c++) for(let col=0;col<5;col++){
      const bits=glyphColumn(row.charCodeAt(c),col);
      for(let b=0;b<7;b++) if(bits&(1<<b)) put(left+c*6+col,baseY+b);
    }
  });
  const fore=channels(parseInt(ink.slice(1),16)), back=channels(parseInt(background.slice(1),16));
  const table=new Uint8Array(128*2*3);
  for(let light=0;light<128;light++) for(let tone=0;tone<2;tone++)
    (tone?fore:back).forEach((value,i)=>table[((light<<1)+tone)*3+i]=clamp(Math.round(value*Math.max(.42,light/79)),1,255));
  return {texture,table,repeat:1,emissive:.08,sign:true};
}
const mat={
  wall:material(0x777d75,"concrete",0,.83), stone:material(0xa3a38c,"stone",0,1.15),
  wallBlue:material(0x58686e,"concrete",0,.82), wallWarm:material(0x8a7661,"concrete",0,.87), wallPale:material(0x8d9890,"tile",0,1.6),
  floor:material(0x454947,"tile",0,.95), ceiling:material(0x515653,"tile",0,.64), dark:material(0x202d31,"metal",0,.9),
  steel:material(0x5e7275,"metal",0,.83), edge:material(0x8a9187,"metal",0,1.1), lead:material(0x34393a,"metal",0,.7),
  rubber:material(0x282c29,"cloth",0,1.8), amber:material(0xd08d45,"metal",.25), hazard:material(0xc39546,"hazard",0,.8),
  panel:material(0x525954,"paint",0,.8), orange:material(0xbb642f,"cloth",.10,2.1), patch:material(0xe3c88f,"cloth",.12,1.4),
  skin:material(0x987a62,"paint",0,2.1), suit:material(0x4e6572,"cloth",0,1.1), visor:material(0x25363c,"glass",.15),
  green:material(0x81b5a3,"glass",.34), red:material(0xc35339,"metal",.38), light:material(0xd2d0aa,"glass",.58,1.1),
  blue:material(0x7599bf,"glass",.34), desk:material(0x70624b,"paint",0,1.39), document:material(0xb6ad89,"paint",0,1.3),
  sheet:material(0xc9cbbf,"cloth",.06,1.2), grate:material(0x4d5a5c,"grate",0,1.4), toxic:material(0x7fc24a,"glass",.45),
  robe:material(0x23211f,"cloth",0,1.6), mask:material(0xd8cfb6,"paint",.05,1.6), flesh:material(0xa4483c,"flesh",.05,1.5),
  teeth:material(0xe6dfca,"paint",.2), tar:material(0x16130f,"tar",0,1.2), oldskin:material(0x5a5148,"flesh",0,1.8),
  sick:material(0x7d9a62,"paint",0,2.1), stained:material(0x8f5a2c,"cloth",.05,2.1), glow:material(0xff5a3c,"glass",.9),
  mtfWhite:material(0xd9dcd6,"cloth",.06,1.6), mtfBlack:material(0x1b1d1e,"cloth",0,1.8), mtfVisor:material(0xf0c020,"glass",.42),
  gun:material(0x26292a,"metal",0,2.2), coat:material(0xdedfd8,"cloth",.08,1.5), slacks:material(0x3e4247,"cloth",0,1.6),
  /* doors: the standard leaf and the heavy containment leaf */
  door:material(0x7b8584,"plate",0,.5), heavyDoor:material(0x4b5352,"plate",0,.5),
  olive:material(0x56603e,"cloth",0,1.7), tan:material(0x8a7a55,"cloth",0,1.8), mask035:material(0xd9c49a,"paint",.12,1.6),
  monitor:signage(["ANNEX 19-B","CCTV","LOCKDOWN"],"#a3d7ab","#17382e"),
  /* contained SCPs' props: SCP-079's face on its CRT, SCP-012's score in red */
  face079:signage(["O    O","","\\____/"],"#ff4a32","#140605"),
  score012:signage(["-o--o-","--o-o-","o---o-","-oo---"],"#9a1a12","#d8d0b8")
};
const roomSigns=[
  signage(["SECURE","CELL"],"#d7d5bb","#263638"),
  signage(["CORRIDOR","SECTOR"],"#d7d5bb","#2e3935"),
  signage(["SITE","SYSTEMS"],"#b8d4d1","#203638"),
  signage(["HIGH","VOLTAGE"],"#f7ce82","#4d351c"),
  signage(["D-CLASS","BLOCK"],"#ffd6ab","#493222"),
  signage(["GATE","EXIT"],"#b8dacc","#243a37"),
  signage(["CELL","SCP-049"],"#e5d7c0","#3a2b2b"),
  signage(["MEDICAL","BAY"],"#f2d8cf","#3f2b2b"),
  signage(["CHECK","POINT"],"#d8d4bb","#2e3935"),
  signage(["CHAMBER","SCP-106"],"#e0c7a7","#2b2420"),
  signage(["MAINT","DUCTS"],"#b8d4d1","#203638"),
  signage(["BIOHAZARD","LAB"],"#e8f0a0","#3b3a1c"),
  signage(["SECTOR","SECURITY"],"#d8d4bb","#3b4038")
];
/* A photo texture used as is (imported models): 64x64 RGB, lit like the other surfaces. */
function image(rgb){return {image:rgb,repeat:1,emissive:0,sign:false};}
const imported={scp173:image(IMPORTED.scp173.texture),scp914:image(IMPORTED.scp914.texture)};
const surfaces=[...Object.values(mat),...roomSigns,...Object.values(imported)];
surfaces.forEach((surface,index)=>surface.id=index);
const surfaceNames=[...Object.keys(mat),...roomSigns.map((_,i)=>"sign"+i),...Object.keys(imported)];

function quad(mesh,surface,positions,uv){
  const points=positions.map((pos,index)=>[...pos,...uv[index]]);
  mesh.push({points:[points[0],points[1],points[2]],surface},{points:[points[0],points[2],points[3]],surface});
}
function panel(mesh,surface,x,y,z,w,h,u=w,v=h){
  quad(mesh,surface,[[x-w/2,y+h/2,z],[x-w/2,y-h/2,z],[x+w/2,y-h/2,z],[x+w/2,y+h/2,z]],[[0,0],[0,v],[u,v],[u,0]]);
}
function box(mesh,surface,x,y,z,w,h,d){
  const a=x-w/2,b=x+w/2,c=y-h/2,e=y+h/2,f=z-d/2,g=z+d/2;
  const texture=(width,height)=>[[0,0],[0,height],[width,height],[width,0]];
  quad(mesh,surface,[[a,e,g],[a,c,g],[b,c,g],[b,e,g]],texture(w,h));
  quad(mesh,surface,[[b,e,g],[b,c,g],[b,c,f],[b,e,f]],texture(d,h));
  quad(mesh,surface,[[b,e,f],[b,c,f],[a,c,f],[a,e,f]],texture(w,h));
  quad(mesh,surface,[[a,e,f],[a,c,f],[a,c,g],[a,e,g]],texture(d,h));
  quad(mesh,surface,[[a,e,f],[a,e,g],[b,e,g],[b,e,f]],texture(w,d));
  quad(mesh,surface,[[a,c,g],[a,c,f],[b,c,f],[b,c,g]],texture(w,d));
}
function solid(mesh,surface,rings,sides=8){
  const positions=rings.map(([y,x,z,w,d,twist=0])=>Array.from({length:sides},(_,index)=>{
    const a=(index+.5)*Math.PI*2/sides+twist;
    return [x+Math.cos(a)*w/2,y,z+Math.sin(a)*d/2];
  }));
  for(let row=1;row<positions.length;row++) for(let i=0;i<sides;i++){
    const j=(i+1)%sides;
    quad(mesh,surface,[positions[row][j],positions[row-1][j],positions[row-1][i],positions[row][i]],[[0,0],[0,1],[1,1],[1,0]]);
  }
  for(const ring of [0,positions.length-1]) for(let i=1;i<sides-1;i++){
    const face=[positions[ring][0],positions[ring][i],positions[ring][i+1]].map((p,j)=>[...p,j===2?1:0,j===1?1:0]);
    mesh.push({points:ring===0?face:face.reverse(),surface});
  }
}
/* Transform every vertex of a freshly built part, e.g. to lay a solid on its side. */
function reshape(mesh,start,fn){
  for(let i=start;i<mesh.length;i++) mesh[i].points=mesh[i].points.map(([x,y,z,u,v])=>[...fn(x,y,z),u,v]);
}
function slab(mesh,surface,x,z,y,w,d){
  quad(mesh,surface,[[x-w/2,y,z-d/2],[x-w/2,y,z+d/2],[x+w/2,y,z+d/2],[x+w/2,y,z-d/2]],[[0,0],[0,d],[w,d],[w,0]]);
}
/* A flat panel facing +z (dir 1) or -z (dir -1): two triangles. */
function face(mesh,surface,x,y,z,w,h,dir){
  const l=x-w/2*dir, r=x+w/2*dir;
  quad(mesh,surface,[[l,y+h/2,z],[l,y-h/2,z],[r,y-h/2,z],[r,y+h/2,z]],[[0,0],[0,h],[w,h],[w,0]]);
}
/* Keycard reader: a dark box with a card slot, a small display and a status light, on a door frame's
   post. dir: +1 faces +z, -1 faces -z. lamp: the light's material (green opens, red refuses). */
function keyReader(mesh,x,y,z,dir,lamp){
  box(mesh,mat.dark,x,y,z,.17,.27,.05);
  const f=z+dir*.027;
  face(mesh,mat.edge,x,y-.005,f,.135,.235,dir);
  face(mesh,mat.visor,x,y+.055,f+dir*.003,.1,.06,dir);     /* display */
  face(mesh,mat.rubber,x,y-.035,f+dir*.003,.11,.022,dir);  /* card slot */
  if(lamp) face(mesh,lamp,x,y-.088,f+dir*.003,.045,.03,dir);
}
/* Door frame on camera: steel posts and lintel, a hazard strip, and a reader on the right post.
   The reader's light is green here; the shut door (movingDoor) covers it with a red one. */
function doorFrame(mesh,x,z,w=2.14,h=2.79){
  box(mesh,mat.dark,x,h/2+.02,z-.5,w+.16,h+.07,.12);
  box(mesh,mat.steel,x-w/2-.12,h/2,z,.22,h,.42);
  box(mesh,mat.steel,x+w/2+.12,h/2,z,.22,h,.42);
  box(mesh,mat.steel,x,h,z,w+.43,.20,.42);
  box(mesh,mat.edge,x,h+.025,z+.23,w+.39,.035,.025);
  box(mesh,mat.hazard,x,.018,z+.34,w+.41,.03,.22);
  keyReader(mesh,x+w/2+.12,1.3,z+.235,1,mat.green);
}
/* One leaf of a sliding door pair: the seam at x, reaching w/2 toward dir (-1 left, +1 right), centred on
   z, with the same face on both sides (the first-person game turns the left leaf round to make the right).
   Its trim stays within 5 cm of the centre so the leaf hides inside a 10 cm wall when it slides open.
   heavy: a containment door, dark with hazard bands. */
function doorLeaf(mesh,x,z,dir,heavy,w=2.14,h=2.69){
  const half=w/2, cx=x+dir*half/2, t=.08;
  box(mesh,heavy?mat.heavyDoor:mat.door,cx,h/2,z,half,h,t);
  for(const s of [-1,1]){
    const fz=z+s*(t/2+.004);
    face(mesh,mat.dark,x+dir*.02,h/2,fz,.04,h,s);                  /* the seam */
    face(mesh,mat.edge,x+dir*(half-.03),h/2,fz,.06,h,s);           /* the edge that slides into the wall */
    if(heavy){
      face(mesh,mat.hazard,cx,.55,fz,half-.12,.42,s);
      face(mesh,mat.hazard,cx,h-.3,fz,half-.12,.18,s);
      face(mesh,mat.steel,cx,h*.55,fz,half-.3,.05,s);
      face(mesh,mat.steel,cx,h*.55+.5,fz,half-.3,.05,s);
    } else {
      face(mesh,mat.steel,cx,.16,fz,half-.12,.3,s);                 /* kick plate */
      for(const y of [h*.4,h*.72]) face(mesh,mat.dark,cx,y,fz,half-.16,.025,s); /* grooves */
    }
  }
}
/* A shut door pair as the cameras see it, with the red light that covers the frame's green one. */
function movingDoor(x,z,heavy=false,w=2.14,h=2.69){
  const mesh=[];
  doorLeaf(mesh,x,z,-1,heavy,w,h);
  doorLeaf(mesh,x,z,1,heavy,w,h);
  keyReaderLamp(mesh,x+w/2+.12,1.3,z-.145+.235,mat.red);
  return mesh;
}
function keyReaderLamp(mesh,x,y,z,lamp){ face(mesh,lamp,x,y-.088,z+.034,.045,.03,1); }
function crate(mesh,x,y,z,size){
  box(mesh,mat.panel,x,y+size*.43,z,size,.86*size,size*.81);
  box(mesh,mat.steel,x,y+size*.84,z,size+.06,.1,size*.84);
  for(const offset of [-.37,.37]) box(mesh,mat.dark,x+offset*size,y+size*.43,z+size*.409,.07,size*.82,.032);
  box(mesh,mat.patch,x+.18*size,y+.62*size,z+size*.427,.22*size,.10*size,.012);
}
function consoleRack(mesh,x,z){
  box(mesh,mat.dark,x,1.23,z,.70,2.46,.67);
  box(mesh,mat.steel,x,1.27,z+.344,.59,2.24,.03);
  for(let n=0;n<6;n++){
    const y=.42+n*.29;
    box(mesh,mat.dark,x,y,z+.366,.49,.21,.032);
    box(mesh,n===2?mat.red:mat.green,x-.155,y+.016,z+.387,.085,.041,.025);
    box(mesh,mat.edge,x+.069,y-.013,z+.387,.17,.029,.027);
  }
}
function teslaColumn(mesh,x,z){
  box(mesh,mat.dark,x,.14,z,.92,.28,1.04);
  box(mesh,mat.hazard,x,.36,z,.68,.20,.72);
  box(mesh,mat.steel,x,1.57,z,.43,2.51,.51);
  for(let n=0;n<7;n++) solid(mesh,mat.dark,[[.61+n*.29,x,z,.66,.66],[.735+n*.29,x,z,.66,.66]]);
  solid(mesh,mat.steel,[[2.68,x,z,.77,.77],[2.87,x,z,.66,.66],[2.93,x,z,.42,.42]]);
  box(mesh,mat.blue,x,1.51,z+.355,.117,1.75,.06);
}
function lightFixture(mesh,x,z,tone,y=3.48){
  box(mesh,mat.dark,x,y,z,1.44,.11,.43);
  box(mesh,tone,x,y-.064,z,1.20,.026,.25);
}
function bars(mesh,x,z,w){
  box(mesh,mat.dark,x,.20,z,w,.08,.08);
  box(mesh,mat.dark,x,2.46,z,w,.08,.08);
  for(let i=0;i<8;i++) box(mesh,mat.steel,x-w*.47+i*w*.134,1.34,z,.065,2.28,.073);
}
function gurney(mesh,x,z){
  box(mesh,mat.steel,x,.74,z,.86,.08,1.9);
  box(mesh,mat.sheet,x,.84,z+.08,.8,.12,1.7);
  box(mesh,mat.sheet,x,.93,z-.68,.55,.1,.3);
  for(const dx of [-.36,.36]) for(const dz of [-.84,.84]) box(mesh,mat.dark,x+dx,.36,z+dz,.05,.72,.05);
}
function drip(mesh,x,z){
  solid(mesh,mat.edge,[[0,x,z,.04,.04],[1.9,x,z,.04,.04]],4);
  box(mesh,mat.green,x+.1,1.72,z,.14,.22,.06);
}
function duct(mesh,x,y,z,w,h,d){
  box(mesh,mat.steel,x,y,z,w,h,d);
  const n=Math.max(1,Math.round(Math.max(w,d)/1.2));
  for(let i=0;i<n;i++){
    const t=(i+.5)/n-.5;
    if(d>w) box(mesh,mat.dark,x,y,z+t*d,w+.04,h+.04,.06);
    else box(mesh,mat.dark,x+t*w,y,z,.06,h+.04,d+.04);
  }
}
function tank(mesh,x,z,r,h,fill){
  solid(mesh,mat.dark,[[0,x,z,r*2+.3,r*2+.3],[.3,x,z,r*2+.3,r*2+.3]],10);
  solid(mesh,fill,[[.3,x,z,r*2,r*2],[h,x,z,r*2,r*2]],10);
  solid(mesh,mat.dark,[[h,x,z,r*2+.2,r*2+.2],[h+.25,x,z,r*2+.2,r*2+.2],[h+.45,x,z,.3,.3]],10);
}
const roomSpecs=[
  {eye:[-1.23,2.79,8.02],yaw:.15,pitch:-.17,w:3.35,wall:mat.wallWarm,inner:mat.panel,sun:[1.65,3.28,-.3],point:[-1.7,2,-4],doorX:1.55,doorZ:-4.72},
  {eye:[-1.12,2.94,8.63],yaw:.13,pitch:-.15,w:2.93,wall:mat.wallBlue,inner:mat.dark,sun:[-.9,3.35,1.7],point:[1.5,2,-4.5],doorX:.45,doorZ:-5.57},
  {eye:[1.07,2.89,8.43],yaw:-.18,pitch:-.18,w:3.55,wall:mat.wallBlue,inner:mat.dark,sun:[-.8,3.3,.9],point:[1.7,2,-2],doorX:-.37,doorZ:-5.67},
  {eye:[-.77,2.85,8.22],yaw:.105,pitch:-.17,w:3.91,wall:mat.wall,inner:mat.panel,sun:[-.3,3.25,1.1],point:[1.7,2.5,-3.5],doorX:.27,doorZ:-5.76},
  {eye:[.85,2.83,8.27],yaw:-.08,pitch:-.17,w:3.54,wall:mat.wallWarm,inner:mat.desk,sun:[-.3,3.3,1.18],point:[-1.8,2.0,-4],doorX:-.97,doorZ:-5.45},
  {eye:[.55,2.86,8.45],yaw:-.09,pitch:-.158,w:3.34,wall:mat.wallBlue,inner:mat.dark,sun:[.9,3.32,1.9],point:[-.9,2.7,-4.3],doorX:.17,doorZ:-5.20},
  {eye:[1.02,2.86,8.3],yaw:-.14,pitch:-.17,w:3.3,wall:mat.wallWarm,inner:mat.panel,sun:[.6,3.3,1.2],point:[-1.6,2.2,-3.6],doorX:-.6,doorZ:-5.3},
  {eye:[-1.0,2.9,8.4],yaw:.12,pitch:-.16,w:3.6,wall:mat.wallPale,inner:mat.panel,sun:[.4,3.3,.6],point:[1.8,2.4,-3.2],doorX:.9,doorZ:-5.5},
  {eye:[.3,2.82,8.6],yaw:-.03,pitch:-.15,w:2.5,wall:mat.wallBlue,inner:mat.dark,sun:[0,3.3,2.2],point:[0,2.4,-4.8],doorX:0,doorZ:-6.2},
  {eye:[-.9,2.95,8.2],yaw:.1,pitch:-.19,w:3.8,wall:mat.lead,inner:mat.dark,sun:[1.2,3.3,.4],point:[-1.2,2.1,-3],doorX:1.2,doorZ:-5.6},
  {eye:[.8,2.8,8.3],yaw:-.1,pitch:-.17,w:3.0,wall:mat.steel,inner:mat.dark,sun:[-.6,3.25,.8],point:[1,2,-4],doorX:-.5,doorZ:-5.3},
  {eye:[-.8,2.85,8.3],yaw:.1,pitch:-.17,w:3.5,wall:mat.wallBlue,inner:mat.panel,sun:[.2,3.3,1],point:[1.6,2.2,-3.6],doorX:1.1,doorZ:-5.4}
];
/* Doors that are always shut on camera: cell doors and the lift. */
const SHUT_ROOMS=[0,5,6,9,11];
function buildRoom(room){
  const spec=roomSpecs[room], {w,sun,doorX,doorZ}=spec, mesh=[];
  const back=doorZ-.36, front=10.2, depth=front-back, midpoint=(front+back)*.5, opening=1.13;
  box(mesh,mat.floor,0,-.065,midpoint,w*2+.1,.13,depth);
  box(mesh,mat.ceiling,0,3.68,midpoint,w*2,.24,depth);
  for(const x of [-w,w]){
    box(mesh,spec.wall,x,1.8,midpoint,.18,3.6,depth);
    box(mesh,spec.inner,x*.978,.62,midpoint,.16,1.18,depth);
    box(mesh,mat.dark,x*.952,1.21,midpoint,.084,.05,depth);
    box(mesh,mat.steel,x*.951,2.79,midpoint,.11,.095,depth);
    for(const z of [-3.8,-.2,3.42,6.5]) box(mesh,mat.dark,x*.963,1.82,z,.22,3.62,.24);
  }
  const left=doorX-opening, right=doorX+opening;
  box(mesh,spec.wall,(left-w)/2,1.80,back,left+w,3.61,.18);
  box(mesh,spec.wall,(right+w)/2,1.80,back,w-right,3.61,.18);
  box(mesh,spec.wall,doorX,3.32,back,2.26,.58,.18);
  box(mesh,mat.dark,doorX,1.4,back-1.2,2.4,2.9,.1);
  doorFrame(mesh,doorX,doorZ);
  panel(mesh,roomSigns[room],doorX,3.105,back+.105,1.15,.445,1,1);
  lightFixture(mesh,sun[0],sun[2],mat.light);
  lightFixture(mesh,doorX,doorZ+1.28,room===2||room===5||room===10?mat.blue:room===9||room===6?mat.red:mat.light);
  slab(mesh,mat.hazard,-w+.49,midpoint,.006,.09,depth-.3);
  slab(mesh,mat.hazard,w-.49,midpoint,.006,.09,depth-.3);
  switch(room){
    case 0:
      bars(mesh,-2.30,-4.08,1.57);
      box(mesh,mat.steel,-2.22,.39,-.96,1.56,.13,.54);
      box(mesh,mat.dark,-2.65,.18,-.96,.18,.30,.44);
      box(mesh,mat.dark,-1.77,.18,-.96,.18,.30,.44);
      box(mesh,mat.red,-1.49,2.85,-4.11,.23,.14,.13);
      break;
    case 1:
      crate(mesh,1.84,0,.20,.9);
      crate(mesh,2.18,0,-.84,.76);
      box(mesh,mat.steel,-1.85,2.58,-3.05,.46,.36,.26);
      box(mesh,mat.red,-1.85,2.58,-2.89,.19,.091,.06);
      break;
    case 2:
      for(let i=0;i<4;i++) consoleRack(mesh,-2.30+i*.74,-3.88);
      for(const z of [-1.1,.06,1.22]) consoleRack(mesh,2.65,z);
      box(mesh,mat.steel,-1.20,3.35,-2.40,3.5,.18,.42);
      break;
    case 3:
      for(const x of [-1.67,1.72]) teslaColumn(mesh,x,-1.3);
      slab(mesh,mat.hazard,0,-.42,.012,4.77,.25);
      slab(mesh,mat.hazard,0,-2.18,.018,4.77,.25);
      panel(mesh,roomSigns[3],-2.54,2.1,doorZ+.06,1.34,.81,1,1);
      for(const x of [-2.86,2.83]){
        box(mesh,mat.dark,x,2.79,doorZ+.21,.40,.23,.19);
        box(mesh,mat.red,x,2.79,doorZ+.33,.30,.13,.06);
      }
      for(const x of [-1.67,1.72]) box(mesh,mat.dark,x,3.34,-2.74,.14,.22,3.18);
      break;
    case 4:
      bars(mesh,1.90,-2.91,1.93);
      crate(mesh,2.38,0,.9,1.05);
      crate(mesh,2.52,.90,.9,.60);
      box(mesh,mat.desk,-2.65,.44,-.4,.61,.17,2.91);
      for(const z of [-1.53,.78]) box(mesh,mat.dark,-2.65,.21,z,.46,.39,.2);
      box(mesh,mat.grate,-2.0,3.5,-2.6,.9,.05,.9);
      break;
    case 5:
      box(mesh,mat.steel,-1.77,1.94,doorZ+.14,.48,.91,.19);
      box(mesh,mat.green,-1.77,2.13,doorZ+.25,.31,.16,.034);
      for(let i=0;i<3;i++) box(mesh,mat.dark,-1.77,1.94-i*.13,doorZ+.25,.23,.052,.051);
      for(const x of [-2.33,2.33]){
        box(mesh,mat.green,x,1.38,doorZ+.22,.17,1.63,.11);
        box(mesh,mat.dark,x,.38,doorZ+.37,.36,.25,.42);
      }
      slab(mesh,mat.hazard,doorX,doorZ+1,.018,3.46,.27);
      break;
    case 6:
      bars(mesh,1.7,-3.2,2.2);
      box(mesh,mat.desk,-2.2,.78,-2.6,1.4,.08,.8);
      for(const dx of [-.6,.6]) box(mesh,mat.dark,-2.2+dx,.38,-2.6,.06,.76,.7);
      for(let i=0;i<5;i++) box(mesh,i%2?mat.document:mat.robe,-2.7+i*.18,.98,-2.75,.14,.32,.4);
      box(mesh,mat.dark,-2.9,1.6,-.6,.5,3.0,1.6);
      for(let i=0;i<4;i++) box(mesh,mat.steel,-2.62,.5+i*.62,-.6,.06,.04,1.5);
      for(let i=0;i<4;i++) solid(mesh,mat.green,[[.56+i%2*.62,-2.65,-1+i*.25,.16,.16],[.8+i%2*.62,-2.65,-1+i*.25,.16,.16]],6);
      box(mesh,mat.red,2.8,2.9,-4.6,.22,.14,.1);
      break;
    case 7:
      gurney(mesh,-2.0,-2.4);
      gurney(mesh,-2.0,.6);
      drip(mesh,-1.2,-1.6);
      box(mesh,mat.wallPale,2.85,1.1,-2.4,.6,2.2,1.6);
      box(mesh,mat.red,2.54,1.75,-2.4,.04,.36,.12);
      box(mesh,mat.red,2.54,1.75,-2.4,.04,.12,.36);
      box(mesh,mat.sheet,1.6,1.6,1.4,.05,2.8,2.2);
      box(mesh,mat.steel,1.6,3.05,1.4,.08,.06,2.4);
      break;
    case 8:
      for(const x of [-1.9,1.9]) box(mesh,mat.steel,x,3.2,0,.22,.22,14);
      box(mesh,mat.dark,-.8,3.38,0,.14,.14,14);
      box(mesh,mat.desk,2.1,.42,1.5,.5,.1,2.2);
      for(const z of [.6,2.4]) box(mesh,mat.dark,2.1,.2,z,.4,.4,.1);
      box(mesh,mat.amber,-2.36,2.2,-2,.1,.2,.2);
      box(mesh,mat.amber,-2.36,2.2,2,.1,.2,.2);
      slab(mesh,mat.hazard,0,doorZ+.9,.015,2.6,.3);
      break;
    case 9:
      tank(mesh,-.2,-2.2,1.05,2.6,mat.dark);
      for(let i=0;i<4;i++) box(mesh,mat.hazard,-.2+Math.cos(i*1.57)*1.3,.02,-2.2+Math.sin(i*1.57)*1.3,.4,.04,.4);
      box(mesh,mat.grate,0,.01,1.2,5.6,.02,3.4);
      for(const x of [-3.2,3.2]) box(mesh,mat.lead,x,1.4,-1,.4,2.8,1);
      box(mesh,mat.red,-3.0,2.9,-4.7,.24,.14,.1);
      box(mesh,mat.red,3.0,2.9,-4.7,.24,.14,.1);
      break;
    case 10:
      duct(mesh,-2.3,2.9,0,1.0,.9,12);
      duct(mesh,2.4,.6,-1,.9,1.2,6);
      duct(mesh,0,3.25,-3.2,4.8,.5,.9);
      {
        const start=mesh.length;
        solid(mesh,mat.dark,[[0,-.2,-4.9,2.0,2.0],[.2,-.2,-4.9,2.0,2.0]],10);
        reshape(mesh,start,(x,y,z)=>[x,1.6-(z+4.9),-4.9+y]);
      }
      for(let i=0;i<4;i++){
        const start=mesh.length;
        box(mesh,mat.steel,-.2,1.6,-4.95,.14,1.7,.05);
        const a=i*Math.PI/4+.4;
        reshape(mesh,start,(x,y,z)=>{const dx=x+.2,dy=y-1.6;return [-.2+dx*Math.cos(a)-dy*Math.sin(a),1.6+dx*Math.sin(a)+dy*Math.cos(a),z];});
      }
      box(mesh,mat.grate,1.5,.01,1,2.4,.02,4);
      break;
    case 11:
      box(mesh,mat.steel,-2.4,.9,-1.6,1.0,.08,3.2);
      box(mesh,mat.dark,-2.4,.45,-1.6,.9,.9,3.0);
      for(let i=0;i<6;i++) solid(mesh,i%3?mat.green:mat.toxic,[[.94,-2.55+(i%2)*.3,-2.8+i*.45,.12,.12],[1.18,-2.55+(i%2)*.3,-2.8+i*.45,.12,.12]],6);
      tank(mesh,1.9,-3.4,.65,2.3,mat.toxic);
      tank(mesh,2.5,-1.3,.45,1.8,mat.green);
      panel(mesh,roomSigns[11],-1.6,2.2,doorZ+.06,1.2,1.0,1,1);
      solid(mesh,mat.edge,[[2.3,.6,1.6,.06,.06],[3.5,.6,1.6,.06,.06]],4);
      box(mesh,mat.steel,.6,2.3,1.6,.5,.05,.5);
      break;
  }
  const shut=movingDoor(doorX,doorZ+.145,room===0||room===6||room===9||room===11);
  return {...spec,mesh,shut};
}
const cctv=roomSpecs.map((_,index)=>buildRoom(index));

/* The booth: window wall ahead, a door on the right wall, a vent on the left wall. */
const BOOTH_DOOR={z:-1.25,w:1.25,h:2.45}, BOOTH_VENT={z:.4,y:2.3,w:.95,h:.62};
function wallWithHole(mesh,surface,x,zMin,zMax,holeZ,holeW,holeY0,holeY1,height,thick){
  const z0=holeZ-holeW/2, z1=holeZ+holeW/2;
  box(mesh,surface,x,height/2,(zMin+z0)/2,thick,height,z0-zMin);
  box(mesh,surface,x,height/2,(z1+zMax)/2,thick,height,zMax-z1);
  if(holeY0>0) box(mesh,surface,x,holeY0/2,holeZ,thick,holeY0,holeW);
  box(mesh,surface,x,(holeY1+height)/2,holeZ,thick,height-holeY1,holeW);
}
function buildOffice(){
  const mesh=[], w=3.40, z=-3.36, zMin=-4.1, zMax=6.12;
  box(mesh,mat.floor,0,-.065,1,7,.13,10.25);
  box(mesh,mat.ceiling,0,3.57,1,7,.18,10.25);
  wallWithHole(mesh,mat.wallBlue,w,zMin,zMax,BOOTH_DOOR.z,BOOTH_DOOR.w,0,BOOTH_DOOR.h,3.48,.22);
  wallWithHole(mesh,mat.wallBlue,-w,zMin,zMax,BOOTH_VENT.z,BOOTH_VENT.w,BOOTH_VENT.y-BOOTH_VENT.h/2,BOOTH_VENT.y+BOOTH_VENT.h/2,3.48,.22);
  for(const x of [-w,w]){
    box(mesh,mat.dark,x*.967,.65,2.75,.18,1.30,6.7);
    box(mesh,mat.steel,x*.958,2.95,1,.13,.085,10.25);
  }
  /* door frame, corridor beyond, vent frame and duct beyond */
  box(mesh,mat.steel,w-.13,BOOTH_DOOR.h/2,BOOTH_DOOR.z-BOOTH_DOOR.w/2-.08,.06,BOOTH_DOOR.h,.14);
  box(mesh,mat.steel,w-.13,BOOTH_DOOR.h/2,BOOTH_DOOR.z+BOOTH_DOOR.w/2+.08,.06,BOOTH_DOOR.h,.14);
  box(mesh,mat.steel,w-.13,BOOTH_DOOR.h+.07,BOOTH_DOOR.z,.06,.14,BOOTH_DOOR.w+.3);
  box(mesh,mat.hazard,w-.3,.012,BOOTH_DOOR.z,.4,.02,BOOTH_DOOR.w);
  box(mesh,mat.dark,w+1.6,1.4,BOOTH_DOOR.z,.1,2.8,3);
  box(mesh,mat.floor,w+.8,-.06,BOOTH_DOOR.z,1.6,.12,3);
  box(mesh,mat.wallBlue,w+.8,1.4,BOOTH_DOOR.z-1.5,1.6,2.8,.1);
  box(mesh,mat.wallBlue,w+.8,1.4,BOOTH_DOOR.z+1.5,1.6,2.8,.1);
  box(mesh,mat.light,w+.8,2.85,BOOTH_DOOR.z,.5,.04,.3);
  const v=BOOTH_VENT;
  box(mesh,mat.steel,-w+.13,v.y+v.h/2+.04,v.z,.06,.08,v.w+.16);
  box(mesh,mat.steel,-w+.13,v.y-v.h/2-.04,v.z,.06,.08,v.w+.16);
  box(mesh,mat.steel,-w+.13,v.y,v.z-v.w/2-.04,.06,v.h,.08);
  box(mesh,mat.steel,-w+.13,v.y,v.z+v.w/2+.04,.06,v.h,.08);
  box(mesh,mat.dark,-w-.8,v.y+v.h/2+.03,v.z,1.4,.06,v.w);
  box(mesh,mat.dark,-w-.8,v.y-v.h/2-.03,v.z,1.4,.06,v.w);
  box(mesh,mat.dark,-w-.8,v.y,v.z-v.w/2-.03,1.4,v.h,.06);
  box(mesh,mat.dark,-w-.8,v.y,v.z+v.w/2+.03,1.4,v.h,.06);
  box(mesh,mat.dark,-w-1.5,v.y,v.z,.05,v.h,v.w);
  /* window wall */
  box(mesh,mat.wallBlue,0,.63,z,6.7,1.26,.2);
  box(mesh,mat.wallBlue,0,3.13,z,6.7,.70,.2);
  for(const x of [-3.16,0,3.16]) box(mesh,mat.wallBlue,x,1.99,z,x===0?.49:.34,1.54,.21);
  box(mesh,mat.steel,0,1.29,z+.09,6.62,.10,.35);
  box(mesh,mat.dark,0,2.75,z+.09,6.62,.16,.32);
  box(mesh,mat.dark,0,1.98,z-1.94,6.68,1.58,.16);
  for(const x of [-2.37,2.41]){
    box(mesh,mat.panel,x,1.95,z-1.76,.95,1.36,.17);
    box(mesh,mat.dark,x,1.95,z-1.64,.74,1.18,.11);
    box(mesh,mat.amber,x,2.48,z-1.56,.40,.074,.049);
  }
  lightFixture(mesh,-1.12,-1.30,mat.light,3.37);
  box(mesh,mat.steel,0,2.86,z+.18,6.60,.095,.12);
  panel(mesh,roomSigns[12],0,2.43,z+.115,.75,.42,1,1);
  /* desk and console */
  box(mesh,mat.desk,0,.94,-.76,5.39,.141,1.54);
  box(mesh,mat.edge,0,.925,.019,5.45,.081,.038);
  box(mesh,mat.steel,-2.03,.46,-.66,.94,.84,1.10);
  box(mesh,mat.steel,2.07,.46,-.66,.94,.84,1.10);
  box(mesh,mat.dark,0,.52,-1.35,3.34,.65,.18);
  box(mesh,mat.dark,.36,1.075,-.80,1.12,.123,.62);
  box(mesh,mat.dark,.36,1.53,-.83,1.64,.96,.74);
  box(mesh,mat.steel,.36,1.53,-.433,1.62,.94,.075);
  box(mesh,mat.dark,.36,1.54,-.389,1.43,.77,.035);
  panel(mesh,mat.monitor,.36,1.55,-.366,1.31,.66,1,1);
  box(mesh,mat.green,1.055,1.157,-.373,.079,.045,.036);
  box(mesh,mat.rubber,.37,1.018,-.12,1.12,.040,.29);
  for(let row=0;row<3;row++) for(let i=0;i<10;i++) box(mesh,mat.edge,-.104+i*.103,1.045,-.19+row*.056,.071,.019,.036);
  box(mesh,mat.dark,-1.48,1.10,-.56,.67,.175,.46);
  for(let i=0;i<3;i++) box(mesh,i===1?mat.red:mat.amber,-1.69+i*.165,1.20,-.49,.08,.04,.078);
  box(mesh,mat.steel,-1.51,1.36,-.61,.073,.31,.066);
  box(mesh,mat.dark,-1.51,1.54,-.61,.20,.09,.10);
  slab(mesh,mat.document,-.89,-.12,1.018,.58,.31);
  for(let i=0;i<5;i++) slab(mesh,mat.desk,-.89,-.21+i*.041,1.021,.43,.016);
  solid(mesh,mat.steel,[[1.009,1.59,-.08,.22,.22],[1.24,1.59,-.08,.25,.25]]);
  box(mesh,mat.dark,2.07,1.19,-1.05,.53,.36,.48);
  box(mesh,mat.red,2.07,1.23,-.801,.245,.10,.025);
  /* side switch panels for door and vent */
  box(mesh,mat.dark,w-.16,1.5,-2.35,.06,.5,.35);
  box(mesh,mat.amber,w-.2,1.58,-2.35,.03,.1,.16);
  box(mesh,mat.dark,-w+.16,1.5,-2.5,.06,.5,.35);
  box(mesh,mat.blue,-w+.2,1.58,-2.5,.03,.1,.16);
  /* the door slab and the vent shutter, drawn while sealed */
  const doorShut=[], ventShut=[];
  box(doorShut,mat.steel,w+.02,BOOTH_DOOR.h/2,BOOTH_DOOR.z,.12,BOOTH_DOOR.h,BOOTH_DOOR.w);
  for(let n=1;n<6;n++) box(doorShut,mat.dark,w-.05,n*BOOTH_DOOR.h/6,BOOTH_DOOR.z,.03,.03,BOOTH_DOOR.w);
  box(doorShut,mat.hazard,w-.06,.5,BOOTH_DOOR.z,.03,.28,BOOTH_DOOR.w);
  box(doorShut,mat.visor,w-.06,1.75,BOOTH_DOOR.z,.03,.36,.42);
  box(ventShut,mat.steel,-w-.02,v.y,v.z,.08,v.h,v.w);
  for(let n=1;n<5;n++) box(ventShut,mat.dark,-w+.03,v.y-v.h/2+n*v.h/5,v.z,.03,.03,v.w);
  const ventGrille=[];
  for(let n=0;n<5;n++) box(ventGrille,mat.grate,-w+.06,v.y,v.z-v.w/2+.1+n*v.w/5.4,.03,v.h,.04);
  return {mesh,doorShut,ventShut,ventGrille,eye:[.04,1.86,2.48],yaw:0,pitch:-.09,sun:[-1.12,3.20,-1.30],point:[.37,1.55,-.02]};
}
const office3D=buildOffice();

/* Actors: a body plus pivoting limbs. Legs swing in alternating pairs. */
function limbs(uniform,hands,boots,guard){
  const legs=[], arms=[];
  for(const side of [-1,1]){
    const leg=[], arm=[];
    box(leg,uniform,0,-.343,0,.223,.69,.231);
    box(leg,boots,0,-.763,.057,.24,.17,.325);
    if(guard) box(leg,mat.dark,0,-.41,.118,.185,.18,.080);
    box(arm,uniform,0,-.238,0,.177,.473,.196);
    box(arm,hands,0,-.487,.009,.144,.11,.151);
    legs.push({faces:leg,x:side*.153,y:.841,z:0});
    arms.push({faces:arm,x:side*.354,y:1.405,z:0});
  }
  return {legs,arms};
}
function model(type){
  const body=[];
  if(type==="machine914"){
    /* SCP-914 cut from SCP - Containment Breach's machine room (CC BY-SA 3.0) by tools/import_models.py. */
    for(const t of IMPORTED.scp914.triangles)
      body.push({points:t.p.map((q,i)=>[q[0],q[1],q[2],t.uv[i][0],t.uv[i][1]]),surface:imported.scp914});
    return {body,legs:[],arms:[]};
  }
  if(type==="scp"){
    /* SCP-173 from SCP - Containment Breach (CC BY-SA 3.0), decimated by tools/import_models.py. */
    for(const t of IMPORTED.scp173.triangles)
      body.push({points:t.p.map((q,i)=>[q[0],q[1],q[2],t.uv[i][0],t.uv[i][1]]),surface:imported.scp173});
    return {body,legs:[],arms:[]};
  }
  if(type==="doctor"){
    solid(body,mat.robe,[[0,0,0,.95,.8],[.5,0,0,.78,.62],[1.2,0,0,.56,.42],[1.5,0,0,.62,.44],[1.62,0,0,.34,.32]],9);
    solid(body,mat.robe,[[1.62,0,0,.26,.26],[1.7,0,.02,.34,.32]],8);
    solid(body,mat.mask,[[1.62,0,.02,.3,.3],[1.8,0,.04,.32,.32],[1.95,0,.02,.27,.27]],8);
    const beak=body.length;
    solid(body,mat.mask,[[1.74,0,.1,.16,.2],[1.75,0,.2,.13,.16],[1.73,0,.36,.06,.08],[1.7,0,.42,.02,.03]],6);
    reshape(body,beak,(x,y,z)=>[x,y-(z>.12?(z-.12)*.55:0),z]);
    box(body,mat.dark,-.075,1.85,.155,.07,.05,.04);
    box(body,mat.dark,.075,1.85,.155,.07,.05,.04);
    solid(body,mat.robe,[[1.94,0,0,.7,.66],[1.98,0,0,.7,.66],[2.0,0,0,.34,.34],[2.24,0,0,.32,.32],[2.26,0,0,.2,.2]],10);
    box(body,mat.desk,.25,1.0,.24,.22,.18,.12);
    const arms=[];
    for(const side of [-1,1]){
      const arm=[];
      box(arm,mat.robe,0,-.3,0,.2,.6,.22);
      box(arm,mat.rubber,0,-.65,.02,.14,.13,.15);
      arms.push({faces:arm,x:side*.36,y:1.48,z:0});
    }
    return {body,legs:[],arms};
  }
  if(type==="hound"){
    const legs=[];
    solid(body,mat.flesh,[[-.9,0,.95,.36,.32],[-.4,0,1.0,.62,.5],[.3,0,1.05,.7,.56],[.8,0,1.02,.5,.44],[1.05,0,1.0,.3,.3]],8);
    reshape(body,0,(x,y,z)=>[-x,z,y]);
    let start=body.length;
    solid(body,mat.flesh,[[1.0,0,1.0,.28,.24],[1.35,0,.96,.34,.3],[1.75,0,.9,.18,.16]],7);
    reshape(body,start,(x,y,z)=>[-x,z,y]);
    start=body.length;
    solid(body,mat.flesh,[[1.3,0,.84,.3,.08],[1.76,0,.8,.14,.05]],6);
    reshape(body,start,(x,y,z)=>[-x,z,y]);
    for(let i=0;i<5;i++){box(body,mat.teeth,-.1+i*.05,.95,1.4+i*.06,.03,.07,.03);box(body,mat.teeth,.1-i*.05,.95,1.4+i*.06,.03,.07,.03);}
    box(body,mat.glow,0,.9,1.62,.12,.04,.08);
    start=body.length;
    solid(body,mat.flesh,[[-.9,0,.95,.18,.14],[-1.6,0,.85,.06,.06]],6);
    reshape(body,start,(x,y,z)=>[-x,z,y]);
    for(const [x,z] of [[-.26,.75],[.26,.75],[-.24,-.6],[.24,-.6]]){
      const leg=[];
      box(leg,mat.flesh,0,-.32,0,.13,.66,.15);
      box(leg,mat.flesh,0,-.72,.12,.11,.22,.34);
      legs.push({faces:leg,x,y:.95,z});
    }
    return {body,legs,arms:[]};
  }
  if(type==="old"){
    solid(body,mat.oldskin,[[.81,0,0,.44,.3],[1.25,0,.05,.5,.36],[1.4,0,.12,.46,.32]],8);
    reshape(body,0,(x,y,z)=>[x,y,z+(y-.8)*.25]);
    let start=body.length;
    solid(body,mat.oldskin,[[1.38,0,.22,.12,.13],[1.46,0,.3,.24,.26],[1.68,0,.32,.27,.28],[1.74,0,.3,.18,.2]],8);
    reshape(body,start,(x,y,z)=>[x,y-.04,z]);
    box(body,mat.dark,-.06,1.6,.45,.05,.04,.03);
    box(body,mat.dark,.06,1.6,.45,.05,.04,.03);
    box(body,mat.tar,0,1.52,.45,.12,.03,.03);
    box(body,mat.tar,0,.91,0,.48,.12,.32);
    const {legs,arms}=limbs(mat.oldskin,mat.tar,mat.tar,false);
    for(const arm of arms){arm.y=1.33;arm.z=.12;}
    return {body,legs,arms};
  }
  if(type==="vessel106"){
    /* SCP-106's sealed container (its article: a sealed, lead-lined vessel), tar seeping from the base */
    box(body,mat.lead,0,.1,0,1.5,.2,1.5);
    solid(body,mat.lead,[[.2,0,0,1.2,1.2],[2.3,0,0,1.2,1.2]],12);
    for(const y of [.7,1.9]) solid(body,mat.hazard,[[y,0,0,1.24,1.24],[y+.12,0,0,1.24,1.24]],12);
    solid(body,mat.dark,[[2.3,0,0,1.3,1.3],[2.45,0,0,1.3,1.3],[2.55,0,0,.5,.5]],12);
    box(body,mat.dark,0,1.45,.6,.42,.42,.06);
    box(body,mat.tar,0,1.45,.635,.3,.3,.02);
    box(body,mat.tar,.2,.012,.95,.9,.02,.55);
    box(body,mat.tar,-.35,.6,.6,.08,.8,.02);
    return {body,legs:[],arms:[]};
  }
  if(type==="sample008"){
    /* the SCP-008 sample: a sealed vial in a steel cage on a pedestal, biohazard band */
    box(body,mat.steel,0,.5,0,.7,1.0,.7);
    box(body,mat.hazard,0,.78,.355,.7,.14,.01);
    box(body,mat.dark,0,1.03,0,.6,.06,.6);
    for(const x of [-.24,.24]) for(const z of [-.24,.24]) box(body,mat.edge,x,1.33,z,.04,.56,.04);
    box(body,mat.dark,0,1.63,0,.56,.06,.56);
    solid(body,mat.toxic,[[1.06,0,0,.14,.14],[1.38,0,0,.14,.14],[1.44,0,0,.08,.08],[1.5,0,0,.08,.08]],8);
    solid(body,mat.red,[[1.5,0,0,.1,.1],[1.56,0,0,.1,.1]],8);
    return {body,legs:[],arms:[]};
  }
  if(type==="computer079"){
    /* SCP-079: an old microcomputer on a desk, its face on the CRT, cables to the wall */
    box(body,mat.desk,0,.74,0,1.3,.06,.7);
    for(const x of [-.58,.58]) for(const z of [-.28,.28]) box(body,mat.dark,x,.36,z,.06,.72,.06);
    box(body,mat.document,0,1.0,-.05,.56,.46,.46);
    box(body,mat.dark,0,1.0,.185,.46,.36,.02);
    panel(body,mat.face079,0,1.0,.197,.4,.3);
    box(body,mat.document,0,.81,.24,.62,.08,.22);
    for(let i=0;i<6;i++) box(body,mat.dark,-.22+i*.088,.86,.24,.06,.02,.14);
    box(body,mat.dark,.3,.4,-.33,.05,.8,.05);
    box(body,mat.dark,-.3,.4,-.33,.05,.8,.05);
    return {body,legs:[],arms:[]};
  }
  if(type==="score012"){
    /* SCP-012: the score in its iron-shielded box, hung on chains away from every surface */
    for(const x of [-.32,.32]) box(body,mat.dark,x,2.75,0,.04,1.3,.04);
    box(body,mat.lead,0,1.62,-.18,.8,1.0,.05);
    box(body,mat.lead,-.38,1.62,0,.05,1.0,.4);
    box(body,mat.lead,.38,1.62,0,.05,1.0,.4);
    box(body,mat.lead,0,2.1,0,.8,.05,.4);
    box(body,mat.lead,0,1.14,0,.8,.05,.4);
    panel(body,mat.score012,0,1.62,-.15,.5,.66);
    box(body,mat.red,.1,1.24,-.14,.03,.14,.01);
    return {body,legs:[],arms:[]};
  }
  if(type==="mask035"){
    /* SCP-035: the porcelain mask in its sealed glass case (frame and lid), on a lead pedestal */
    box(body,mat.lead,0,.5,0,.7,1.0,.7);
    box(body,mat.dark,0,1.02,0,.64,.04,.64);
    for(const x of [-.3,.3]) for(const z of [-.3,.3]) box(body,mat.edge,x,1.34,z,.03,.6,.03);
    box(body,mat.edge,0,1.65,0,.64,.03,.64);
    solid(body,mat.blue,[[1.64,0,0,.6,.6],[1.66,0,0,.6,.6]],4);
    const start=body.length;
    solid(body,mat.mask035,[[1.08,0,0,.16,.07],[1.18,0,.005,.26,.09],[1.34,0,.0,.27,.09],[1.46,0,-.01,.2,.08],[1.5,0,-.01,.1,.06]],10);
    reshape(body,start,(x,y,z)=>[x,y,z+(y-1.08)*.12]);
    for(const x of [-.065,.065]) box(body,mat.dark,x,1.33,.06,.06,.035,.02);
    box(body,mat.dark,0,1.19,.05,.11,.025,.02);
    for(const x of [-.05,.05]) box(body,mat.dark,x,1.205,.05,.03,.02,.02);
    for(const x of [-.07,.07]) box(body,mat.tar,x,1.25,.055,.015,.11,.01);
    return {body,legs:[],arms:[]};
  }
  return human(type,body);
}
/* A rifle held at low ready across the right hip, muzzle forward. */
function rifle(mesh){
  box(mesh,mat.gun,.2,1.08,.28,.075,.11,.62);
  box(mesh,mat.gun,.2,1.12,.66,.035,.035,.22);
  box(mesh,mat.gun,.2,.98,.33,.06,.16,.08);
  box(mesh,mat.gun,.2,1.04,-.06,.07,.16,.16);
  box(mesh,mat.dark,.2,1.17,.2,.05,.05,.16);
}
function head(mesh,skin,hair){
  solid(mesh,skin,[[1.48,0,0,.14,.16],[1.56,0,.01,.29,.27],[1.78,0,.006,.32,.28],[1.83,0,-.02,.24,.23]],8);
  if(hair) solid(mesh,hair,[[1.76,0,-.005,.316,.285],[1.84,0,-.018,.24,.238]],8);
}
function torso(mesh,cloth){
  solid(mesh,cloth,[[.81,0,0,.53,.36],[1.35,0,-.01,.66,.46],[1.51,0,-.02,.57,.37]],8);
}
function human(type,body){
  if(type==="mtf"){
    /* Mobile Task Force: white suit, black vest and straps, black helmet, yellow visor. */
    torso(body,mat.mtfWhite);
    box(body,mat.mtfBlack,0,.91,0,.56,.09,.38);
    box(body,mat.mtfBlack,0,1.22,.02,.6,.46,.44);
    for(const x of [-.15,0,.15]) box(body,mat.mtfBlack,x,1.08,.25,.1,.15,.06);
    box(body,mat.mtfBlack,-.2,1.25,.0,.07,.6,.48);
    box(body,mat.mtfBlack,.2,1.25,.0,.07,.6,.48);
    solid(body,mat.mtfWhite,[[1.48,0,0,.16,.17],[1.55,0,0,.22,.22]],8);
    solid(body,mat.mtfBlack,[[1.55,0,-.02,.34,.33],[1.7,0,-.02,.43,.41],[1.88,0,-.02,.37,.37],[1.94,0,-.03,.22,.22]],10);
    box(body,mat.mtfVisor,0,1.71,.17,.32,.12,.09);
    box(body,mat.mtfBlack,0,1.6,.17,.24,.06,.08);
    rifle(body);
    const {legs,arms}=limbs(mat.mtfWhite,mat.mtfBlack,mat.mtfBlack,true);
    return {body,legs,arms};
  }
  if(type==="ci"){
    /* Chaos Insurgency raider: olive fatigues, tan plate carrier, black balaclava. */
    torso(body,mat.olive);
    box(body,mat.dark,0,.91,0,.56,.08,.38);
    box(body,mat.tan,0,1.22,.03,.58,.42,.44);
    for(const x of [-.14,.14]) box(body,mat.olive,x,1.1,.27,.11,.13,.05);
    head(body,mat.mtfBlack,mat.olive);
    box(body,mat.skin,0,1.7,.15,.2,.05,.03);
    rifle(body);
    const {legs,arms}=limbs(mat.olive,mat.mtfBlack,mat.rubber,true);
    return {body,legs,arms};
  }
  if(type==="specialist"){
    /* Containment specialist: yellow hazmat suit and hood, dark face plate, air tank on the back, black rubber gloves and boots. */
    solid(body,mat.patch,[[.81,0,0,.56,.4],[1.35,0,-.01,.7,.5],[1.51,0,-.02,.6,.42]],8);
    box(body,mat.rubber,0,.91,0,.6,.08,.42);
    solid(body,mat.patch,[[1.48,0,0,.3,.3],[1.58,0,0,.4,.38],[1.8,0,-.01,.4,.38],[1.92,0,-.02,.26,.26]],8);
    box(body,mat.visor,0,1.71,.17,.3,.2,.06);
    box(body,mat.rubber,0,1.56,.19,.14,.08,.06);
    solid(body,mat.steel,[[.98,0,-.34,.18,.18],[1.42,0,-.34,.18,.18],[1.48,0,-.34,.08,.08]],6);
    box(body,mat.hazard,0,1.3,.255,.2,.1,.02);
    const {legs,arms}=limbs(mat.patch,mat.rubber,mat.rubber,false);
    return {body,legs,arms};
  }
  if(type==="researcher"||type==="host"){
    /* Lab coat to the knee over dark slacks; SCP-035's host wears the mask. */
    solid(body,mat.coat,[[.42,0,0,.62,.44],[.85,0,0,.58,.4],[1.35,0,-.01,.66,.46],[1.51,0,-.02,.57,.37]],8);
    box(body,mat.slacks,0,1.3,.2,.16,.38,.06);
    box(body,mat.document,.16,1.32,.215,.1,.07,.02);
    head(body,mat.skin,mat.dark);
    if(type==="host"){box(body,mat.mask035,0,1.68,.15,.27,.3,.06);box(body,mat.tar,0,1.62,.185,.12,.03,.02);}
    else box(body,mat.visor,0,1.7,.15,.24,.05,.03);
    const {legs,arms}=limbs(mat.slacks,mat.skin,mat.rubber,false);
    for(const arm of arms) for(const t of arm.faces) if(t.surface===mat.slacks) t.surface=mat.coat;
    return {body,legs,arms};
  }
  const guard=type==="guard", infected=type==="instance";
  const uniform=guard?mat.suit:infected?mat.stained:mat.orange;
  const skin=infected?mat.sick:mat.skin;
  torso(body,uniform);
  box(body,mat.dark,0,.91,0,.56,.08,.38);
  if(guard){
    box(body,mat.dark,0,1.24,.19,.47,.43,.13);
    for(const x of [-.14,0,.14]) box(body,mat.steel,x,1.14,.27,.085,.14,.047);
    solid(body,mat.suit,[[1.51,0,-.02,.30,.30],[1.65,0,-.02,.42,.39],[1.82,0,-.01,.33,.35]],8);
    box(body,mat.visor,0,1.65,.159,.31,.115,.104);
    box(body,mat.steel,.145,1.59,.14,.090,.11,.10);
    rifle(body);
  } else {
    head(body,skin,mat.dark);
    box(body,infected?mat.toxic:mat.patch,.135,1.35,.210,.132,.082,.018);
    if(infected){box(body,mat.toxic,-.06,1.68,.15,.05,.04,.03);box(body,mat.toxic,.06,1.68,.15,.05,.04,.03);}
  }
  const {legs,arms}=limbs(uniform,guard?mat.dark:skin,mat.rubber,guard);
  return {body,legs,arms};
}
const MODEL_ORDER=["scp","person","guard","doctor","hound","old","instance","researcher","mtf","ci","host","machine914","specialist",
  "vessel106","sample008","computer079","score012","mask035"];
const models=Object.fromEntries(MODEL_ORDER.map(type=>[type,model(type)]));
function puddle(){
  const mesh=[];
  solid(mesh,mat.tar,[[.012,0,0,1.6,1.1],[.02,0,0,1.5,1.0]],10);
  return mesh;
}
const tarPool=puddle();
/* Where actors stand in each room: [x,z] for SCP-173, the D-Class track, the security station and other anomalies. */
const actorMarks=[
  [[-.33,1.16],[-.96,.9],[1.26,1.7],[.9,-.6]],
  [[.29,.48],[-.87,1.3],[1.2,1.47],[-.4,-1.2]],
  [[-.49,.42],[-.86,1.15],[1.26,1.35],[.5,-.9]],
  [[.20,-.26],[-.87,1.22],[1.23,1.12],[-.6,-2.6]],
  [[.06,.19],[-.77,1.27],[1.13,1.12],[.4,-1.3]],
  [[.08,-.12],[-.87,.95],[1.12,1.39],[.9,-1.6]],
  [[0,0],[-.8,1.2],[1.2,1.4],[-.2,-1.0]],
  [[0,0],[0,1.4],[1.2,1.6],[-.2,-.6]],
  [[0,0],[-.6,1.4],[.9,1.8],[0,-2.4]],
  [[0,0],[-1.2,1.6],[1.3,1.8],[.9,-.2]],
  [[0,0],[-.4,1.6],[1.0,1.8],[.3,-1.6]],
  [[0,0],[-.2,1.4],[1.1,1.7],[.2,-1.4]]
];

/* ---------------------------------------------------------------- first person: walkable tiles
   Each room is an 8 m tile (x east, z south, centred on 0). The C side (shared/fp/bc_walk.c)
   builds floors, ceilings and walls from the room links, then adds these interiors. Props keep
   to the corners so a doorway can sit in the middle of any side; `solids` are their collision
   boxes [x0,z0,x1,z1]. Corridors (halls, teslas, checkpoints) take only their light, except the
   tesla gate, built for a north-south corridor and turned by the C side. */
function walkInterior(visual){
  const mesh=[], solids=[], solidBox=(x,z,w,d)=>solids.push([x-w/2,z-d/2,x+w/2,z+d/2]);
  const corners=[[-1,-1],[1,-1],[-1,1],[1,1]];
  const crates=(x,z)=>{crate(mesh,x,0,z,1.0);crate(mesh,x+(x<0?.75:-.75),0,z+.1,.7);crate(mesh,x,.86,z,.62);solidBox(x+(x<0?.35:-.35),z,1.8,1.1);};
  /* a rack in under 60 triangles, front toward +z before turning */
  const liteRack=(m,x,z)=>{box(m,mat.dark,x,1.23,z,.70,2.46,.67);box(m,mat.steel,x,1.27,z+.344,.59,2.24,.03);
    box(m,mat.green,x-.155,1.0,z+.37,.085,.9,.025);box(m,mat.red,x-.155,1.6,z+.37,.085,.05,.025);box(m,mat.edge,x+.08,1.27,z+.37,.17,1.8,.025);};
  const racks=(sx,sz)=>{for(let i=0;i<2;i++){const start=mesh.length,x=sx*3.55,z=sz*(2.3+i*.74);liteRack(mesh,0,0);
    reshape(mesh,start,(px,py,pz)=>[x-sx*pz,py,z+sx*px]);} solidBox(sx*3.55,sz*2.67,.75,1.5);};
  const rackAt=(x,z,yaw)=>{const start=mesh.length;liteRack(mesh,0,0);reshape(mesh,start,(px,py,pz)=>[x+px*Math.cos(yaw)+pz*Math.sin(yaw),py,z-px*Math.sin(yaw)+pz*Math.cos(yaw)]);solidBox(x,z,.8,.8);};
  const corridor=visual===1||visual===3||visual===8;
  lightFixture(mesh,0,0,visual===9||visual===6?mat.red:visual===10?mat.amber:mat.light,corridor?2.98:3.5);
  switch(visual){
    case 0: /* containment cell: observation console, crates, a drain grate */
      crates(-2.9,-3.0);
      rackAt(3.2,-3.25,0); rackAt(2.45,-3.25,0);
      box(mesh,mat.steel,-3.0,.45,3.1,1.6,.9,.9); solidBox(-3.0,3.1,1.6,.9);
      box(mesh,mat.red,3.85,2.9,3.0,.1,.14,.24);
      box(mesh,mat.grate,0,.012,0,1.4,.02,1.4);
      slab(mesh,mat.hazard,0,0,.006,3.2,.08); slab(mesh,mat.hazard,0,0,.007,.08,3.2);
      break;
    case 2: /* equipment room: racks, a desk with a monitor */
      racks(-1,-1); racks(1,-1); racks(1,1);
      box(mesh,mat.desk,-2.9,.76,2.9,1.6,.08,.8); for(const dx of [-.7,.7]) box(mesh,mat.dark,-2.9+dx,.38,2.9,.06,.76,.7);
      box(mesh,mat.dark,-2.9,1.12,3.1,.7,.45,.06); panel(mesh,mat.monitor,-2.9,1.12,3.065,.62,.38,1,1);
      solidBox(-2.9,2.9,1.6,.8);
      break;
    case 3: /* tesla gate across a north-south corridor */
      for(const x of [-1.3,1.3]){teslaColumn(mesh,x,0); solidBox(x,0,.8,.9);}
      slab(mesh,mat.hazard,0,-.8,.012,3.0,.25); slab(mesh,mat.hazard,0,.8,.012,3.0,.25);
      box(mesh,mat.dark,0,2.88,0,2.9,.16,.2);
      break;
    case 4: /* D-Class block: barred bunks in the corners */
      for(const [sx,sz] of corners){
        const x=sx*2.85, z=sz*2.6;
        box(mesh,mat.steel,x,.5,z,1.9,.12,.9); box(mesh,mat.sheet,x,.6,z,1.8,.1,.8); box(mesh,mat.orange,x+sx*.6,.68,z,.4,.08,.6);
        box(mesh,mat.steel,x,1.6,z,1.9,.08,.9); box(mesh,mat.sheet,x,1.7,z,1.8,.1,.8);
        for(const dx of [-.9,.9]) box(mesh,mat.dark,x+dx,.9,z,.06,1.8,.06);
        bars(mesh,x,z-sz*.75,1.9); solidBox(x,z,2.0,1.6);
      }
      break;
    case 5: /* gate */
      crates(-2.9,-2.9); crates(2.9,2.9);
      break;
    case 6: /* SCP-049's cell: a desk, shelves */
      box(mesh,mat.desk,-2.9,.78,-2.9,1.4,.08,.8); for(const dx of [-.6,.6]) box(mesh,mat.dark,-2.9+dx,.38,-2.9,.06,.76,.7);
      for(let i=0;i<5;i++) box(mesh,i%2?mat.document:mat.robe,-3.4+i*.18,.98,-3.05,.14,.32,.4);
      solidBox(-2.9,-2.9,1.4,.8);
      box(mesh,mat.dark,3.55,1.5,2.7,.7,3.0,1.8); for(let i=0;i<4;i++) box(mesh,mat.steel,3.18,.5+i*.62,2.7,.06,.04,1.7);
      solidBox(3.55,2.7,.8,1.8);
      break;
    case 7: /* medical */
      gurney(mesh,-2.9,-2.6); gurney(mesh,2.9,-2.6); drip(mesh,-2.1,-2.0); solidBox(-2.9,-2.6,.9,1.9); solidBox(2.9,-2.6,.9,1.9);
      box(mesh,mat.wallPale,3.3,1.1,2.9,1.2,2.2,1.4); box(mesh,mat.red,2.69,1.75,2.9,.04,.36,.12); solidBox(3.3,2.9,1.2,1.4);
      break;
    case 9: /* SCP-106's chamber: lead blocks */
      for(const [sx,sz] of corners){box(mesh,mat.lead,sx*3.2,1.4,sz*3.2,1.1,2.8,1.1); solidBox(sx*3.2,sz*3.2,1.1,1.1);}
      box(mesh,mat.grate,0,.01,0,3.4,.02,3.4);
      break;
    case 10: /* storage with ducts (SCP-939) */
      duct(mesh,-3.4,2.9,-2.6,.9,.8,2.4); duct(mesh,3.4,2.9,2.6,.9,.8,2.4); duct(mesh,-2.6,3.3,3.4,2.4,.5,.8);
      crates(2.9,-2.9); crates(-2.9,2.9);
      box(mesh,mat.grate,0,.01,0,2.4,.02,2.4);
      break;
    case 12: /* SCP-914's chamber: the machine (an actor model) stands against a wall; keep the floor clear */
      slab(mesh,mat.hazard,0,0,.006,5.6,.1);
      box(mesh,mat.red,3.85,2.9,-3.0,.1,.14,.24); box(mesh,mat.red,-3.85,2.9,3.0,.1,.14,.24);
      break;
    case 11: /* biolab: tanks and a bench */
      tank(mesh,2.9,-2.9,.65,2.3,mat.toxic); tank(mesh,-2.9,2.9,.45,1.8,mat.green); solidBox(2.9,-2.9,1.6,1.6); solidBox(-2.9,2.9,1.2,1.2);
      box(mesh,mat.steel,-3.0,.9,-2.8,1.6,.08,1.0); box(mesh,mat.dark,-3.0,.45,-2.8,1.5,.9,.9); solidBox(-3.0,-2.8,1.6,1.0);
      for(let i=0;i<4;i++) solid(mesh,i%2?mat.green:mat.toxic,[[.94,-3.5+i*.3,-2.8,.12,.12],[1.18,-3.5+i*.3,-2.8,.12,.12]],6);
      break;
  }
  return {mesh,solids};
}
/* Doors: 2.14 x 2.69 m pairs, centred on 0, parting along x. A leaf is the left half (seam at 0); the right
   half is the same leaf turned round. Frame posts sit at x = +-1.19, each with a keycard reader. */
function walkLeaf(heavy){ const mesh=[]; doorLeaf(mesh,0,0,-1,heavy); return mesh; }
/* lamps: bit 0 the reader facing +z is green (else red), bit 1 the one facing -z */
function walkFrame(lamps){
  const mesh=[], w=2.14, h=2.79;
  for(const s of [-1,1]) box(mesh,mat.steel,s*(w/2+.12),h/2,0,.22,h,.3);
  box(mesh,mat.steel,0,h,0,w+.43,.2,.3);
  box(mesh,mat.edge,0,h+.025,.16,w+.39,.035,.025); box(mesh,mat.edge,0,h+.025,-.16,w+.39,.035,.025);
  slab(mesh,mat.hazard,0,0,.01,w,.36);
  /* readers on the right-hand post from each side */
  keyReader(mesh,w/2+.12,1.3,.175,1,lamps&1?mat.green:mat.red);
  keyReader(mesh,-(w/2+.12),1.3,-.175,-1,lamps&2?mat.green:mat.red);
  return mesh;
}
const walk={
  interiors:Array.from({length:13},(_,v)=>walkInterior(v)),
  leaf:walkLeaf(false), heavyLeaf:walkLeaf(true), frames:[0,1,2,3].map(walkFrame),
  style:roomSpecs.map((spec,v)=>({wall:spec.wall.id,inner:spec.inner.id,sign:roomSigns[v].id})),
  floor:mat.floor.id, ceiling:mat.ceiling.id, hazard:mat.hazard.id, dark:mat.dark.id, steel:mat.steel.id, grate:mat.grate.id
};
/* MODEL BUILDERS END */
