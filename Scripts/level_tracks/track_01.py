"""
Level track 1, "Frydis Valley" (Emerald Haven; shape, heights and widths from the developer's atlas: data/01_*.csv).
Anticlockwise. Meadow and wind turbines, the dunes, the fork at the Blossom Tree (the main road goes round
the outside, the shorter road through the inside is a BRANCH), the rock arch, the waterfalls, Crystal Bridge.
What stands on it (hubs, dock, ground beside the road, boxes) is Claude's placing.
"""
NAME = "Track_L01"
DISPLAY_NAME = "Frydis Valley"
ROAD_WIDTH_M = 35.0
ROAD_COLOUR = "#7fa86a"
DEFAULT_LAPS = 3
THEME = "Frydis"
CENTRE_LINE = "01_main.csv"
BRANCHES = [dict(points="01_shortcut.csv", leave_at=651.03, join_at=1216.77)]

# Ground beside the road: short grass drives as the road does, TALL grass ("Grass") is slow, sand only raises dust.
LEFT = [(2130.0, 2530.0, ("ShortGrass", 10.0)), (180.0, 540.0, ("Grass", 10.0)), (1330.0, 1870.0, ("ShortGrass", 10.0))]
RIGHT = [(2130.0, 2940.0, ("ShortGrass", 10.0)), (680.0, 1190.0, ("Sand", 12.0)), (1330.0, 1870.0, ("ShortGrass", 10.0))]
TUNNELS = [(1245.0, 1295.0)]          # the rock arch, just after the two roads have joined
ZONES = [("TurboHub", 300.0, 0.0), ("EnergyDock", 900.0, 8.0), ("TurboHub", 1010.0, 6.0),
         ("TurboHub", 1460.0, 0.0), ("TurboHub", 2110.0, 0.0)]
BOXES = "auto"
