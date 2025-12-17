import os
import re
import matplotlib.pyplot as plt

BASE_DIR = "part-1-outputs"
STRUCTURES = ["forest", "connected", "full", "random"]
THREAD_RANGE = range(1, 11)  # Threads 1 to 10

# Consistent colors per structure
STRUCT_COLORS = {
    "forest": "tab:blue",
    "connected": "tab:orange",
    "full": "tab:green",
    "random": "tab:red",
}

def extract_time_ms(log_path):
    """Extract duration in milliseconds from a log file."""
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
    threads = []
    times = []

    for t in THREAD_RANGE:
        log_file = os.path.join(struct_dir, f"log_{struct}_{t}.txt")
        if not os.path.exists(log_file):
            print(f"[WARNING] Missing log file: {log_file}")
            continue

        time_ms = extract_time_ms(log_file)
        if time_ms is not None:
            threads.append(t)
            times.append(time_ms)

    if not times:
        print(f"[WARNING] No timing data for {struct}")
        continue

    # Sort threads and times just in case
    threads, times = zip(*sorted(zip(threads, times)))
    all_data[struct] = (threads, times)

    # Individual plot (use consistent color)
    plt.figure()
    plt.plot(
        threads,
        times,
        marker="o",
        color=STRUCT_COLORS[struct],
        label=struct,
    )
    plt.xlabel("Number of Threads")
    plt.ylabel("Execution Time (ms)")
    plt.title(f"Runtime vs Threads ({struct})")
    plt.grid(True)
    plt.tight_layout()
    out_file = os.path.join(BASE_DIR, f"{struct}_runtime.png")
    plt.savefig(out_file)
    plt.close()
    print(f"[OK] Saved {out_file}")

# Combined plot
plt.figure()
for struct in STRUCTURES:
    if struct in all_data:
        threads, times = all_data[struct]
        plt.plot(
            threads,
            times,
            marker="o",
            label=struct,
            color=STRUCT_COLORS[struct],
        )

plt.xlabel("Number of Threads")
plt.ylabel("Execution Time (ms)")
plt.title("Parallel Grep Runtime vs Number of Threads")
plt.grid(True)
plt.legend()
plt.tight_layout()
combined_file = os.path.join(BASE_DIR, "all_structures_runtime.png")
plt.savefig(combined_file)
plt.close()
print(f"[OK] Saved combined plot: {combined_file}")
