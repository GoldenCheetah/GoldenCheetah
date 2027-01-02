from lib import *; import lib,html
from collections import Counter
from uc_data import *; from model_data import load,cases
from c_data import LINK
U='Use cases'
_,F=load(); FN=[dict(f) for f in sorted(F,key=lambda f:(f['object'],f['verb']))]
for i,(c,w) in FIX.items(): FN[i].update(call=c,why=w)
for i,(c,w) in DEC.items(): assert FN[i]['call']=='ask'; FN[i].update(call=c,why=w)
for i,f in enumerate(FN): f['i']=i
fx=lambda s:html.escape(s.replace("'",'’').replace(' - ',', '))
_s=sorted(i for a in AS for i in R(a[4])); assert _s==[i for i in range(len(FN)) if i not in OUT],'every function once'
FN_=[f for f in FN if f['i'] not in OUT]
K,_,_=cases(); KT={k['id']:fx(k['title']) for k in K}
A={a[0]:dict(id=a[0],ob=a[1],t=a[2],d=a[3],f=[FN[i] for i in R(a[4])]) for a in AS}
T=[dict(id=i,ob=ob,t=t,d=d,v=v,a=a.split(),pg=pg,st=st.split(),cv=[c for c in CV if i in c[2].split()]) for ob,l in TO for i,t,d,v,a,pg,st in l]; TI={t['id']:t for t in T}
assert all(x in TI for c in CV for x in c[2].split())
for a in A.values():
    a['to']=[t for t in T if a['id'] in t['a']]; a['v']='Goes' if not a['to'] else CH_ if any(t['v']!=ST for t in a['to']) else ST; a['n']=Counter(f['call'] for f in a['f'])
fc=Counter(f['call'] for f in FN_); dead=sum(f['reach']=='dead' for f in FN_); tv=Counter(t['v'] for t in T); av=Counter(a['v'] for a in A.values())
OBS=[o for o,_ in TO]
chip=lambda v:f'<span class="x-v v-{v.lower()}">{v}</span>'
ul=lambda l:'<ul class="x-ul">'+''.join(f'<li>{x}</li>' for x in l)+'</ul>'
CW={'stays':'Stays','changes':'Changes','goes':'Goes','ask':'Your call'}
print('use cases',len(T),dict(tv),'| today',len(A),dict(av),'| functions',dict(fc))
# ---------- what changes
ch('uc-sum',U,'What is new, what changes, what goes','GC as it is, beside GC4 as the model says it should be.')
p(f'GC4 has <b>{len(T)} use cases</b>. GC has {len(A)} today, built from {len(FN_):,} separate things that it can do, each one read from the source. All of them are on <a href="#asis">this list</a>, so nothing gets lost without somebody deciding. {dead} of them don’t work, or can’t be reached.')
tab(['','In GC4','What it means'],[
[chip(NEW),f'<b>{tv[NEW]}</b>','GC has nothing like it'],
[chip(CH_),f'<b>{tv[CH_]}</b>','It’s there today, and is done differently, or joined to something it wasn’t'],
[chip(ST),f'<b>{tv[ST]}</b>','It does the same as now. It may look different']],'x-vt')
h('Object by object')
rows=[]
for ob in OBS:
    c=Counter(t['v'] for t in T if t['ob']==ob); g=[a for a in A.values() if a['ob']==ob]; gf=sum(a['n']['goes'] for a in g)
    rows.append([f'<a href="#cases--{ob.lower()}"><b>{ob}</b></a>']+[str(c[v] or '') for v in(NEW,CH_,ST)]+[f'<a href="#asis--{ob.lower()}">{len(g)}</a>' if g else 'None',str(gf or '')])
rows.append(['<b>All</b>']+[f'<b>{tv[v]}</b>' for v in(NEW,CH_,ST)]+[f'<b>{len(A)}</b>',f'<b>{fc["goes"]}</b>']); assert not fc['ask']
tab(['','New','Changes','Stays','Use cases in GC today','Parts that go'],rows,'x-num')
p('<b>It falls into two halves.</b> Activities, charts, workouts and data are nearly all there, and have to be tidied and joined up. The coach is entirely new, and so is most of the athlete and the event.')
h('Conversation by conversation','Each is a string of use cases. This is what has to exist before you can have it.')
rows=[]
for i,n,l in CV:
    u=[TI[x] for x in l.split()]; c=Counter(t['v'] for t in u)
    rows.append([f'<a href="#{i}"><b>{n}</b></a>',str(len(u))]+[str(c[v] or '') for v in(NEW,CH_,ST)])
