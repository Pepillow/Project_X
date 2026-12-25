import PyOpenColorIO as o, numpy as np, gzip, json, colorsys, tifffile
from PIL import Image, ImageDraw, ImageFont
CFG={"aces2":("studio-config-v4.0.0_aces-v2.0_ocio-v2.5","ACES 2.0 - SDR 100 nits (Rec.709)"),"aces13":("studio-config-v2.2.0_aces-v1.3_ocio-v2.4","ACES 1.0 - SDR Video")}
LOG="ARRI LogC4"
def run(proc,a):
    a=np.ascontiguousarray(a.reshape(-1,3),dtype=np.float32).copy(); c=proc.getDefaultCPUProcessor() if 0 else proc.getOptimizedCPUProcessor(o.OPTIMIZATION_LOSSLESS); c.applyRGB(a); return a
def dv(k,src):
    c,v=CFG[k]; t=o.DisplayViewTransform(src=src,display="Rec.1886 Rec.709 - Display",view=v); return CONF[k].getProcessor(t)
CONF={k:o.Config.CreateFromBuiltinConfig(c[0]) for k,c in CFG.items()}
def cdl(a,g):
    a=a*g["s"]+np.array(g["o"]); a=np.where(a>0,np.power(np.maximum(a,0),g["p"]),a)
    y=a@np.array([.2126,.7152,.0722]); return y[:,None]+g["sat"]*(a-y[:,None])
LOOKS={ # nombre: (modo, cdl)
 "A":("aces2",dict(s=[1.08,1.0,.94],o=[.01,0.,-.012],p=[1.05,1.0,.97],sat=.9)),
 "B":("aces13",dict(s=[1.08,1.0,.94],o=[.01,0.,-.012],p=[1.05,1.0,.97],sat=.9)),
 "C":("log",dict(s=[1.05,1.0,.96],o=[.01,0.,-.01],p=[1.08,1.03,1.0],sat=1.1)),
 "D":("aces2",dict(s=[1.15,1.0,.88],o=[-.03,.0,.03],p=[1.1,1.0,.92],sat=1.2))}
def look(name,a):
    m,g=LOOKS[name]; a=a.reshape(-1,3).astype(np.float64)
    if m=="log": return run(dv("aces2",LOG),cdl(a,g))
    c=run(CONF[m].getProcessor(LOG,"ACEScct"),a); return run(dv(m,"ACEScct"),cdl(c.astype(np.float64),g))
