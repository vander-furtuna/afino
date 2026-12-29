# checks the engine against an independent calculation
import ctypes as C, numpy as np, sys, time
from scipy.signal import sosfilt,butter
if len(sys.argv)!=2: sys.exit('usage: sound.py <path to bridge.dll>')
L=C.CDLL(sys.argv[1])
class Band(C.Structure): _fields_=[('k',C.c_uint32),('hz',C.c_float),('g',C.c_float),('q',C.c_float)]
class S(C.Structure): _fields_=[('magic',C.c_uint32),('on',C.c_uint32),('lim',C.c_uint32),('own',C.c_uint32),('pre',C.c_float),('n',C.c_uint32),('b',Band*23)]
assert L.settings_size()==C.sizeof(S)
L.create.restype=C.c_void_p;L.create.argtypes=[C.c_double,C.c_int,C.c_void_p]
for f,a in (('destroy',[C.c_void_p]),('change',[C.c_void_p]*2),('play',[C.c_void_p]*3+[C.c_int]),('is_silent',[C.c_void_p]),('lowest_gain',[C.c_void_p]),('build_preset',[C.c_int]+[C.c_float]*4+[C.c_void_p]),('peak_db',[C.c_void_p])): getattr(L,f).argtypes=a
L.lowest_gain.restype=L.peak_db.restype=C.c_double;L.preset_name.restype=C.c_char_p
PK,LS,HS,HP,LP,NO=range(6)
def st(bands,pre=0,on=1,lim=1):
    s=S(0x32464141,on,lim,0,pre,len(bands))
    for i,b in enumerate(bands): s.b[i]=Band(*b)
    return s
def run(x,s,rate,block=480,changes={}):
    x=np.ascontiguousarray(x,np.float32);n,ch=x.shape;y=np.zeros_like(x);e=L.create(rate,ch,C.byref(s))
    for i in range(0,n,block):
        if i//block in changes: L.change(e,C.byref(changes[i//block]))
        m=min(block,n-i);L.play(e,x[i:].ctypes.data,y[i:].ctypes.data,m)
    q=L.is_silent(e),L.lowest_gain(e);L.destroy(e);return y,q
def ref(k,f,g,q,fs):
    f,g,q=map(lambda v:float(np.float32(v)),(f,g,q))
    A=10**(g/40);w=2*np.pi*f/fs;c=np.cos(w);al=np.sin(w)/2/q;s=2*A**.5*al
    b,a={PK:([1+al*A,-2*c,1-al*A],[1+al/A,-2*c,1-al/A]),
      LS:([A*(A+1-(A-1)*c+s),2*A*(A-1-(A+1)*c),A*(A+1-(A-1)*c-s)],[A+1+(A-1)*c+s,-2*(A-1+(A+1)*c),A+1+(A-1)*c-s]),
      HS:([A*(A+1+(A-1)*c+s),-2*A*(A-1+(A+1)*c),A*(A+1+(A-1)*c-s)],[A+1-(A-1)*c+s,2*(A-1-(A+1)*c),A+1-(A-1)*c-s]),
      HP:([(1+c)/2,-1-c,(1+c)/2],[1+al,-2*c,1-al]),LP:([(1-c)/2,1-c,(1-c)/2],[1+al,-2*c,1-al]),NO:([1,-2*c,1],[1+al,-2*c,1-al])}[k]
    return np.array(b+a)/a[0]
def curve(y,fs,f): Y=np.fft.rfft(y);return 20*np.log10(np.maximum(np.abs(np.interp(f,np.fft.rfftfreq(len(y),1/fs),np.abs(Y))),1e-6))
bad=0
def ck(name,ok,info=''):
    global bad;bad+=not ok;print('ok  ' if ok else 'FAIL ',name,info)
