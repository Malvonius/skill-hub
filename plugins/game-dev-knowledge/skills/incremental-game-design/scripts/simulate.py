#!/usr/bin/env python3
"""Greedy idle-economy simulator: buys the generator with the best production per cost.

Usage: python3 simulate.py [config.json]   (no arg = built-in example)
Config: {"start_cash": 10, "goal": 1e9, "max_seconds": 86400,
         "generators": [{"name": "Duck", "cost": 10, "rate": 1.10, "prod": 2}, ...]}
Prints the time each generator count milestone (1, 10, 25, 50, 100...) is reached and time to goal.
"""
import json, math, sys

EXAMPLE = {"start_cash": 10, "goal": 1e9, "max_seconds": 7 * 86400,
           "generators": [{"name": "Duck", "cost": 10, "rate": 1.10, "prod": 2},
                          {"name": "Pond", "cost": 1_000, "rate": 1.12, "prod": 100},
                          {"name": "Lake", "cost": 100_000, "rate": 1.14, "prod": 5_000}]}
MILESTONES = {1, 10, 25, 50, 100, 200, 300, 400, 500}


def next_cost(g, owned):
    return g["cost"] * g["rate"] ** owned


def simulate(cfg):
    gens, owned = cfg["generators"], [0] * len(cfg["generators"])
    cash, t, log = float(cfg["start_cash"]), 0.0, []
    while cash < cfg["goal"] and t < cfg["max_seconds"]:
        income = sum(g["prod"] * n for g, n in zip(gens, owned))
        # best value = most production per unit cost; ties go to cheaper
        i = max(range(len(gens)), key=lambda j: (gens[j]["prod"] / next_cost(gens[j], owned[j]), -next_cost(gens[j], owned[j])))
        cost = next_cost(gens[i], owned[i])
        if cash < cost:
            if income <= 0:
                break  # stuck: cannot afford anything and earn nothing
            wait = min((cost - cash) / income, (cfg["goal"] - cash) / income)
            t, cash = t + wait, cash + income * wait
            if cash < cost:
                continue  # reached goal while waiting
        cash -= cost
        owned[i] += 1
        if owned[i] in MILESTONES:
            log.append((t, gens[i]["name"], owned[i]))
    return t, cash, owned, log


def fmt(s):
    return f"{s:.0f}s" if s < 120 else f"{s/60:.1f}m" if s < 7200 else f"{s/3600:.1f}h" if s < 172800 else f"{s/86400:.1f}d"


if __name__ == "__main__":
    cfg = json.load(open(sys.argv[1])) if len(sys.argv) > 1 else EXAMPLE
    t, cash, owned, log = simulate(cfg)
    for when, name, n in log:
        print(f"{fmt(when):>8}  {name} x{n}")
    status = "goal reached" if cash >= cfg["goal"] else "stopped (time limit or stuck)"
    print(f"{fmt(t):>8}  {status}; owned {dict(zip((g['name'] for g in cfg['generators']), owned))}")
    # self-check: closed-form bulk cost equals summed single costs
    g = EXAMPLE["generators"][0]
    bulk = g["cost"] * g["rate"] ** 5 * (g["rate"] ** 10 - 1) / (g["rate"] - 1)
    assert math.isclose(bulk, sum(next_cost(g, n) for n in range(5, 15)))
