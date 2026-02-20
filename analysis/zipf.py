import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


def load_frequencies(path):
    freqs = []
    with open(path, "r", encoding="utf-8") as f:
        for line in f:
            parts = line.strip().split("\t")
            if len(parts) == 2:
                freqs.append(int(parts[1]))
    freqs.sort(reverse=True)
    return freqs


def main(freq_file, output_png):
    freqs = load_frequencies(freq_file)
    if not freqs:
        print("No frequency data found")
        return

    ranks = np.arange(1, len(freqs) + 1, dtype=float)
    frequencies = np.array(freqs, dtype=float)

    c = freqs[0]
    zipf_ideal = c / ranks

    fig, ax = plt.subplots(figsize=(10, 7))
    ax.loglog(ranks, frequencies, "b-", linewidth=0.8, label="Observed frequency", alpha=0.8)
    ax.loglog(ranks, zipf_ideal, "r--", linewidth=1.5, label=f"Zipf's law: f = {c}/r")
    ax.set_xlabel("Rank (log scale)", fontsize=12)
    ax.set_ylabel("Frequency (log scale)", fontsize=12)
    ax.set_title("Zipf's Law: Term Frequency Distribution", fontsize=14)
    ax.legend(fontsize=11)
    ax.grid(True, alpha=0.3, which="both")

    fig.tight_layout()
    fig.savefig(output_png, dpi=150)
    print(f"Saved Zipf plot to {output_png}")
    print(f"Total unique terms: {len(freqs)}")
    print(f"Most frequent term count: {freqs[0]}")
    print(f"Least frequent term count: {freqs[-1]}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <freq_file> <output_png>")
        sys.exit(1)
    main(sys.argv[1], sys.argv[2])
