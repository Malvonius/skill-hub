# Balance twin of the C++ economy (keep in sync with TKEconomy.cpp). Greedy idle buyer, no clicks.
# Run: python3 Tools/balance_twin.py [lava_div=1e7] [lava_per_plate=2e6] [plate_bonus=1] [trench_gate=100] [hadal_gate=5000] [magma_stream=1500] [eternal_light=10000]
import math,sys
T=[(15,1.10,1),(200,1.11,8),(4000,1.12,90),(9e4,1.13,1100),(2.5e6,1.14,16000),
   (1e8,1.15,2.6e5),(5e9,1.16,4.5e6),(3e11,1.17,9e7)]
U=[(1500,1),(8000,1),(3e4,2),(1.2e5,2),(1.5e6,3),(2e7,4),(2e8,4),(2e10,5),(1e12,6),(8e13,7),(1e14,5),(1e15,5),(1e16,5),(1e17,5),(1e18,5)]
MS=[25,50,100,200,300,400,500,750,1000]
VC=[1,2,4,7,12]
LAVA_DIV=float(sys.argv[1]) if len(sys.argv)>1 else 1e7
DRIFT_NEED=float(sys.argv[2]) if len(sys.argv)>2 else 2e6
PL_BONUS=float(sys.argv[3]) if len(sys.argv)>3 else 1.0
GATE=float(sys.argv[4]) if len(sys.argv)>4 else 100
M6=float(sys.argv[5]) if len(sys.argv)>5 else 5000
MS2=float(sys.argv[6]) if len(sys.argv)>6 else 1500
MS3=float(sys.argv[7]) if len(sys.argv)>7 else 10000
def mm(n): return 2**sum(n>=m for m in MS)
def cost(t,n): return T[t][0]*T[t][1]**n
lava=spent=0; best=0; relics=set(); veins=set(); eruptions=0; platten=0; drifts=0; total=0
log=[]
while total<14*3600:
    best=max(best,lava)
    ntier=5+(1 if (best>=GATE or drifts) else 0)+(1 if (best>=M6 or drifts) else 0)+(1 if drifts>=1 else 0)
    cash,life,own,light,t=15.0,0.0,[0]*8,100.0,0.0
    up={0,1,2} if 1 in veins else set()
    if 5 in relics: own[0]=10
    wreck=180; wrecks=2 if 4 in veins else 1
    while t<8*3600:
        deep=max([i for i in range(8) if own[i]]+[-1])
        lm=1
        if own[1]:
            decay=(0.3+0.35*min(deep,4))*(0.5 if 0 in up else 1)
            light=min(100,max(30 if 1 in relics else 0,light+(0.025*own[1]-decay)))
            L=100 if best>=MS3 else light; lm=0.5+0.5*L/30 if L<30 else 1+(1 if 5 in up else .25)*(L-30)/70
        prod=sum(T[i][2]*own[i]*mm(own[i])*(4 if i==0 and 3 in up else 1)*(3 if i==4 and 6 in up else 1)*(3 if i==5 and 7 in up else 1)*(3 if i==6 and 8 in up else 1)*(2 if 9 in up else 1)*2**sum(1 for k in range(10,15) if k in up) for i in range(8))*(1.5 if 0 in relics else 1)
        prod*=lm*(1+(1.4 if 2 in veins else 1.0)*lava**0.5)*(1+PL_BONUS*platten**0.5)
        if 0 in veins: prod+=max(1+0.5*sum(own),prod)/2
        cash+=prod; life+=prod; t+=1
        if eruptions and len(relics)<6 and wrecks>0:
            wreck-=1
            if wreck<=0: relics.add(min(set(range(6))-relics)); wrecks-=1; wreck=180
        for u,(c,r) in enumerate(U):
            if u not in up and own[r] and cash>=c: cash-=c; up.add(u)
        while True:
            b=max(range(ntier),key=lambda i:T[i][2]*mm(own[i]+1)/cost(i,own[i])); c=cost(b,own[b])
            if cash<c: break
            cash-=c; own[b]+=1
        gain=math.floor(math.sqrt(life/LAVA_DIV)*(1+platten**0.5)*(1.5 if best>=MS2 else 1))
        if gain>=2 and gain>=max(2,lava): break
    total+=t; lava+=gain; eruptions+=1
    for v in [2,1,0,3,4]:
        if v not in veins and lava-spent>=VC[len(veins)]: spent+=VC[len(veins)]; veins.add(v)
    ev=f"{total/3600:5.2f}h run {t/60:6.1f}m lava {lava:.3g} deep {deep}"
    # drift: when lava >= need * 4^drifts and gain doubles platten
    pg=math.floor(math.sqrt(lava/DRIFT_NEED))
    if pg>=1 and pg>=max(1,platten):
        platten+=pg; drifts+=1; lava=spent=0; veins=set(); eruptions=eruptions  # relics kept
        ev+=f"  DRIFT -> platten {platten}"
    log.append(ev)
for e in log: print(e)
