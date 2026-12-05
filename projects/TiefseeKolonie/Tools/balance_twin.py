# Balance twin of the C++ economy (keep in sync with TKEconomy.cpp). Greedy idle buyer, no clicks.
# Run: python3 Tools/balance_twin.py  -> minutes per run, lava, relics, veins.
import math
T=[(15,1.10,1),(200,1.11,8),(4000,1.12,90),(90000,1.13,1100),(2.5e6,1.14,16000)]
U=[(1500,1),(8000,1),(30000,2),(120000,2),(1.5e6,3),(2e7,4),(2e8,4)]
MS=[25,50,100,200,300,400,500,750,1000]
VC=[1,2,4,7,12]; VORDER=[2,1,0,3,4]  # glow core first
def mm(n): return 2**sum(n>=m for m in MS)
def cost(t,n): return T[t][0]*T[t][1]**n
lava=spent=0; relics=set(); veins=set(); eruptions=0
for run in range(1,11):
    cash,life,own,light,t=15.0,0.0,[0]*5,100.0,0.0
    up={0,1,2} if 1 in veins else set()
    if 5 in relics: own[0]=10
    wreck=180; wrecks=2 if 4 in veins else 1; tiers=[]
    while t<6*3600:
        deep=max([i for i in range(5) if own[i]]+[-1])
        if own[1]:
            decay=(0.3+0.35*deep)*(0.5 if 0 in up else 1)
            light=min(100,max(30 if 1 in relics else 0,light+(0.025*own[1]-decay)))
            L=light; lm=0.5+0.5*L/30 if L<30 else 1+(1 if 5 in up else .25)*(L-30)/70
        else: lm=1
        prod=sum(T[i][2]*own[i]*mm(own[i])*(4 if i==0 and 3 in up else 1)*(3 if i==4 and 6 in up else 1)*(1.5 if 0 in relics else 1) for i in range(5))
        prod*=lm*(1+(0.35 if 2 in veins else 0.25)*lava)
        if 0 in veins: prod+=max(1+0.5*sum(own),prod)/2
        cash+=prod; life+=prod; t+=1
        if eruptions and len(relics)<6 and wrecks>0:
            wreck-=1
            if wreck<=0: relics.add(min(set(range(6))-relics)); wrecks-=1; wreck=180
        for u,(c,r) in enumerate(U):
            if u not in up and own[r] and cash>=c: cash-=c; up.add(u)
        while True:
            b=max(range(5),key=lambda i:T[i][2]*mm(own[i]+1)/cost(i,own[i])); c=cost(b,own[b])
            if cash<c: break
            cash-=c; own[b]+=1
            if own[b]==1: tiers.append(round(t/60,1))
        gain=math.floor(math.sqrt(life/1e7))
        # erupt once the gain would at least double lava (or first time at 2)
        if gain>=2 and gain>=max(2,lava): break
    lava+=gain; eruptions+=1
    for v in VORDER:
        if v not in veins and lava-spent>=VC[len(veins)]: spent+=VC[len(veins)]; veins.add(v)
    print(f"run {run}: {t/60:5.1f} min, +{gain} lava (total {lava}), tiers at {tiers}, relics {len(relics)}, veins {sorted(veins)}")
