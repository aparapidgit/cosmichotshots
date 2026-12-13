"""
Level track 12, "Grand Prix Nova" (Celestial Heights; shape and heights from the developer's atlas: data/12_main.csv).
The capital at night: out of the stadium onto the boulevards, round the reactor, the tunnel, up onto the
rooftops (an open edge), and the last jump back in front of the stands.
"""
NAME = "Track_L12"
DISPLAY_NAME = "Grand Prix Nova"
ROAD_WIDTH_M = 20.0
ROAD_COLOUR = "#3c3f58"
DEFAULT_LAPS = 3
THEME = "GrandPrixNova"
CENTRE_LINE = "12_main.csv"

# 87 m: with a ramp of 4 m the cars came down a few metres short of the far side.
JUMPS = {0: dict(hub=4990.0, hub_across=True, ramp=(5054.0, 9.0), run_up=180.0)}
LEFT = [(3460.0, 3740.0, "open")]
RIGHT = []
TUNNELS = [(2465.0, 2610.0)]
ZONES = [("TurboHub", 300.0, 0.0), ("GravityAbyss", 600.0, 6.0), ("SpectralTower", 1500.0, 0.0), ("TurboHub", 2000.0, 0.0),
         ("WarpGate", 3320.0, 0.0), ("ArrowsPad", 3600.0, 0.0), ("MeteorCluster", 4470.0, 0.0), ("EnergyDock", 4640.0, 0.0)]
BOXES = "auto"
