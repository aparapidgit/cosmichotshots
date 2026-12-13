"""
Level track 11, "Hyperdrive" (Celestial Heights; shape and heights from the developer's atlas: data/11_main.csv).
Spark's first flight: from Earth's orbit (A) through the crack of a huge asteroid to the magnetic anomaly (B,
4495 m). The atlas has a run from A to B; the race knows closed laps only, so a return road was added after B
(two wide half circles and a straight, in the data file) and the track is ONE lap. Three Meteor Clusters,
the narrow passage (two rocks), a rock tunnel.
"""
NAME = "Track_L11"
DISPLAY_NAME = "Hyperdrive"
ROAD_WIDTH_M = 24.0
ROAD_COLOUR = "#2a2f4a"
DEFAULT_LAPS = 1
THEME = "Hyperdrive"
CENTRE_LINE = "11_main.csv"

LEFT, RIGHT = [], []
TUNNELS = [(1450.0, 1650.0)]
ROCKS = [(2020.0, -9.0, 3.0), (2020.0, 9.0, 3.0)]
ZONES = [("TurboHub", 300.0, 0.0), ("MeteorCluster", 1060.0, 0.0), ("MeteorCluster", 1800.0, 0.0), ("MeteorCluster", 2350.0, 0.0),
         ("TurboHub", 2800.0, 0.0), ("EnergyDock", 3350.0, 0.0), ("WarpGate", 3550.0, 0.0), ("ArrowsPad", 4200.0, 0.0),
         ("TurboHub", 4800.0, 0.0), ("TurboHub", 5700.0, 0.0), ("EnergyDock", 6200.0, 0.0), ("TurboHub", 6700.0, 0.0),
         ("TurboHub", 7500.0, 0.0)]
BOXES = "auto"
