"""skills.py -- the six test skills: X -> Y where Y is the page named by X's infobox field. Split by a hash of X:
even = fine-tune examples, odd = held-out test (sealed until the add-ons are frozen)."""
import re, sys, json, zlib
sys.path.insert(0, '.')
from store import Store
import os
FIELDS = json.loads(os.environ['FIELDS']) if 'FIELDS' in os.environ else dict(country='country', language='language', genre='genre', developer='developer', party='party', director='director')
OUTF = os.environ.get('SKILLS', 'data/skills.json')
S = Store(os.environ.get('LAWI_STORE', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'store.wrs')))
out = {k: {'tune': [], 'test': []} for k in FIELDS}
for x in range(S.NP):
    for kv in S.facts(x):
        if len(kv) != 2: continue
        k = kv[0].strip().lower()
        for sk, f in FIELDS.items():
            if k != f: continue
            v = re.sub(r'\[\[([^|\]]+)(\|[^\]]*)?\]\]', r'\1', kv[1]).strip(); y = S.page(v)
            if y < 0 or y == x: continue
            xn = S.name(x); split = 'tune' if zlib.crc32(xn.encode()) % 2 == 0 else 'test'
            out[sk][split].append((xn, S.name(y)))
for sk in out:
    for sp in out[sk]: out[sk][sp] = sorted(set(out[sk][sp]))
json.dump(out, open(OUTF, 'w'), indent=0)
for sk in out: print(sk, 'tune', len(out[sk]['tune']), 'test', len(out[sk]['test']))
