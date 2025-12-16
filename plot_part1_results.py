import os
import re
import matplotlib.pyplot as plt

BASE_DIR = "part-1-outputs"
STRUCTURES = ["forest", "connected", "full", "random"]

def extract_time_ms(log_path):
    with open(log_path, "r") as f:
        for line in f:
            match = re.search(r"Duration:\s*(\d+(?:\.\d+)?)\s*ms", line)
            if match:
                return float(match.group(1))
    return None

for struct in STRUCTURES:
    struct_dir = os.path.join(BASE_DIR, struct)

    threads = []
    times = []

    for t in range(1, 11):
        log_file = os.path.join(struct_dir, f"log_threads_{t}.txt")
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

    # Sort just in case some threads were missing
    threads, times = zip(*sorted(zip(threads, times)))

    plt.figure()
    plt.plot(threads, times, marker='o')
    plt.xlabel("Number of Threads")
    plt.ylabel("Execution Time (ms)")
    plt.title(f"Runtime vs Threads ({struct})")
    plt.grid(True)
    plt.tight_layout()

    out_file = os.path.join(BASE_DIR, f"{struct}_runtime.png")
    plt.savefig(out_file)
    plt.close()

    print(f"[OK] Saved {out_file}")
