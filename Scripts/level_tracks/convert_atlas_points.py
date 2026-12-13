"""Developer's archive (FRYDIS-12/<track>/main.csv, shortcut.csv) -> Scripts/level_tracks/data/<NN>_main.csv:
x, y, z, width, air in metres; y to the RIGHT of the start direction (the archive's y is to the left)."""
import csv, sys, os, math, glob
src, dst = sys.argv[1], sys.argv[2]
for folder in sorted(glob.glob(src + "/*/")):
    number = os.path.basename(folder.rstrip("/\\"))[:2]
    for kind in ("main", "shortcut"):
        path = folder + kind + ".csv"
        if not os.path.exists(path):
            continue
        with open(path) as handle, open(os.path.join(dst, "%s_%s.csv" % (number, kind)), "w", newline="") as out:
            out.write("x,y,z,width,air\n")
            for row in csv.DictReader(handle):
                width = math.dist((float(row["left_x_m"]), float(row["left_y_m"]), float(row["left_z_m"])),
                                  (float(row["right_x_m"]), float(row["right_y_m"]), float(row["right_z_m"])))
                out.write("%.3f,%.3f,%.3f,%.2f,%d\n" % (float(row["x_m"]), -float(row["y_m"]), float(row["z_m"]), width, round(float(row["air"]))))

# Track 11 is a run from A to B. The race knows closed laps only, so a return road is added: from B a wide
# half circle, a straight back beside the corridor and a half circle into A (flat, the corridor's width).
LEAD_IN = 120.0


def close_open_run(path, radius, step=1.5):
    rows = [line.strip().split(",") for line in open(path)][1:]
    pts = [(float(r[0]), float(r[1])) for r in rows]
    if math.dist(pts[0], pts[-1]) < 1.0:
        return
    width = rows[-1][3]
    def heading(a, b): return math.atan2(b[1] - a[1], b[0] - a[0])
    h_end, h_start = heading(pts[-6], pts[-1]), heading(pts[0], pts[5])
    best = None
    for turn in (1.0, -1.0):                      # both half circles to the right (+1) or to the left (-1)
        c1 = (pts[-1][0] - math.sin(h_end) * radius * turn, pts[-1][1] + math.cos(h_end) * radius * turn)
        # The return road reaches the start straight LEAD_IN before A, so the grid stands on a straight.
        entry = (pts[0][0] - math.cos(h_start) * LEAD_IN, pts[0][1] - math.sin(h_start) * LEAD_IN)
        c2 = (entry[0] - math.sin(h_start) * radius * turn, entry[1] + math.cos(h_start) * radius * turn)
        along = heading(c1, c2)                   # the straight between two equal circles is parallel to their centres
        out = []
        def arc(centre, a_from, a_to):
            sweep = ((a_to - a_from) * turn) % (2.0 * math.pi)
            count = max(2, int(radius * sweep / step))
            for i in range(1, count + 1):
                a = a_from + turn * sweep * i / count
                out.append((centre[0] + math.sin(a) * radius * turn, centre[1] - math.cos(a) * radius * turn))
        arc(c1, h_end, along)
        length = math.dist(c1, c2)
        start = out[-1]
        for i in range(1, int(length / step) + 1):
            out.append((start[0] + math.cos(along) * length * i / int(length / step), start[1] + math.sin(along) * length * i / int(length / step)))
        arc(c2, along, h_start)
        for i in range(1, int(LEAD_IN / step)):
            out.append((entry[0] + math.cos(h_start) * step * i, entry[1] + math.sin(h_start) * step * i))
        out.append(pts[0])
        clear = min(math.dist(p, q) for p in out[40:-40:20] for q in pts[::20])
        if best is None or clear > best[0]:
            best = (clear, out)
    z = rows[-1][2]
    with open(path, "a", newline="") as handle:
        for x, y in best[1]:
            handle.write("%.3f,%.3f,%s,%s,0\n" % (x, y, z, width))
    print("closed", os.path.basename(path), "with a return road of %d points, %.0f m clear of the corridor" % (len(best[1]), best[0]))

close_open_run(os.path.join(dst, "11_main.csv"), 260.0)
