"""Camera positions for capture_views.py: name, plan position in metres, pitch, yaw (0 north, 90 east)."""
EYES = 1.58
VIEWS = (
    ("living", (4.7, 4.4, EYES), -14, 235),
    ("living2", (0.9, 4.5, EYES), -12, 140),
    ("kitchen", (4.6, 5.4, EYES), -12, -45),
    ("hall", (5.75, 0.6, EYES), -4, 0),
    ("dad", (7.2, 3.5, EYES), -14, 120),
    ("bathroom", (6.9, 5.2, EYES), -12, 83),
    ("ellen", (6.9, 6.7, EYES), -14, 62),
    ("porch", (3.0, -8.0, EYES - 0.4), 3, 24),
    ("drive", (5.4, -3.2, EYES - 0.4), -5, 184),
    ("woods", (5.75, -13.5, EYES - 0.4), 3, 215),
)
