#!/usr/bin/env python3
"""Exact reference check of KPR for parametric minimum cuts on mixed forests.

See docs/KPR_PARAMETRIC_FLOWS.md. Arcs (u, v) of a mixed forest carry a capacity
c_uv (finite, or None for +infinity = hard precedence). KPR's forward pass clips
each message to [-c_kq, c_qk]; the backward pass sets
x_k = min(max(x_parent, lambda^-_k), lambda^+_k). The script checks, against
enumeration of all subsets, that S(lambda) = {v : x_v >= lambda} maximizes
    Phi(S) = sum_{v in S} (p_v - lambda w_v) - sum_{u in S, v not in S} c_uv
at every breakpoint, between breakpoints and beyond them, and checks the value
formula of every block. Explicit piecewise-linear messages with Fractions; no
heaps (this is a checker, not the O(n log n) implementation).
"""
import random, itertools
from fractions import Fraction as F
INF=None
# pwl function: list of pieces (start, a, b), first start=None (=-inf), sorted
def evalf(f,z):
    cur=f[0]
    for p in f:
        if p[0] is None or p[0]<=z: cur=p
    return cur[1]*z+cur[2]
def fsum(fs):
    starts=sorted({p[0] for f in fs for p in f if p[0] is not None})
    pts=[None]+starts; out=[]
    for i,s in enumerate(pts):
        a=b=0
        for f in fs:
            cur=f[0]
            for p in f:
                if p[0] is None or (s is not None and p[0]<=s): cur=p
            a+=cur[1]; b+=cur[2]
        out.append((s,a,b))
    return out
def solve(f,t):  # f strictly increasing, find z with f(z)=t
    for i,(s,a,b) in enumerate(f):
        e=f[i+1][0] if i+1<len(f) else None
        if a==0: continue
        z=F(t-b,a)
        if (s is None or z>=s) and (e is None or z<=e): return z
    raise Exception
def clip(f,lo,hi):
    cuts=[]
    if lo is not None: cuts.append(solve(f,lo))
    if hi is not None: cuts.append(solve(f,hi))
    starts=sorted({p[0] for p in f if p[0] is not None}|set(cuts))
    out=[]
    for s in [None]+starts:
        # piece active right after s
        z = (s+F(1,10**9)) if s is not None else (min(starts)-1 if starts else F(0))
        cur=f[0]
        for p in f:
            if p[0] is None or (s is not None and p[0]<=s): cur=p
        v=cur[1]*z+cur[2]
        if lo is not None and v<lo: out.append((s,0,lo))
        elif hi is not None and v>hi: out.append((s,0,hi))
        else: out.append((s,cur[1],cur[2]))
    return out
def kpr(n,p,w,cap,edges_parent,order,children):
    mh={}; m={}
    for k in reversed(order):
        f=fsum([[(None,w[k],-p[k])]]+[m[c] for c in children[k]])
        mh[k]=f
        q=edges_parent.get(k)
        if q is None: continue
        ckq=cap.get((k,q),0); cqk=cap.get((q,k),0)
        m[k]=clip(f,None if ckq==INF else -ckq, None if cqk==INF else cqk)
    x={}
    for k in order:
        q=edges_parent.get(k)
        if q is None: x[k]=solve(mh[k],0); continue
        ckq=cap.get((k,q),0); cqk=cap.get((q,k),0)
        lm=None if ckq==INF else solve(mh[k],-ckq)
        lp=None if cqk==INF else solve(mh[k],cqk)
        v=x[q]
        if lm is not None: v=max(v,lm)
        if lp is not None: v=min(v,lp)
        x[k]=v
    return x
random.seed(1); bad=0; tests=0
for trial in range(400):
    n=random.randint(1,7)
    par={i:random.randrange(i) for i in range(1,n)}
    cap={}
    for k,q in par.items():
        r=random.random()
        choices=[]
        if r<0.4: choices=[(k,q)]
        elif r<0.8: choices=[(q,k)]
        else: choices=[(k,q),(q,k)]
        for e in choices: cap[e]= INF if random.random()<0.25 else random.randint(0,6)
    p=[random.randint(-9,9) for _ in range(n)]; w=[random.randint(1,5) for _ in range(n)]
    children={i:[k for k in par if par[k]==i] for i in range(n)}
    x=kpr(n,p,w,cap,par,list(range(n)),children)
    def val(S,lam):
        v=sum(p[i]-lam*w[i] for i in S)
        for (u,vv),c in cap.items():
            if u in S and vv not in S:
                if c==INF: return None
                v-=c
        return v
    lams=sorted(set(x.values())); probe=set(lams)
    for i in range(len(lams)-1): probe.add((lams[i]+lams[i+1])/2)
    probe|={lams[0]-1,lams[-1]+1}
    for lam in probe:
        best=max(v for r in range(n+1) for S in itertools.combinations(range(n),r) if (v:=val(set(S),lam)) is not None)
        S={i for i in range(n) if x[i]>=lam}
        tests+=1
        if val(S,lam)!=best: bad+=1; print('BAD',trial,lam,x,best,val(S,lam)); break
    # level-set value formula
    for t in lams:
        L={i for i in range(n) if x[i]==t}
        # connected components of L in the forest
        comps=[]; seen=set()
        for s0 in L:
            if s0 in seen: continue
            C={s0}; st=[s0]
            while st:
                u=st.pop()
                for k,q in par.items():
                    for a,b in ((k,q),(q,k)):
                        if a==u and b in L and b not in C: C.add(b); st.append(b)
            seen|=C; comps.append(C)
        for C in comps:
            num=sum(p[i] for i in C)
            for (u,v),c in cap.items():
                if c==INF or c==0: continue
                if u in C and v not in C and x[v]<t: num-=c
                if v in C and u not in C and x[u]>t: num+=c
            if F(num,sum(w[i] for i in C))!=t: bad+=1; print('LEVEL BAD',trial,t,C)
print('tests',tests,'bad',bad)
