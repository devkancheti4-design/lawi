"""store.py -- read-only view of store.wrs (the 38.5 MB relation store) for building skills and tests."""
import numpy as np, struct
class Store:
    def __init__(self, path):
        m = open(path, 'rb').read(); assert m[:4] == b'WRS2'
        self.N, self.NP, self.NR, ns = struct.unpack('<iiii', m[4:20]); lens = struct.unpack('<%dq' % ns, m[20:20 + 8 * ns]); p = 20 + 8 * ns; S = []
        for L in lens: S.append(m[p:p + L]); p += L
        i32 = lambda b: np.frombuffer(b, dtype='<i4')
        self.name_off, self.names, self.out_off, self.out_ids = i32(S[0]), S[1], i32(S[3]), i32(S[4])
        self.cat_off, self.cat_ids, self.red, self.fact_off, self.f_off, self.fb = i32(S[5]), i32(S[6]), i32(S[7]), i32(S[8]), i32(S[9]), S[10]
        self._idx = None
    def name(self, i): return self.names[self.name_off[i]:self.name_off[i + 1]].decode('utf-8', 'replace')
    def idx(self):
        if self._idx is None: self._idx = {self.name(i): i for i in range(self.N)}
        return self._idx
    def page(self, s):
        i = self.idx().get(s)
        if i is None: return -1
        if self.NP <= i < self.NP + self.NR: i = int(self.red[i - self.NP])
        return i if 0 <= i < self.NP else -1
    def out(self, i): return self.out_ids[self.out_off[i]:self.out_off[i + 1]]
    def cats(self, i): return self.cat_ids[self.cat_off[i]:self.cat_off[i + 1]]
    def facts(self, i):
        return [self.fb[self.f_off[k]:self.f_off[k + 1]].decode('utf-8', 'replace').split('\t', 1) for k in range(self.fact_off[i], self.fact_off[i + 1])]
