# makes design-system/index.html from its own README, sections, tokens and components
import re,json,html,glob,os
from paths import DSP,ROOT
try: import markdown
except ImportError: raise SystemExit('pip install markdown, then run this again')
R=lambda p:open(DSP+p,encoding='utf-8').read()
def md(t,drop=True):
    t=re.sub(r'<folder>','&lt;folder&gt;',t); t=re.split(r'\n## Consuming this system',t)[0]
    t=re.sub(r'^> \*\*DRAFT\.\*\*[^\n]*\n','',t,flags=re.M)
    t=re.sub(r'([^\n-].*)\n(- )',lambda m:m[0] if m[1].lstrip().startswith(('- ','* ')) or m[1].startswith('  ') else m[1]+'\n\n'+m[2],t)
    h=markdown.markdown(t,extensions=['tables','sane_lists','fenced_code']); h=re.sub(r'^\s*<h1>.*?</h1>','',h) if drop else h
    h=re.sub(r'<table>','<div class="sc"><table>',h).replace('</table>','</table></div>')
    return re.sub(r'<code>(\w+)</code>',lambda m:f'<a href="#{m[1]}"><code>{m[1]}</code></a>' if m[1] in COMP else m[0],h)
COMP={}
for d in sorted(os.listdir(DSP+'components')):
    f=f'components/{d}/preview.html'
    if d=='Cover' or not os.path.exists(DSP+f): continue
    l=R(f).split('\n')[0]; g=re.search('group="([^"]*)"',l)[1]; w=re.search(r'width=(\d+)',l)
    COMP[d]=dict(g=html.unescape(g),h=int(re.search(r'height=(\d+)',l)[1]),w=int(w[1]) if w else 960)
SEC=[]
for f in sorted(glob.glob(DSP+'[0-9]*.md')):
    t=R(os.path.basename(f)); n=re.search(r'^# (.*)',t,re.M)[1]; SEC.append((re.sub(r'^\d+-|\.md$','',os.path.basename(f)),n,md(t)))
def sw(v): return f'<i style="background:{v}"></i><code>{v}</code>'
T=json.loads(R('tokens.json')); tk='<h2>Colour</h2><div class="sc"><table><thead><tr><th>Name</th><th>Dark</th><th>Light</th><th>What it’s for</th></tr></thead><tbody>'+''.join(f'<tr><td><code>{c["name"]}</code></td><td class="sw">{sw(c["value"]["dark"])}</td><td class="sw">{sw(c["value"]["light"])}</td><td>{c["usage"]}</td></tr>' for c in T['color']['tokens'])+'</tbody></table></div><h2>Type</h2><div class="sc"><table><thead><tr><th>Name</th><th>Size and weight</th><th>What it’s for</th></tr></thead><tbody>'+''.join(f'<tr><td><code>{s["name"]}</code></td><td>{s["fontSize"]} on {s["lineHeight"]}, {s["fontWeight"]}</td><td>{s.get("usage","")}</td></tr>' for g in T['type']['groups'] for s in g['styles'])+'</tbody></table></div>'
NM={'spacing':'Space','radius':'Corners','height':'Heights','width':'Widths'}
for k,v in T.items():
    if isinstance(v,dict) and k not in('color','type') and 'tokens' in v: tk+=f'<h2>{NM.get(k,k.capitalize())}</h2><div class="sc"><table><tbody>'+''.join(f'<tr><td><code>{x["name"]}</code></td><td>{x["value"]}</td><td>{x["usage"]}</td></tr>' for x in v['tokens'])+'</tbody></table></div>'
groups=[]; [groups.append(c['g']) for c in COMP.values() if c['g'] not in groups]
order=['Actions','Choosing','Entering','Navigation','Lists']; groups.sort(key=lambda g:(g.startswith('Charts:'),g=='Tiles',g=='Screens',g))
gid=lambda g:'g-'+re.sub(r'\W+','-',g.lower()).strip('-')
pages=[('start','What this is',md(R('README.md')),''),('values','Values',tk,'The same file, for a program to read, is <a href="tokens.json">tokens.json</a>, and for a page <a href="tokens.css">tokens.css</a>.')]+[(i,n,h,'') for i,n,h in SEC]
live=lambda c:f'<div class="lv" data-c="{c}" data-w="{COMP[c]["w"]}" data-h="{COMP[c]["h"]}"></div>'
body=''.join(f'<section id="{i}" hidden><h1>{n}</h1>{"<p class=lead>"+l+"</p>" if l else ""}<div class="md">{h}</div></section>' for i,n,h,l in pages)
for g in groups:
    cs=[c for c in COMP if COMP[c]['g']==g]
    body+=f'<section id="{gid(g)}" hidden><h1>{html.escape(g)}</h1><p class="lead">'+' · '.join(f'<a href="#{c}">{c}</a>' for c in cs)+'</p>'+''.join(f'<article id="{c}"><h2>{c}</h2>{live(c)}<div class="md c2">{md(R(f"components/{c}/README.md"))}</div></article>' for c in cs)+'</section>'
nav='<h2>The rules</h2>'+''.join(f'<a href="#{i}">{n}</a>' for i,n,_,_ in pages)+'<h2>The parts</h2>'+''.join(f'<a href="#{gid(g)}">{html.escape(g)}</a>' for g in groups)
page=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'ds_page.html'),encoding='utf-8').read().replace('@@NAV',nav).replace('@@BODY',body)
open(DSP+'index.html','w',encoding='utf-8').write(page)
ids=set(re.findall(r' id="([^"]+)"',page)); print('design system',len(pages)+len(groups),'pages',len(COMP),'parts',len(page)//1024,'KB, broken:',{x for x in re.findall(r'href="#([^"]+)"',page)}-ids)
