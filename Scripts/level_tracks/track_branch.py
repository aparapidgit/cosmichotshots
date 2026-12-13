"""
Test map for a BRANCH: a road that leaves the main road, goes its own way and comes back to it further on.
Not a level track; not in track select.

The main road is a rounded rectangle, clockwise. The branch leaves the start straight, cuts through the middle
of the loop in an S (right, a counter-curve to the left, right again) and rejoins the far straight: about
550 m in place of 880 m of main road.
"""
from build_level_track import straight, arc, SOLVE

NAME = "Track_Branch"
DISPLAY_NAME = "Branch test"
ROAD_WIDTH_M = 18.0
ROAD_COLOUR = "#8f9296"
DEFAULT_LAPS = 2
THEME = "Branch"

PIECES = [
    straight(400.0),
    arc(120.0, 90.0),
    straight(200.0),
    arc(120.0, 90.0),
    straight(500.0),
    arc(120.0, 90.0),
    straight(200.0),
    arc(120.0, 90.0),
    straight(100.0),
]

BRANCHES = [
    dict(leave_at=250.0, join_at=1130.0, width=12.0, pieces=[
        arc(70.0, 120.0),
        straight(SOLVE),
        arc(70.0, -60.0),
        straight(SOLVE),
        arc(70.0, 120.0),
    ]),
]
