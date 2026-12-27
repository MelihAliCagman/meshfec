"""sim_link.csv -> sim_link.png (patlama uzunlugu basina bir grafik)."""
import csv
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

veri = defaultdict(lambda: defaultdict(list))
with open("sim_link.csv") as f:
    for r in csv.DictReader(f):
        veri[float(r["patlama"])][int(r["m"])].append((int(r["kayip"]), float(r["teslim"])))

fig, eksenler = plt.subplots(1, len(veri), figsize=(5 * len(veri), 4), sharey=True)
for ax, (patlama, seriler) in zip(eksenler, sorted(veri.items())):
    for m, noktalar in sorted(seriler.items()):
        ax.plot(*zip(*noktalar), marker="o", ms=3, label=f"m={m}" + (" (FEC yok)" if m == 0 else ""))
    ax.set_title(f"ortalama patlama = {patlama:g} paket")
    ax.set_xlabel("paket kaybi (%)")
    ax.grid(alpha=0.3)
eksenler[0].set_ylabel("kare teslim orani (%)")
eksenler[0].legend()
fig.tight_layout()
fig.savefig("sim_link.png", dpi=120)
print("sim_link.png yazildi")
