"""Minimal Blitz3D .b3d reader: meshes, brushes/textures, node hierarchy,
bone weights and keyframes. Can pose the skinned mesh at any frame."""
import struct, math

class Node:
    def __init__(s):
        s.name=''; s.pos=(0,0,0); s.scale=(1,1,1); s.rot=(1,0,0,0)
        s.children=[]; s.parent=None; s.mesh=None; s.bone=None
        s.keys={}  # frame -> dict(pos=,scale=,rot=)

class Mesh:
    def __init__(s):
        s.brush=-1; s.verts=[]; s.normals=[]; s.uvs=[]; s.colors=[]; s.tris=[]  # tris: (brush,a,b,c)

class B3D:
    def __init__(s, path):
        s.data=open(path,'rb').read(); s.texs=[]; s.brushes=[]; s.root=None
        s.frames=0; s.fps=30
        tag,size=struct.unpack_from('<4si',s.data,0)
        assert tag==b'BB3D'
        s._chunks(12,8+size,None)
    def _cstr(s,o):
        e=s.data.index(b'\0',o); return s.data[o:e].decode('latin1'),e+1
    def _chunks(s,o,end,node):
        while o+8<=end:
            tag,size=struct.unpack_from('<4si',s.data,o); tag=tag.decode('latin1'); b=o+8; e=b+size
            if tag=='TEXS':
                p=b
                while p<e:
                    name,p=s._cstr(p); vals=struct.unpack_from('<2i5f',s.data,p); p+=28
                    s.texs.append(name)
            elif tag=='BRUS':
                n,=struct.unpack_from('<i',s.data,b); p=b+4
                while p<e:
                    name,p=s._cstr(p); r,g,bb,a,sh,blend,fx=struct.unpack_from('<5f2i',s.data,p); p+=28
                    t=struct.unpack_from('<%di'%n,s.data,p); p+=4*n
                    s.brushes.append(dict(name=name,color=(r,g,bb,a),blend=blend,fx=fx,tex=list(t)))
            elif tag=='NODE':
                nd=Node(); nd.name,p=s._cstr(b)
                v=struct.unpack_from('<10f',s.data,p); p+=40
                nd.pos=v[0:3]; nd.scale=v[3:6]; nd.rot=v[6:10]
                nd.parent=node
                if node: node.children.append(nd)
                else: s.root=nd
                s._chunks(p,e,nd)
            elif tag=='MESH':
                m=Mesh(); m.brush,=struct.unpack_from('<i',s.data,b); node.mesh=m
                s._mesh(b+4,e,m)
            elif tag=='BONE':
                n=(size)//8; node.bone=[struct.unpack_from('<if',s.data,b+8*i) for i in range(n)]
            elif tag=='KEYS':
                fl,=struct.unpack_from('<i',s.data,b); p=b+4
                while p<e:
                    fr,=struct.unpack_from('<i',s.data,p); p+=4; k=node.keys.setdefault(fr,{})
                    if fl&1: k['pos']=struct.unpack_from('<3f',s.data,p); p+=12
                    if fl&2: k['scale']=struct.unpack_from('<3f',s.data,p); p+=12
                    if fl&4: k['rot']=struct.unpack_from('<4f',s.data,p); p+=16
            elif tag=='ANIM':
                fl,s.frames,s.fps=struct.unpack_from('<iif',s.data,b)
            o=e
    def _mesh(s,o,end,m):
        while o+8<=end:
            tag,size=struct.unpack_from('<4si',s.data,o); tag=tag.decode('latin1'); b=o+8; e=b+size
            if tag=='VRTS':
                fl,ns,ss=struct.unpack_from('<3i',s.data,b); p=b+12
                stride=12+(12 if fl&1 else 0)+(16 if fl&2 else 0)+4*ns*ss
                while p+stride<=e:
                    m.verts.append(struct.unpack_from('<3f',s.data,p)); q=p+12
                    if fl&1: m.normals.append(struct.unpack_from('<3f',s.data,q)); q+=12
                    else: m.normals.append((0,1,0))
                    if fl&2: m.colors.append(struct.unpack_from('<4f',s.data,q)); q+=16
                    if ns and ss>=2: m.uvs.append(struct.unpack_from('<2f',s.data,q))
                    else: m.uvs.append((0,0))
                    p+=stride
            elif tag=='TRIS':
                br,=struct.unpack_from('<i',s.data,b); n=(size-4)//12
                for i in range(n):
                    a,bb,c=struct.unpack_from('<3i',s.data,b+4+12*i); m.tris.append((br if br>=0 else m.brush,a,bb,c))
            o=e
    def nodes(s):
        out=[]; st=[s.root]
        while st:
            n=st.pop(); out.append(n); st.extend(n.children)
        return out

# --- math -------------------------------------------------------------
def qmat(q):
    # Blitz3D keys rotate the opposite way to the usual right-handed formula: use the conjugate
    w,x,y,z=q[0],-q[1],-q[2],-q[3]; n=math.sqrt(w*w+x*x+y*y+z*z) or 1; w,x,y,z=w/n,x/n,y/n,z/n
    # Blitz3D convention: rotation matrix used as row-vector style; we build column form
    return [[1-2*(y*y+z*z),2*(x*y-w*z),2*(x*z+w*y)],
            [2*(x*y+w*z),1-2*(x*x+z*z),2*(y*z-w*x)],
            [2*(x*z-w*y),2*(y*z+w*x),1-2*(x*x+y*y)]]