tab(['','Use cases','New','Changes','Stays'],rows,'x-num')
inc={x for c in CV for x in c[2].split()}; out=[t for t in T if t['id'] not in inc]
p(f'{len(inc)} of the {len(T)} come up in a conversation. The other {len(out)} are things you do on your own, such as putting a recording right or changing a chart.')
h('What was decided','On 1 January 2027. No use case goes completely. What goes is smaller than that.')
tab(['','Today','In GC4'],[
['<b>A to E for an event</b>','A letter for how much it matters','What the event is <i>for</i>: the real point, a rehearsal, a bit of fun. <b>The letter stays, in small, beside it</b>'],
['<b>Targets for LTS, CP and FTP</b>','Typed on an event','Targets for demands. A target for load only if you train by it'],
['<b>How well you kept to the plan</b>','Early, on time, late, missed, as percentages','A sentence about the sessions that matter. No score'],
['<b>Comparing two athletes</b>','You can set one beside another','It stays. The other one may be you, in another year'],
['<b>Web pages</b>','A chart like any other, in any view','<b>Kept.</b> Only in a tab of their own, and never on a dashboard'],
['<b>Your own riding screens in HTML</b>','Any web page you write','Riding dashboards in their place'],
['<b>Saving</b>','By hand, and it asks when you close','Nearly everything is kept as you go, with Undo. Only a recording you’ve changed waits for you']])
h3('And the smaller ones')
V={'stays':ST,'changes':CH_,'goes':'Goes'}
tab(['','The decision',''],[[f'<b>{fx(FN[i]["n"])}</b>',w,chip(V[c])] for i,(c,w) in sorted(DEC.items(),key=lambda x:['stays','changes','goes'].index(x[1][0]))],'x-qs')
h('Parts that go',f'{fc["goes"]} things, from use cases that mostly stay. Press one to see them.')
for a in A.values():
    g=[f for f in a['f'] if f['call']=='goes']
    if g: raw(f'<details class="x-case"><summary><span><b>{a["t"]}</b><small>{a["ob"]}</small></span><span class="x-n">{len(g)}</span></summary><div class="x-cb"><table><tbody>'+''.join(f'<tr><td>{fx(f["n"])}</td><td>{fx(f["why"])}</td></tr>' for f in g)+'</tbody></table></div></details>')
# ---------- to be
ch('cases',U,'Every use case','What people come to do in GC4, by object. Press one to see what it grows out of, and where it comes up.')
raw('<div class="x-bar" id="uv">'+''.join(f'<button type="button" data-v="{v}" aria-pressed="{"false" if v else "true"}">{l}</button>' for v,l in [('',f'All {len(T)}'),(NEW,f'New, {tv[NEW]}'),(CH_,f'Changes, {tv[CH_]}'),(ST,f'Stays, {tv[ST]}')])+'<label class="x-sel">In <select id="uc"><option value="">any conversation</option>'+''.join(f'<option value="{i}">{n}</option>' for i,n,_ in CV)+'<option value="-">no conversation</option></select></label></div>')
for ob in OBS:
    raw(f'<section class="x-cg"><div class="x-t"><h2 id="cases--{ob.lower()}"><a href="#{LINK[ob]}">{ob}</a></h2></div>')
    for t in [t for t in T if t['ob']==ob]:
        b=''
        if t['a']: b+='<p><b>In GC today.</b></p>'+ul([f'<a href="#asis-{x}">{A[x]["t"]}</a>. {A[x]["d"]}' for x in t['a']])
        else: b+='<p><b>In GC today.</b> Nothing like it.</p>'
        if t['cv']: b+='<p><b>It comes up in</b> '+', '.join(f'<a href="#{i}">{n}</a>' for i,n,_ in t['cv'])+'.</p>'
        b+=f'<p><b>More about it</b> in <a href="#{t["pg"]}">@@T:{t["pg"]}@@</a>.</p>' if t['pg'] not in [c[0] for c in t['cv']] else ''
        if t['st']: b+='<p><b>In people’s words.</b></p>'+ul([f'<a href="#case-{x}">{KT[x]}</a>' for x in t['st']])
        raw(f'<details class="x-case" id="{t["id"]}" data-v="{t["v"]}" data-c="{" ".join(c[0] for c in t["cv"]) or "-"}"><summary><span><b>{t["t"]}</b><small>{t["d"]}</small></span>{chip(t["v"])}</summary><div class="x-cb">{b}</div></details>')
    raw('</section>')
# ---------- as is
ch('asis',U,'What GC does today',f'{len(A)} use cases, read from the source, with every one of the {len(FN_):,} things they’re made of, and what becomes of each.')
p(f'Of the {len(FN_):,}, <b>{fc["stays"]}</b> stay as they are, <b>{fc["changes"]}</b> change and <b>{fc["goes"]}</b> go. <a href="#sweep">Everything GC does</a> has the same list to search, with where each is in the code.')
for ob in OBS:
    g=[a for a in A.values() if a['ob']==ob]
    raw(f'<section class="x-cg"><div class="x-t"><h2 id="asis--{ob.lower()}">{ob}</h2>'+('' if g else '<p>Nothing. GC keeps records, and gives no advice.</p>')+'</div>')
    for a in g:
        b='<p><b>In GC4</b> it becomes:</p>'+ul([f'<a href="#{t["id"]}">{t["t"]}</a> {chip(t["v"])}' for t in a['to']]) if a['to'] else '<p><b>In GC4</b> there is nothing in its place. </p>'
        for k in('goes','changes','stays'):
            l=[f for f in a['f'] if f['call']==k]
            if l: b+=f'<p><b>{CW[k]}</b>, {len(l)}</p>'+ul([fx(f['n']) for f in l])
        raw(f'<details class="x-case" id="asis-{a["id"]}"><summary><span><b>{a["t"]}</b><small>{a["d"]}</small></span>{chip(a["v"])}</summary><div class="x-cb">{b}</div></details>')
    raw('</section>')
# ---------- each conversation says what it is made of
for i,n,l in CV:
    c=[x for x in lib.CH if x['id']==i][0]; was=lib.cur; lib.cur=c
    u=[TI[x] for x in l.split()]
    h('The use cases in it',f'What has to exist before this conversation can happen, roughly in the order it comes up.')
    tab(['','What GC4 has to do',''],[[f'<a href="#{t["id"]}"><b>{t["t"]}</b></a>',t['d'],chip(t['v'])] for t in u],'x-uct')
    lib.cur=was