rng=np.random.default_rng(1)
# every filter kind against scipy, sample by sample
w=0
for fs in (16000,44100,48000,96000,192000):
    x=(rng.uniform(-.05,.05,(fs//4,2))).astype(np.float32)
    for k in range(6):
        for f in (20,105,1000,6000,20000):
            if f>=.49*fs: continue
            for g,q in ((24,.1),(-24,.71),(6,.71),(-3,10)):
                y,_=run(x,st([(k,f,g,q)],lim=0),fs);r=sosfilt([ref(k,f,g,q,fs)],x.astype(float),axis=0)
                w=max(w,np.abs(y-r).max()/max(1e-3,np.abs(r).max()))
ck('six filters match the independent calculation',w<1e-5,f'largest difference {w:.1e}')
# presets: published pre-gain and curve
doc=dict(zip(['Plano','Clássica','Dance','Folk','Heavy metal','Hip hop','Jazz','Pop','Rock','Grave de referência','Grave contido','Grave reforçado','Sala de referência','Sala hi-fi 1974','Cinema (curva X)','Volume baixo','Voz clara',
 'Mais graves','Menos graves','Mais agudos','Menos agudos','Vocais','Quente','Alto-falantes pequenos','Eletrônica','Acústica'],
 (0,-5.4,-6,-3,-9.5,-5.4,-5.1,-5.4,-5.4,-6,-4,-10,-6.6,0,0,-10.9,-3,-5,0,-5,0,-4,-3,-3.8,-6,-3)))
f=np.geomspace(20,20000,300);wp=wc=0;top=-99
for i in range(L.preset_count()):
    s=S();L.build_preset(i,100,0,0,0,C.byref(s));n=L.preset_name(i).decode();wp=max(wp,abs(s.pre-doc.pop(n)))
    for fs in (44100,48000,96000):
        x=np.zeros((fs*2,2),np.float32);x[0]=.05;y,_=run(x,s,fs);got=curve(y[:,0]/.05,fs,f)
        z=np.exp(-2j*np.pi*f/fs);H=np.ones(300,complex)*10**(s.pre/20)
        for b in s.b[:s.n]:
            if b.hz<.49*fs: c=ref(b.k,b.hz,b.g,b.q,fs);H*=(c[0]+c[1]*z+c[2]*z*z)/(1+c[4]*z+c[5]*z*z)
        want=20*np.log10(abs(H));wc=max(wc,np.abs(got-want)[want>-40].max());top=max(top,got.max())
ck('every preset, pre-gain matches the documentation',not doc and wp<.15,f'largest difference {wp:.3f} dB')
ck('preset curves within 0.5 dB',wc<.5,f'largest error {wc:.4f} dB');ck('no preset goes over 0 dB',top<.05,f'top {top:.3f} dB')
s=S();L.build_preset(9,50,3,-2,4,C.byref(s));ck('strength and tone',s.n==4 and s.b[0].g==3 and [b.g for b in s.b[1:4]]==[3,-2,4] and abs(s.pre+L.peak_db(C.byref(s)))<.1)
# transparency, block sizes, bad samples
x=rng.uniform(-1,1,(48000,2)).astype(np.float32);big=st([(PK,20+i*900,(-1)**i*3,2) for i in range(20)],-6)
ck('flat returns the same sound, bit by bit',np.array_equal(run(x,st([]),48000)[0],x));ck('off returns the same sound, bit by bit',np.array_equal(run(x,st([(LS,105,6,.7)],on=0),48000)[0],x))
a=run(x,big,48000)[0];ck('block size does not change the sound',max(np.abs(a-run(x,big,48000,b)[0]).max() for b in (1,37,441,1056,48000))<1e-6)
z=x.copy();z[100]=np.nan;z[101]=np.inf;ck('an invalid sample does not spread',np.isfinite(run(z,big,48000)[0]).all())
z=np.zeros((48000*4,2),np.float32);z[0]=1;y,q=run(z,st([(HP,20,0,.71),(LS,30,12,10)]),48000);ck('returns to full silence',q[0]==1 and not y[-100:].any())
# delay: a flat curve plus a tiny change keeps the peak on the first sample
z=np.zeros((4800,2),np.float32);z[1000]=.5;ck('zero samples of delay',np.abs(run(z,st([(PK,1000,3,1)],-3),48000)[0][:,0]).argmax()==1000 and not run(z,st([(PK,1000,3,1)]),48000)[0][:1000].any())
# limiter
z=x*3.9;y,q=run(z,st([]),48000);ck('limiter holds at 0 dB',np.abs(y).max()<=1.0000001 and q[1]<.3,f'peak {np.abs(y).max():.4f}')
y,_=run(z,st([(PK,1000,3,1)],lim=0),48000);ck('limiter off lets peaks through',np.abs(y).max()>3)
t=np.arange(96000)/48000;z=np.repeat((np.sin(2*np.pi*60*t)*.99)[:,None],2,1).astype(np.float32);w=0
for i in range(L.preset_count()): s=S();L.build_preset(i,100,0,0,0,C.byref(s));w=max(w,np.abs(run(z,s,48000)[0]).max())
ck('loudest low tone stays under 0 dB',w<=1.0000001,f'peak {w:.4f}')
# changes without clicks: loudest moment above 8 kHz
HF=butter(8,8000,'hp',fs=48000,output='sos')
def splash(y): return 20*np.log10(np.abs(sosfilt(HF,y[:,0].astype(float))[2000:]).max())
w=-999
for hz in (50,200,1000):
    z=np.repeat((np.sin(2*np.pi*hz*t)*.5)[:,None],2,1).astype(np.float32);P=[]
    for i in range(L.preset_count()): s=S();L.build_preset(i,100,0,0,0,C.byref(s));P.append(s)
    off=S.from_buffer_copy(bytes(P[11]));off.on=0
    seq={5+3*i:P[(i*5)%17] for i in range(50)};seq.update({160:off,170:P[11],175:off,180:P[3]})
    w=max(w,splash(run(z,P[0],48000,480,seq)[0]))
hard=z.copy();hard[48012:]*=.5;ck('54 changes in a row without a click',w<-80 and splash(hard)>-30,f'{w:.0f} dB (a hard cut would give {splash(hard):.0f})')
# hostile settings
rnd=0
for i in range(3000):
    s=S.from_buffer_copy(rng.bytes(C.sizeof(S)));s.magic=0x32464141;s.n=int(rng.integers(0,24))
    for b in s.b: b.k=int(rng.integers(0,7))
    if L.sanitize_settings(C.byref(s)):
        rnd+=1;fs=int(rng.choice([8000,44100,384000]));y,_=run(x[:2000],s,fs,480)
        if not (np.isfinite(y).all() and np.abs(y).max()<=(1.0000001 if s.lim and s.on else 1e9)): ck('random settings',False,str(i));break
ck('random settings never break the sound',rnd>50,f'{rnd} played')
s=st([]);s.magic=1;ck('wrong layout is refused',not L.sanitize_settings(C.byref(s)))
half=L.race(3000000);ck('settings never arrive half written',half==0,'too few arrived to judge' if half<0 else f'{half} by halves')
# text from other equalizers
s=S();sk=C.c_int();pre=C.c_float();L.parse_text.argtypes=[C.c_char_p]+[C.c_void_p]*3
n=L.parse_text(b"Preamp: -6.2 dB\r\nFilter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70\r\nFilter 2: ON PK Fc 2500 Hz Gain -3.1 dB Q 1.41\nFilter 3: OFF PK Fc 99 Hz Gain 1 dB Q 1\nFilter: ON HP Fc 30 Hz\nFilter 5: ON NO Fc 50 Hz\n# nota\nFilter 6: ON LS 12dB Fc 100 Hz Gain 3 dB\nFilter 7: ON PK Fc x Hz Gain 1 dB Q 1\nCopy: L=R\n",C.byref(s),C.byref(sk),C.byref(pre))
ck('text from Equalizer APO and AutoEq',n==4 and sk.value==3 and abs(pre.value+6.2)<1e-5 and [b.k for b in s.b[:4]]==[LS,PK,HP,NO] and abs(s.b[1].g+3.1)<1e-5,f'{n} filters, {sk.value} skipped')
for ch,bands in ((2,3),(2,23),(8,23)):
    s=st([(PK,50+i*300,1,1) for i in range(bands)]);z=np.zeros((48000*4,ch),np.float32)+.1;c=time.perf_counter();run(z,s,48000);print(f'     {bands} bands, {ch} channels: {(time.perf_counter()-c)/4*100:.2f}% of one core here')
print('ALL GOOD' if not bad else f'{bad} FAILURES');sys.exit(bad!=0)
