# Idle economy math

## Formulas

| Thing | Formula | Typical values |
|---|---|---|
| Cost of next unit | `c0 * r^n` | r = 1.07-1.15; AdVenture Capitalist ~1.07-1.15 per business |
| Cost of k units | `c0 * r^n * (r^k - 1)/(r - 1)` | for buy x10/x100 |
| Max affordable | `floor(log(cash*(r-1)/(c0*r^n) + 1)/log(r))` | for "Buy Max" |
| Production | `p0 * n * Π multipliers` | linear in n |
| Milestone multipliers | x2 at 25/50/100/200... owned | keeps old generators relevant |
| Next tier | cost ~ x100, production ~ x30-x60 | each tier stays efficient for a while |
| Time to afford | `(cost - cash) / income` | show on the button |
| Prestige gain | `floor(k * sqrt(lifetime / scale))` or `floor(k * (lifetime/scale)^(1/3))` | sublinear |
| Prestige bonus | `+2%..+100%` per prestige point, additive or multiplicative | first reset should feel big |

Pecorella: costs exponential, production polynomial, so walls are inevitable; the cost curve and wall-breakers set the pacing. With a square-root prestige formula, doubling your prestige currency needs 4x the lifetime earnings (Pecorella estimates 3-4x in practice).

Triangular prestige (duck game): +100% at 1M total, +200% at 3M, +300% at 6M (each step 1M more than the last).

## Pacing targets (rules of thumb)

- First purchase within 10 seconds. First new generator within 1-2 minutes.
- First wall around 10-30 minutes; first prestige available soon after, with a tutorial.
- Run 2 reaches the run-1 wall in roughly a third of the time.
- Something new every 15-30 minutes; a new layer every few hours (or per hour in a short premium game).
- Daily-session idlers: ~10x power per day is normal (Pecorella).

## Balancing workflow

1. Put all numbers in data (CSV, JSON, Data Table), never hardcoded.
2. Run `scripts/simulate.py` with your generators; read time-to-milestone.
3. Look for dead zones (long waits with nothing to buy) and runaway zones (everything instant).
4. Graph log10(cash) vs time; aim for a sawtooth with steady upward trend.
5. Playtest; tune; repeat. Simulation finds holes, humans find boredom.
