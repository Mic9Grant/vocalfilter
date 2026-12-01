# © 2026 Danvion Michael Grant — all rights reserved
# Parses the effect list (fxlist.txt) into cats.json
import re,sys,json
cats=[["Pitch, Harmony & Tuning FX (11-25)","Pitch shifting, harmonizing and tuning.",[]]]
for line in open(sys.argv[1],encoding='utf-8'):
    s=line.strip()
    if not s: continue
    m=re.match(r'^(\d+)\.\s+(.*)$',s)
    if m: cats.append([m.group(2),"",[]]); continue
    if ' — ' in s:
        n,d=s.split(' — ',1); cats[-1][2].append((n.strip(),d.strip())); continue
    if s in ("iZotope","MasteringBOX","Production Music Live","Mastering.com"): continue
    cats[-1][1]=s
json.dump(cats,open('cats.json','w'),ensure_ascii=False,indent=0)
for c in cats: print(len(c[2]),c[0])
