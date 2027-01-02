from lib import *
import refs_data as D,re,html
ch('references','References','References','The papers, books and articles that this book leans on, where each one is used, and how much of it was read.')
p('GoldenCheetah has always used published science where there is some. That only means something if you can go and look, so here it all is. If you think we’ve read one of these wrongly, say so. We’d rather be put right.')
h('How these were read')
p('Many of these are old friends. The team has known them for years, GC already runs on some of them, and some of the authors have helped to build it, Philip Skiba among them.','For this design, though, it was Claude, an AI, that chose them, read them and wrote down what they say. <b>The GoldenCheetah team hasn’t yet verified that it got them right. We will.</b> So each one says how much of it was read, and most were only read as an abstract: the short summary that the authors write. An abstract leaves out the awkward parts.')
p('In January 2027 each paper was found again in PubMed or Crossref, and for nearly all of them, what this book says was held against the abstract. That turned up mistakes, and they’ve been put right:')
rules([
('We’d made missing a week of training sound worse than it is.','For somebody who runs a marathon in about four hours, the cost is smaller than we said.'),
('We’d said that no mix of training is better.','The newest review says it may depend on who you are. Fitter people may do better polarised, and everybody else with a pyramid.'),
('We’d let one study sound surer than it was.','30 ordinary runners did a little better on mostly low training, and it could have been chance.'),
('We’d left out the awkward half of another.','Drawing people out, in place of telling them, hasn’t been shown to help by itself.')])
p('<b>GC4 won’t give anybody advice that rests on these until the team has verified what’s said here.</b>')
raw('<div id="refs-here"></div>')
KINDS=[('p','Papers',''),('g','Guidelines',''),('b','Books, and the methods GC uses',''),('w','Articles and blogs','Coaching knowledge, and not studies.')]
def cite(page,title):
    used={}
    def sec(m):
        cid=m[1]; seen=set(); b=m[0]
        def add(k):
            used.setdefault(k,[]); cid in used[k] or used[k].append(cid)
            return f' <a class="x-cite" href="#references--{D.sk(D.R[k])}">{html.escape(D.R[k]["cite"])}</a>'
        def link(a):
            k=D.find(html.unescape(a[1]))
            if not k: 
                assert 'claude.ai' in a[1] or 'goldencheetah' in a[1].lower(),a[1]
                return a[0]
            o=a[0].replace(a[1],html.escape(D.R[k]['url'],quote=True)) if 'link-training' not in a[1] else a[0]
            o=o.replace('<a ','<a target="_blank" rel="noopener" ',1)
            if k in seen: return o
            seen.add(k); return o+add(k)
        b=re.sub(r'<a [^>]*?href="(https?://[^"]+)"[^>]*>.*?</a>',link,b,flags=re.S)
        return re.sub(r'\s?\[\[(\w+)\]\]',lambda x:add(x[1]),b)
    page=re.sub(r'<section class="x-ch" id="(?!references")([^"]+)".*?</section>',sec,page,flags=re.S)
    left=set(D.R)-set(used); print('refs',len(D.R),'not used',left)
    sks=[D.sk(D.R[k]) for k in used]; assert len(set(sks))==len(sks),[x for x in sks if sks.count(x)>1]
    o=''
    for kind,t,sub in KINDS:
        rs=sorted([k for k in used if D.R[k]['k']==kind],key=lambda k:(re.sub(' [A-Z]+$','',D.sn(D.R[k])),D.R[k]['y']))
        o+=f'<div class="x-t"><h2 id="references--{kind}-list">{t}</h2>'+(f'<p class="x-sub">{sub}</p>' if sub else '')+'<ul class="x-refs">'
        for k in rs:
            r=D.R[k]; e=html.escape; A=r['au']; A=', '.join(A) if len(A)<=6 else ', '.join(A[:4])+' and others'
            v=e(r['j'])+(' '+e(r['v']) if r['v'] else '')+(', '+e(r['p'].replace('-','–')) if r['p'] else '')
            o+=f'<li id="references--{D.sk(r)}"><p><b>{e(A)}</b> ({e(r["y"])}). <a target="_blank" rel="noopener" href="{e(r["url"])}">{e(r["t"])}</a>{"" if r["t"][-1] in "?!" else "."} {v}.'+(f' <a target="_blank" rel="noopener" href="https://pmc.ncbi.nlm.nih.gov/articles/{r["pmc"]}/">Free to read</a>.' if r['pmc'] else '')+f'</p><p class="s"><b>Read:</b> {D.HOW[r["how"]].lower()}.'+(f' {r["note"]}.' if r['note'] else '')+' <b>Used in:</b> '+', '.join(f'<a href="#{c}">{title[c]}</a>' for c in used[k])+'</p></li>'
        o+='</ul></div>'
    assert '[[' not in re.sub(r'<script.*?</script>','',page,flags=re.S),re.findall(r'.{40}\[\[.{20}',page)[:3]
    return page.replace('<div id="refs-here"></div>',o)
