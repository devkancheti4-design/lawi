"""test.py -- held-out test: ASK each skill on test pages the add-on never saw.
Right = the answer is one of the page's infobox answers. Baselines: no add-on; most common fine-tune answer."""
import json, os, subprocess
from collections import Counter, defaultdict
HERE = os.path.dirname(os.path.abspath(__file__)); STORE = os.environ.get('LAWI_STORE', HERE + '/store.wrs')
SK = json.load(open(HERE + '/' + os.environ.get('SKILLS', 'data/skills.json'))); ADD = HERE + '/' + os.environ.get('ADDONS', 'addons'); addons = [ADD + '/%s.law' % s for s in SK]
tot = Counter()
for sk, d in SK.items():
    truth = defaultdict(set)
    for x, y in d['test']: truth[x].add(y)
    xs = sorted(truth)
    out = subprocess.run([HERE + '/lawi', STORE] + addons, input=''.join('ASK\t%s\t%s\n' % (sk, x) for x in xs), capture_output=True, text=True).stdout.splitlines()
    r = w = s = 0
    for x, line in zip(xs, out):
        if line.startswith('DONT_KNOW'): s += 1
        elif line.split('  [path:')[0] in truth[x]: r += 1
        else: w += 1
    common = Counter(y for _, y in d['tune']).most_common(1)[0][0]; b = sum(common in truth[x] for x in xs)
    feats = subprocess.run([HERE + '/lawi', STORE] + addons, input=''.join('FEATS\t%s\t%s\n' % (sk, x) for x in xs), capture_output=True, text=True).stdout.splitlines()
    hr = hw = 0
    for x, line in zip(xs, feats):   # hand rule: the one candidate named in the infobox AND in the skill's categories
        pick = [it.split(' ', 1)[1] for it in line.split('\t') if it and (int(it.split(' ', 1)[0]) & 5) == 5]
        if len(pick) == 1: hr += pick[0] in truth[x]; hw += pick[0] not in truth[x]
    tot.update(dict(hr=hr, hw=hw))
    none = subprocess.run([HERE + '/lawi', STORE], input='ASK\t%s\t%s\n' % (sk, xs[0]), capture_output=True, text=True).stdout.strip()
    print('%-9s held-out %3d | law add-on: right %3d wrong %3d DONT_KNOW %3d (precision %s) | hand rule right %3d wrong %3d | most-common right %3d' % (
        sk, len(xs), r, w, s, '%.0f%%' % (100 * r / (r + w)) if r + w else '-', hr, hw, b))
    tot.update(dict(n=len(xs), r=r, w=w, s=s, b=b))
print('ALL       held-out %d | law add-ons: right %d wrong %d DONT_KNOW %d (precision %.0f%%) | hand rule right %d wrong %d | most-common right %d' % (
    tot['n'], tot['r'], tot['w'], tot['s'], 100 * tot['r'] / max(1, tot['r'] + tot['w']), tot['hr'], tot['hw'], tot['b']))
