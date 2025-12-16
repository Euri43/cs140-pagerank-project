import os
import re
import matplotlib.pyplot as plt

BASE_DIR = "part-1-outputs"
STRUCTURES = ["forest", "connected", "full", "random"]
THREADS = list(range(1, 11))

duration_pattern = re.compile(r"Duration:\s+(\d+)\s+ms")

plt.figure(figsize=(10, 6))

for struct in STRUCTURES:
    times = []

    for t in THREADS:
        log_file = os.path.join(
            BASE_DIR, struct, f"log_threads_{t}.txt"
        )

        with open(log_file, "r") as f:
            content = f.read()

        match = duration_pattern.search(content)
        if match:
            times.append(int(match.group(1)))
        else:
            times.append(None)

    plt.plot(THREADS, times, marker="o", label=struct)

plt.xlabel("Number of Threads")
plt.ylabel("Execution Time (ms)")
plt.title("Parallelized Grep Runtime vs Thread Count")
plt.legend()
plt.grid(True)

plt.tight_layout()
plt.savefig("part1_runtime_comparison.png")
plt.show()
