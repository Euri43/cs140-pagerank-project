import os
import re
import matplotlib.pyplot as plt

BASE_DIR = "part-2-outputs"
STRUCTURES = ["forest", "connected", "full", "random"]
NPROC_RANGE = range(1, 9)  # NPROC = 1 to 8 (Part 2 spec)

# Consistent colors per structure
STRUCT_COLORS = {
    "forest": "tab:blue",
    "connected": "tab:orange",
    "full": "tab:green",
    "random": "tab:red",
}

def extract_time_ms(log_path):
    """Extract PageRank duration in milliseconds from a log file."""
    with open(log_path, "r") as f:
        for line in f:
            match = re.search(r"Duration:\s*(\d+(?:\.\d+)?)\s*ms", line)
            if match:
                return float(match.group(1))
    return None

# Store data for combined plot
all_data = {}

for struct in STRUCTURES:
    struct_dir = os.path.join(BASE_DIR, struct)
    nprocs = []
    times = []

    for n in NPROC_RANGE:
        log_file = os.path.join(struct_dir, f"log_{struct}_{n}.txt")
        if not os.path.exists(log_file):
            print(f"[WARNING] Missing log file: {log_file}")
            continue

        time_ms = extract_time_ms(log_file)
        if time_ms is not None:
            nprocs.append(n)
            times.append(time_ms)

    if not times:
        print(f"[WARNING] No timing data for {struct}")
        continue

    # Sort data just in case
    nprocs, times = zip(*sorted(zip(nprocs, times)))
    all_data[struct] = (nprocs, times)

    # Per-structure plot
    plt.figure()
    plt.plot(
        nprocs,
        times,
        marker="o",
        color=STRUCT_COLORS[struct],
        label=struct,
    )
    plt.xlabel("Number of Processes (NPROC)")
    plt.ylabel("Execution Time (ms)")
    plt.title(f"PageRank Runtime vs NPROC ({struct})")
    plt.grid(True)
    plt.tight_layout()

    out_file = os.path.join(BASE_DIR, f"{struct}_pagerank_runtime.png")
    plt.savefig(out_file)
    plt.close()
    print(f"[OK] Saved {out_file}")

# Combined plot
plt.figure()
for struct, (nprocs, times) in all_data.items():
    plt.plot(
        nprocs,
        times,
        marker="o",
        label=struct,
        color=STRUCT_COLORS[struct],
    )

plt.xlabel("Number of Processes (NPROC)")
plt.ylabel("Execution Time (ms)")
plt.title("Parallel PageRank Runtime vs Number of Processes")
plt.grid(True)
plt.legend()
plt.tight_layout()

combined_file = os.path.join(BASE_DIR, "all_structures_pagerank_runtime.png")
plt.savefig(combined_file)
plt.close()
print(f"[OK] Saved combined plot: {combined_file}")
