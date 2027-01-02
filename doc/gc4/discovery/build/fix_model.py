from paths import *
p=OUT+'model.js'; s=open(p).read()
for a,b in [('Drawn, but only in version 2.','Drawn, and it needs its rules worked out.'),('Also version 2.','Drawn.'),('Runs from any day come with version 2.','Runs from any day too, with how sure each one is.'),('Drawn for heat work in version 2. It works today, so do not lose it in version 1.','Drawn for heat work.')]: print(a in s); s=s.replace(a,b)
open(p,'w').write(s)
