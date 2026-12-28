import math
def P(cx,cy,r,deg): a=math.radians(deg); return cx+r*math.cos(a),cy+r*math.sin(a)
CX,CY,RO,RI,TOP=128,112,80,30,44
W=RO-RI; T=W/2
def shape(small):
    # small sizes stand straight and use thicker parts that fall on whole pixels
    global CY,RO,RI,TOP,W,T
    CY,RO,RI,TOP=(80,96,32,16) if small else (112,80,30,44)
    W=RO-RI; T=W/2
def arm(side,past):
    # one prong plus its share of the bottom curve, ending in a round cap past the middle
    s=-1 if side=='l' else 1
    e=90-past if side=='l' else 90+past
    xo,xi=CX+s*RO,CX+s*RI
    ox,oy=P(CX,CY,RO,e); ix,iy=P(CX,CY,RI,e)
    sw=0 if side=='l' else 1
    return (f'M{xo} {TOP+T}A{T} {T} 0 0 {1-sw} {xi} {TOP+T}V{CY}A{RI} {RI} 0 0 {sw} {ix:.2f} {iy:.2f}'
            f'A{T} {T} 0 0 {1-sw} {ox:.2f} {oy:.2f}A{RO} {RO} 0 0 {1-sw} {xo} {CY}Z')
def lin(i,x1,y1,x2,y2,*st):
    return f'<linearGradient id="{i}" gradientUnits="userSpaceOnUse" x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}">'+''.join(f'<stop offset="{o}" stop-color="{c}"'+(f' stop-opacity="{a}"' if a<1 else '')+'/>' for o,c,a in [(s+(1,))[:3] for s in st])+'</linearGradient>'
def rad(i,x,y,r,*st):
    return f'<radialGradient id="{i}" gradientUnits="userSpaceOnUse" cx="{x}" cy="{y}" r="{r}">'+''.join(f'<stop offset="{o}" stop-color="{c}"'+(f' stop-opacity="{a}"' if a<1 else '')+'/>' for o,c,a in [(s+(1,))[:3] for s in st])+'</radialGradient>'
def icon(p,size=256,small=False):
    shape(small)
    q=p['id']+('p' if small else ''); L,R=arm('l',26),arm('r',12)
    sx,sw,st,sb=(CX,64,140,240) if small else (CX,48,168,248)
    stem=f'M{sx-sw/2} {st}H{sx+sw/2}V{sb-sw/2}A{sw/2} {sw/2} 0 0 1 {sx-sw/2} {sb-sw/2}Z'
    D=(f'<clipPath id="{q}cl"><path d="{L}"/></clipPath><clipPath id="{q}cr"><path d="{R}"/></clipPath><clipPath id="{q}cs"><path d="{stem}"/></clipPath>'
      +lin(q+'l',70,44,120,196,*p['l'])+lin(q+'r',190,44,140,200,*p['r'])+lin(q+'s',110,176,150,246,*p['s'])
      +rad(q+'gl',62,52,70,(0,p['hl'],.95),(1,p['hl'],0))+rad(q+'gr',206,50,64,(0,p['hr'],.9),(1,p['hr'],0))+rad(q+'gb',150,190,50,(0,p['hb'],.85),(1,p['hb'],0))
      +lin(q+'e',60,40,150,200,(0,'#FFFFFF',.75),(.55,'#FFFFFF',.12),(1,'#FFFFFF',.35)))
    # the tilt sits on each shape, not on a group, so blurred shadows stay smooth
    M='' if small else 'translate(128 128) rotate(16) scale(1.13) translate(-128 -140)'
    path=lambda d,fill,move='',more='':f'<path d="{d}" transform="{M} {move}" fill="{fill}" {more}/>'
    # soft shadow made of thin outlines, because svg blur leaves blocks in some renderers
    def shadow(d,reach,op,c):
        n,done,o=28,0,''
        for i in range(n):
            r=reach*(1-i/n); want=op*(.5+.5*math.cos(math.pi*r/reach)); alpha=1-(1-want)/(1-done); done=want
            if alpha>0: o+=path(d,'none',more=f'stroke="{p["sh"]}" stroke-opacity="{alpha:.4f}" stroke-width="{2*r:.2f}"')
        return f'<g clip-path="url(#{q}{c})">{o}</g>'
    edge=lambda d,c:f'<g clip-path="url(#{q}{c})">{path(d,"none",more=f'stroke="url(#{q}e)" stroke-width="3.2"')}</g>'
    D=D.replace('<path d=',f'<path transform="{M}" d=')
    o=path(stem,f'url(#{q}s)')+shadow(L,34,.72,'cs')+edge(stem,'cs')
    o+=path(R,f'url(#{q}r)')+path(R,f'url(#{q}gr)')+shadow(L,26,.55,'cr')+edge(R,'cr')
    o+=path(L,f'url(#{q}l)')+path(L,f'url(#{q}gl)')+path(L,f'url(#{q}gb)')+edge(L,'cl')
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="{size}" height="{size}"><defs>{D}</defs>{o}</svg>'
AURORA=dict(id='a',l=[(0,'#B57BFF'),(.5,'#6D4BFF'),(1,'#2F6BFF')],r=[(0,'#48E0FF'),(.5,'#1C9BFF'),(1,'#1440C8')],s=[(0,'#2A3FD0'),(1,'#6A48F2')],hl='#FF9BE8',hr='#A8FFF0',hb='#35C6FF',sh='#0B1060',k='#B9C4FF')
CORAL=dict(id='c',l=[(0,'#FFB35C'),(.5,'#FF5C7A'),(1,'#C52BD6')],r=[(0,'#C08BFF'),(.5,'#7A45F5'),(1,'#3A22B8')],s=[(0,'#5A2BD0'),(1,'#8A55F5')],hl='#FFE48A',hr='#FFB8F2',hb='#FF7AD0',sh='#2A0A5E',k='#FFC9DD')
if __name__=='__main__':
    import resvg_py,io,os
    from PIL import Image
    def png(svg,n): return Image.open(io.BytesIO(bytes(resvg_py.svg_to_bytes(svg_string=svg,width=n,height=n)))).convert('RGBA')
    os.makedirs('output',exist_ok=True)
    SIZES=(16,20,24,32,40,48,64,128,256)
    S=Image.new('RGBA',(1360,900),'#F1F3F9'); S.paste('#1F1F1F',(0,450,1360,900))
    for c,(name,p) in enumerate((('aurora',AURORA),('coral',CORAL))):
        ims={n:png(icon(p,small=n<=24),n) for n in SIZES}
        open(f'output/afino-{name}.svg','w').write(icon(p)); open(f'output/afino-{name}-small.svg','w').write(icon(p,small=True))
        for n,im in ims.items(): im.save(f'output/afino-{name}-{n}.png')
        ims[256].save(f'output/afino-{name}.ico',sizes=[(n,n) for n in SIZES],append_images=[ims[n] for n in SIZES if n!=256])
        for y in (0,450):
            x=20+c*680; S.alpha_composite(ims[256],(x,y+10))
            for n in SIZES[:7]: S.alpha_composite(ims[n],(x,y+300)); x+=n+16
            x=300+c*680
            for n in (16,24): S.alpha_composite(ims[n].resize((n*8,n*8),0),(x,y+60)); x+=n*8+20
    S.save('/tmp/icone.png')
