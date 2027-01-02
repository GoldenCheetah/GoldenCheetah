import re,html,json,os,markdown
from paths import *
G=DSP; IMG=OUT+'img/'
CH=[]; cur=None
ST={'built':'Built','next':'Next to build','drawn':'Designed, not built','research':'Needs research','idea':'An idea','most':'Built, but for the legend','part':'Partly built','ref':''}
def slug(s): return re.sub(r'-+','-',re.sub(r'[^a-z0-9]+','-',re.sub('<[^>]+>|&[a-z]+;','',s).lower())).strip('-')[:40]
def ch(id,part,title,lead,st='ref'):
    global cur
    cur=dict(id=id,part=part,title=title,lead=lead,st=st,b=[]); CH.append(cur)
def raw(s): cur['b'].append(s)
def txt(s): raw(f'<div class="x-t">{s}</div>')
def h(t,sub=''): txt(f'<h2 id="{cur["id"]}--{slug(t)}">{t}</h2>'+(f'<p class="x-sub">{sub}</p>' if sub else ''))
def h3(t): txt(f'<h3>{t}</h3>')
def p(*a): txt(''.join(f'<p>{x}</p>' for x in a))
def rules(items,cls='x-rules'): txt(f'<ul class="{cls}">'+''.join(f'<li><b>{a}</b> {b}</li>' if b else f'<li>{a}</li>' for a,b in [(i if isinstance(i,tuple) else (i,'')) for i in items])+'</ul>')
def _img(n,alt=''):
    alt=html.escape(re.sub('<[^>]+>','',alt),quote=True) or 'Screen'
    if n.startswith('m-'): return f'<img loading="lazy" src="img/{n}.webp" alt="{alt}">'
    for k in 'dl': assert os.path.exists(f'{IMG}{n}-{k}.webp'),n
    return f'<img loading="lazy" class="x-pic" data-n="{n}" alt="{alt}" width="1920" height="1259">'
def pic(n,cap=''): raw(f'<figure class="x-fig"><button type="button" class="x-zoom" aria-label="Make the picture larger">{_img(n,cap)}</button>'+(f'<figcaption>{cap}</figcaption>' if cap else '')+'</figure>')
def pics(*a): raw('<div class="x-two">'+''.join(f'<figure class="x-fig"><button type="button" class="x-zoom" aria-label="Make the picture larger">{_img(n,t+". "+c)}</button><figcaption><b>{t}.</b> {c}</figcaption></figure>' for n,t,c in a)+'</div>')
def tab(head,rows,cls=''): txt(f'<div class="x-scroll"><table class="{cls}"><thead><tr>'+''.join(f'<th>{x}</th>' for x in head)+'</tr></thead><tbody>'+''.join('<tr>'+''.join(f'<td>{x}</td>' for x in r)+'</tr>' for r in rows)+'</tbody></table></div>')
def now(t): txt(f'<p class="x-now"><b>GC today.</b> {t}</p>')
def note(t): txt(f'<p class="x-note">{t}</p>')
def uses(*n): txt('<p class="x-uses"><b>Parts it uses,</b> in the <a href="#parts-do">design system</a>: '+', '.join(n)+'</p>')
GROUP={}
def link(c): return f'<a href="#part-{c.lower()}">{c}</a>' if c in GROUP else f'<code>{c}</code>'
for c in sorted(os.listdir(G+'components')):
    if os.path.isdir(G+'components/'+c) and c!='Cover':
        s=open(G+f'components/{c}/preview.html').read(); GROUP[c]=re.search('group="([^"]*)"',s)[1]
def fixcodes(t): return re.sub(r'<code>([A-Z]\w+)</code>',lambda m: link(m[1]) if m[1] in GROUP else m[0],t)
def md(s,shift=1):
    o=markdown.markdown(s,extensions=['tables','sane_lists']); o=re.sub(r'<(/?)h([1-5])>',lambda m:f'<{m[1]}h{min(6,int(m[2])+shift)}>',o)
    o=re.sub(r'<h2>(.*?)</h2>',lambda m:f'<h2 id="{cur["id"]}--{slug(m[1])}">{m[1]}</h2>',o)
    o=o.replace('<table>','<div class="x-scroll"><table>').replace('</table>','</table></div>')
    return re.sub(r'<code>charts\.md</code>','<a href="#chart-rules">the chart rules</a>',fixcodes(o))
def mdf(s,shift=0): txt(md(s,shift))
JSx=[]
def comp(c):
    s=open(G+f'components/{c}/preview.html').read(); r=open(G+f'components/{c}/README.md').read()
    body=re.search(r'<body[^>]*>(.*)</body>',s,re.S)[1]
    for j in re.findall(r'<script>(.*?)</script>',body,re.S):
        if j not in JSx: JSx.append(j)
    body=re.sub(r'<script>.*?</script>','',body,flags=re.S)
    r=r
    sec=dict((a.strip(),b.strip()) for a,b in re.findall(r'^## (.+?)\n(.*?)(?=^## |\Z)',r,re.S|re.M)); summ=re.search(r'^# .*?\n\n(.*?)\n\n## ',r,re.S)[1]
    m=lambda k:md(sec.get(k,''),2)
    raw(f'<section class="x-comp" id="part-{c.lower()}"><div class="x-t"><h2>{c}</h2>{md(summ)}</div><div class="x-live">{body}</div><div class="x-t x-c2"><div><h4>When to use it</h4>{m("When to use it")}</div><div><h4>How it behaves</h4>{m("How it behaves")}</div></div><details class="x-t x-more"><summary>Keyboard, Qt, and what it replaces</summary><h4>Keyboard and screen reader</h4>{m("Keyboard and screen reader")}<h4>In Qt</h4>{m("In Qt")}<h4>Takes the place of</h4>{m("Takes the place of")}</details></section>')

BH=json.load(open(SRC+'inventory/board-heights.json')); BH['Onboard']=900; BH['Phone']=900; BH['ShapeB']=944
def board(n,cap='',title=''):
    raw(f'<figure class="x-fig x-wide"><div class="x-bd" data-b="{n}" data-h="{BH[n]}" data-t="{html.escape(title or n,quote=True)}"></div><figcaption>{cap} <button type="button" class="x-full" data-full="{n}">Open it full size</button></figcaption></figure>')
