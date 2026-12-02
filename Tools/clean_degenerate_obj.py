"""Remove triangles that collapse after OBJ coordinate export rounding."""
from pathlib import Path

source = Path(__file__).resolve().parents[1] / "Objects" / "lotus_lowpoly.obj"
temporary = source.with_suffix(".cleaning")
positions = []
removed = 0
with source.open("r", encoding="utf-8", errors="replace") as reader, temporary.open("w", encoding="utf-8") as writer:
    for line in reader:
        if line.startswith("v "):
            positions.append(tuple(map(float, line.split()[1:4])))
        elif line.startswith("f "):
            indices = [int(item.split("/")[0]) - 1 for item in line.split()[1:]]
            if len(indices) == 3:
                a, b, c = (positions[i] for i in indices)
                u = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
                v = (c[0] - a[0], c[1] - a[1], c[2] - a[2])
                cross = (u[1] * v[2] - u[2] * v[1],
                         u[2] * v[0] - u[0] * v[2],
                         u[0] * v[1] - u[1] * v[0])
                if sum(x * x for x in cross) < 1e-22:
                    removed += 1
                    continue
        writer.write(line)
temporary.replace(source)
print(f"Removed {removed} collapsed exported faces from {source}")