if __name__=="__main__":
    # tablas para el programa: ACEScct o LogC4 -> Rec.709
    n=73; g=np.arange(n)/(n-1); b_,g_,r_=np.meshgrid(g,g,g,indexing="ij"); cube=np.stack([r_,g_,b_],-1).reshape(-1,3)
    d="out/"
    for f,k,s in [("aces2","aces2","ACEScct"),("aces13","aces13","ACEScct"),("log","aces2",LOG)]:
        v=np.round(np.clip(run(dv(k,s),cube*(1.2 if s=="ACEScct" else 1)),0,1)*65535).astype("<u2").tobytes(); open(d+f"pipe_{f}.bin.gz","wb").write(gzip.compress(v,9,mtime=0))
    # matriz AWG3 -> AP1
    L=[c for c in CONF["aces2"].getColorSpaceNames() if "Linear ARRI Wide Gamut 4" in c][0]
    print(L,run(CONF["aces2"].getProcessor(L,"ACEScg"),np.eye(3)).T.tolist())
    rng=np.random.default_rng(1); pts=rng.random((3000,3))*.75+.1
    json.dump({"in":pts.tolist(),"cct":run(CONF["aces2"].getProcessor(LOG,"ACEScct"),pts).tolist(),"out":{k:np.clip(look(k,pts),0,1).tolist() for k in LOOKS}},open(d+"testdata_aces.json","w"))
    # ---- cartas
    W,H=1920,1080; F=lambda s:ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",s)
    A_=(2**18-16)/117.45; B_=928/1023; C_=95/1023; S_=7*np.log(2)*2**(7-14*C_/B_)/(A_*B_); T_=(2**(14*(-C_/B_)+6)-64)/A_
    lc=lambda x:np.where(x>=T_,(np.log2(np.maximum(A_*x+64,1e-9))-6)/14*B_+C_,(x-T_)/S_)
    assert np.allclose(lc(np.array([0,.18,1.,50.])),run(CONF["aces2"].getProcessor(L,LOG),np.repeat([[0],[.18],[1.],[50.]],3,1))[:,0],atol=1e-4)
    def text(img,items,val):
        m=Image.new("L",(W,H),0); dr=ImageDraw.Draw(m)
        for x,y,s,z in items: dr.text((x,y),s,font=F(z),fill=255)
        a=np.asarray(m,np.float64)[...,None]/255; return img*(1-a)+val*a
    def save(n,img): tifffile.imwrite("out/"+n,np.round(np.clip(img,0,1)*65535).astype(np.uint16),photometric="rgb")
    # 01 niveles
    im=np.zeros((H,W,3)); P=[(1,1,1),(1,1,0),(0,1,1),(0,1,0),(1,0,1),(1,0,0),(0,0,1),(0,0,0)]
    for i,c in enumerate(P): im[:480,i*240:(i+1)*240]=c
    im[480:640]=np.linspace(0,1,W)[None,:,None]
    for i in range(11): im[640:840,int(i*W/11):int((i+1)*W/11)]=i/10
    im[840:,:640]=0; im[840:,640:1280]=.5; im[840:,1280:]=1
    im=text(im,[(20,1030,"01 NIVELES · negro",24)],.45); save("01 Niveles.tif",im)
    # 02 carta log
    lin=np.full((H,W,3),.18)
    for i,s in enumerate(range(-6,7)): lin[:300,int(i*W/13):int((i+1)*W/13)]=.18*2.0**s
    lin[300:420]=(.18*2.0**np.linspace(-7,7.5,W))[None,:,None]
    skin=[(.10,.055,.035),(.20,.12,.08),(.36,.23,.17),(.52,.36,.28),(.70,.50,.40)]
    for r,(sat,val) in enumerate([(.25,.35),(.42,.35),(.42,1.4)]):
        for i in range(12): lin[420+r*150:570+r*150,i*160:(i+1)*160]=np.array(colorsys.hsv_to_rgb(i/12,sat,1))**2.0*val+.004
    for i,c in enumerate(skin): lin[870:,i*240:(i+1)*240]=c
    lin[870:,1200:1560]=0; lin[870:,1560:]=.18
    ch=np.clip(lc(lin),0,1); T=lambda t:[(20,1040,t,24)]
    save("02 Carta en LogC4.tif",text(ch,T("02 CARTA LogC4"),.6))
    names={"A":"03 Esperado A - ACES 2.0 con CDL","B":"04 Esperado B - ACES 1.3 con CDL","C":"05 Esperado C - CDL en log","D":"06 Esperado D - ACES 2.0 con CDL fuerte"}
    prev=[]
    for k,n in names.items():
        e=np.clip(look(k,ch),0,1).reshape(H,W,3); prev.append(e); save(n+".tif",text(e,T(n.upper()),.6))
        gray=[tuple(int(round(64+876*v)) for v in e[100,int((i+.5)*W/13)]) for i in (3,6,9)]; print(n,"grises -3,0,+3 pasos (RGB 10 bits legal):",gray)
    sheet=np.concatenate([np.concatenate([im,ch],1),np.concatenate(prev[:2],1),np.concatenate(prev[2:],1)],0)
    Image.fromarray((np.clip(sheet,0,1)*255).astype(np.uint8)).resize((1280,1080)).save("/tmp/cartas.png")
