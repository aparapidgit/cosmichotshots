"""
Level track 3, "Bloom Gardens" (Emerald Haven; shape, heights and widths from the developer's atlas: data/03_*.csv).
The fork at the lotus: to the left the shorter irrigation tunnel (a BRANCH, 12 m wide), to the right the long
open arc; the flower terraces (S-bends), the sharp corners round the botanical tower, a hairpin onto the line.
The tunnel's moving rings are not built.
"""
NAME = "Track_L03"
DISPLAY_NAME = "Bloom Gardens"
ROAD_WIDTH_M = 18.0
ROAD_COLOUR = "#7fb8a8"
DEFAULT_LAPS = 3
THEME = "BloomGardens"
CENTRE_LINE = "03_main.csv"
BRANCHES = [dict(points="03_shortcut.csv", leave_at=114.52, join_at=738.21)]

LEFT = []
RIGHT = [(440.0, 600.0, "open")]      # the open arc runs along the platform's edge
PATCHES = [(1110.0, 1150.0, 0.0, 6.0, "Water")]
ZONES = [("TurboHub", 300.0, 0.0), ("EnergyDock", 520.0, -3.0), ("TurboHub", 1905.0, 0.0)]
BOXES = "auto"
