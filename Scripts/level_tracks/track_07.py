"""
Level track 7, "Dust Storm" (Dust Frontier; shape and heights from the developer's atlas: data/07_main.csv).
Open desert: the dunes (a wavy road), the Dust Vortex, the buried turbines (rocks on the road), the chicane.
Sand beside the road drives as the road does and raises dust.
"""
NAME = "Track_L07"
DISPLAY_NAME = "Dust Storm"
ROAD_WIDTH_M = 21.0
ROAD_COLOUR = "#c08a4a"
DEFAULT_LAPS = 3
THEME = "DustStorm"
CENTRE_LINE = "07_main.csv"

LEFT = [(120.0, 640.0, ("Sand", 10.0)), (2480.0, 2620.0, ("Sand", 8.0))]
RIGHT = [(120.0, 640.0, ("Sand", 10.0)), (1240.0, 1560.0, ("Sand", 10.0))]
WAVES = [(720.0, 900.0, 0.8, 45.0)]
ROCKS = [(2110.0, -5.0, 3.0), (2210.0, 5.0, 3.0)]
ZONES = [("TurboHub", 300.0, 0.0), ("TurboHub", 1250.0, 0.0), ("DustVortex", 1450.0, 0.0),
         ("EnergyDock", 2550.0, 0.0), ("TurboHub", 2760.0, 0.0), ("TurboHub", 3450.0, 0.0)]
BOXES = "auto"
