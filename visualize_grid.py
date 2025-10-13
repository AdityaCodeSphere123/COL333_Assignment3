# visualize_grid.py
# Usage: python3 visualize_grid.py <prefix>
# Reads <prefix>.grid (matrix of '.' or integers), and creates <prefix>.png visualizing each metro line
# Requires matplotlib and numpy:
#    pip install matplotlib numpy

import sys
import os
import numpy as np
import matplotlib.pyplot as plt
from matplotlib import colors

if len(sys.argv) != 2:
    print("Usage: python3 visualize_grid.py <prefix>")
    sys.exit(1)

prefix = sys.argv[1]
grid_file = prefix + ".grid"
out_png = prefix + ".png"

if not os.path.exists(grid_file):
    print("Cannot find", grid_file)
    sys.exit(1)

# Read grid
with open(grid_file, 'r') as f:
    lines = [line.strip() for line in f if line.strip()]

grid = []
max_line = -1
for row in lines:
    parts = row.split()
    r = []
    for p in parts:
        if p == '.':
            r.append(-1)
        else:
            try:
                val = int(p)
                r.append(val)
                if val > max_line: max_line = val
            except:
                r.append(-1)
    grid.append(r)

grid = np.array(grid)  # shape: (M, N) rows x cols
M, N = grid.shape

# create a colormap with distinct colors for each line index 0..max_line
nlines = max_line + 1 if max_line >= 0 else 0
# We'll create a ListedColormap where -1 (empty) maps to white
cmap_list = []
# index 0 in cmap will be reserved for empty
cmap_list.append((1.0,1.0,1.0))  # white for empty
# generate distinct colors using tab20 + additional using hsv if needed
import matplotlib
base = list(matplotlib.cm.get_cmap('tab20').colors)
for i in range(nlines):
    cmap_list.append(base[i % len(base)])
# create colormap
cmap = colors.ListedColormap(cmap_list)
# create an integer grid for colormap indexing: shift by +1 so -1 -> 0, 0->1, etc.
viz = grid + 1

# Plot
fig, ax = plt.subplots(figsize=(max(4, N/2), max(4, M/2)))
im = ax.imshow(viz, cmap=cmap, origin='upper', interpolation='nearest')

# build legend mapping each line to color
handles = []
labels = []
if nlines > 0:
    for li in range(nlines):
        color = cmap_list[li+1]
        handles.append(plt.Rectangle((0,0),1,1, color=color))
        labels.append(f"Line {li}")
# add empty legend entry
handles.insert(0, plt.Rectangle((0,0),1,1, color=cmap_list[0]))
labels.insert(0, "Empty")

ax.set_xticks(np.arange(N))
ax.set_yticks(np.arange(M))
ax.set_xticklabels(np.arange(0,N))
ax.set_yticklabels(np.arange(0,M))
ax.set_xticks(np.arange(-.5, N, 1), minor=True)
ax.set_yticks(np.arange(-.5, M, 1), minor=True)
ax.grid(which='minor', color='gray', linestyle='-', linewidth=0.5)
ax.tick_params(which='both', bottom=False, left=False, labelbottom=True, labelleft=True)

# annotate start/ends by checking .city file if available (attempt to read)
city_file = prefix + ".city"
starts = {}
ends = {}
if os.path.exists(city_file):
    with open(city_file, 'r') as f:
        tokens = f.read().split()
    # find problem type then N M K J ... then K lines of start/end
    if len(tokens) >= 5:
        idx = 0
        ptype = int(tokens[idx]); idx += 1
        if ptype == 1:
            Nf = int(tokens[idx]); Mf = int(tokens[idx+1]); Kf = int(tokens[idx+2]); Jf = int(tokens[idx+3]); idx += 4
        else:
            Nf = int(tokens[idx]); Mf = int(tokens[idx+1]); Kf = int(tokens[idx+2]); Jf = int(tokens[idx+3]); Pf = int(tokens[idx+4]); idx += 5
        # read Kf start/end pairs
        for li in range(Kf):
            if idx+3 < len(tokens):
                sx = int(tokens[idx]); sy = int(tokens[idx+1]); ex = int(tokens[idx+2]); ey = int(tokens[idx+3])
                idx += 4
                starts[(sy,sx)] = li
                ends[(ey,ex)] = li

# place markers for S/E
for (r,c), li in starts.items():
    if 0 <= r < M and 0 <= c < N:
        ax.text(c, r, f"S{li}", va='center', ha='center', fontsize=8, fontweight='bold', color='black')
for (r,c), li in ends.items():
    if 0 <= r < M and 0 <= c < N:
        ax.text(c, r, f"E{li}", va='center', ha='center', fontsize=8, fontweight='bold', color='black')

# legend
ax.legend(handles, labels, bbox_to_anchor=(1.05, 1), loc='upper left', borderaxespad=0.)

plt.title(f"Metro map visualization: {prefix}")
plt.tight_layout()
plt.savefig(out_png, dpi=200)
print("Saved visualization to", out_png)
