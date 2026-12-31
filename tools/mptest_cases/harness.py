"""The proof of the harness itself: a plain fight must stay in sync, and a key on in one copy alone must be caught."""
from mptest import Case

FIGHT = ["p{me}=Hussar*8@0.35,0.5", "p{op}=Pikeman*8@0.65,0.5", "go{me}=4@0.65,0.5"]


def fought(run):
    dead = 16 - sum(u[3] > 0 for name in ("Hussar", "Pikeman") for u in run.units(name))  # a corpse stays, with 0
    return run.need(dead > 0, f"{dead} of 16 units dead")


CASES = [
    Case("harness-fight", {}, FIGHT, {}, secs=30, snaps=(12,), modes=("on", "swap")),
    # Must FAIL: the dodge is a rule of the match, here on in one copy alone.
    Case("harness-desync", {"dodgeChance": "dodgeChance Hussar 50 notech"}, FIGHT, {"dodgeChance": fought}, secs=30, snaps=(12,),
         modes=("mixed",)),
]