def compose(pos,rot,scale):
    r=qmat(rot); m=[[r[i][j]*scale[j] for j in range(3)]+[pos[i]] for i in range(3)]; m.append([0,0,0,1]); return m
def mul(a,b): return [[sum(a[i][k]*b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]
def inv(m):
    # affine inverse
    a=[r[:3] for r in m[:3]]
    det=(a[0][0]*(a[1][1]*a[2][2]-a[1][2]*a[2][1])-a[0][1]*(a[1][0]*a[2][2]-a[1][2]*a[2][0])+a[0][2]*(a[1][0]*a[2][1]-a[1][1]*a[2][0]))
    c=[[ (a[1][1]*a[2][2]-a[1][2]*a[2][1]), -(a[0][1]*a[2][2]-a[0][2]*a[2][1]),  (a[0][1]*a[1][2]-a[0][2]*a[1][1])],
       [-(a[1][0]*a[2][2]-a[1][2]*a[2][0]),  (a[0][0]*a[2][2]-a[0][2]*a[2][0]), -(a[0][0]*a[1][2]-a[0][2]*a[1][0])],
       [ (a[1][0]*a[2][1]-a[1][1]*a[2][0]), -(a[0][0]*a[2][1]-a[0][1]*a[2][0]),  (a[0][0]*a[1][1]-a[0][1]*a[1][0])]]
    ia=[[c[i][j]/det for j in range(3)] for i in range(3)]
    t=[-sum(ia[i][k]*m[k][3] for k in range(3)) for i in range(3)]
    return [ia[0]+[t[0]],ia[1]+[t[1]],ia[2]+[t[2]],[0,0,0,1]]
def xf(m,v): return tuple(m[i][0]*v[0]+m[i][1]*v[1]+m[i][2]*v[2]+m[i][3] for i in range(3))
def xn(m,v):
    r=tuple(m[i][0]*v[0]+m[i][1]*v[1]+m[i][2]*v[2] for i in range(3)); l=math.sqrt(sum(c*c for c in r)) or 1
    return tuple(c/l for c in r)
def slerp(a,b,t):
    d=sum(x*y for x,y in zip(a,b))
    if d<0: b=tuple(-x for x in b); d=-d
    if d>0.9995: r=tuple(x+(y-x)*t for x,y in zip(a,b))
    else:
        th=math.acos(d); s=math.sin(th); r=tuple((math.sin((1-t)*th)*x+math.sin(t*th)*y)/s for x,y in zip(a,b))
    return r

def keyval(node,frame,attr,default):
    ks=sorted(f for f,k in node.keys.items() if attr in k)
    if not ks: return default
    if frame<=ks[0]: return node.keys[ks[0]][attr]
    if frame>=ks[-1]: return node.keys[ks[-1]][attr]
    lo=max(f for f in ks if f<=frame); hi=min(f for f in ks if f>=frame)
    if lo==hi: return node.keys[lo][attr]
    t=(frame-lo)/(hi-lo); a=node.keys[lo][attr]; b=node.keys[hi][attr]
    if attr=='rot': return slerp(a,b,t)
    return tuple(x+(y-x)*t for x,y in zip(a,b))

def world(node,frame):
    """frame None = rest pose"""
    if frame is None: m=compose(node.pos,node.rot,node.scale)
    else: m=compose(keyval(node,frame,'pos',node.pos),keyval(node,frame,'rot',node.rot),keyval(node,frame,'scale',node.scale))
    return mul(world(node.parent,frame),m) if node.parent else m

def posed(b,frame):
    """Return list of (mesh_node, verts, normals) posed at frame (None = rest)."""
    out=[]
    allnodes=b.nodes()
    for mn in allnodes:
        m=mn.mesh
        if not m: continue
        bones=[n for n in allnodes if n.bone]
        if frame is None or not bones:
            W=world(mn,frame); out.append((mn,[xf(W,v) for v in m.verts],[xn(W,v) for v in m.normals])); continue
        acc=[[0,0,0,0] for _ in m.verts]; accn=[[0,0,0] for _ in m.verts]
        Wm=world(mn,None)
        for bn in bones:
            # skin matrix: bone_world(frame) * inverse(bone_world(rest)) * mesh_world(rest)
            S=mul(mul(world(bn,frame),inv(world(bn,None))),Wm)
            for vi,w in bn.bone:
                if vi>=len(m.verts) or w<=0: continue
                p=xf(S,m.verts[vi]); n=xn(S,m.normals[vi])
                a=acc[vi]; a[0]+=p[0]*w; a[1]+=p[1]*w; a[2]+=p[2]*w; a[3]+=w
                an=accn[vi]; an[0]+=n[0]*w; an[1]+=n[1]*w; an[2]+=n[2]*w
        rest=[xf(Wm,v) for v in m.verts]
        vs=[]; ns=[]
        for i,a in enumerate(acc):
            if a[3]>0: vs.append((a[0]/a[3],a[1]/a[3],a[2]/a[3])); l=math.sqrt(sum(c*c for c in accn[i])) or 1; ns.append(tuple(c/l for c in accn[i]))
            else: vs.append(rest[i]); ns.append(xn(Wm,m.normals[i]))
        out.append((mn,vs,ns))
    return out
