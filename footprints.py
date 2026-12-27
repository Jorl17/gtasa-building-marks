"""Write the outlines of the buildings of Walk-in Rooms to the [Buildings] section of AppRecipes.BuildingMarks.ini.

    python footprints.py AppRecipes.WalkInRooms.ini

This is a step of building a package of Walk-in Rooms, after its settings are written (see build.sh). A new place needs nothing for it. We
use the kit of Walk-in Rooms, in the folder walk-in-rooms next to this one, to read the map and the models of the game. A place without a
line in the section gets the outline of its room from the add-on.

When the automatic outline of a place is wrong, add the right one to its place.json:

    "outline": [middle x, middle y, direction in degrees, half width, half depth]

At the end we list each place whose outline looks wrong."""
import json
import math
import os
import re
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.join(HERE, '..', 'walk-in-rooms', 'kit')
OUT = os.path.join(HERE, '..', 'walk-in-rooms', 'out')
MARKS = os.path.join(HERE, 'AppRecipes.BuildingMarks.ini')
sys.path.insert(0, KIT)

import assets  # noqa: E402
import scene  # noqa: E402

MOST_TIMES_ROOM = 4   # a larger model is a block with several buildings, or has land around it
LONGEST_SIDE = 60     # metres
REACH = 60            # metres from the room to the origin of a building
FAR_REACH = 400       # the same for the model that a place changes, whose name we know
ROOM_MARGIN = 0.3     # metres that the add-on adds around the room of a place without a line
MOST_OVERLAP = 2      # square metres that the outlines of two places may have in common
TOLERANCE = 0.8       # metres. The box of a room contains a margin of 0.4 m, so it can stick out of a building with thin walls.
LOWEST_PART = 0.6     # of the height of the room that a model must have, so that a floor or a car park is not a building


def rooms(path):
    """(name, the seven numbers of Space) of each place. A [Room] without a name before it belongs to the place above it."""
    with open(path, encoding='latin1') as f:
        text = f.read()
    return [(name, [float(v) for v in space.split(',')]) for name, space in re.findall(r'^; (\S+)\n\[Room\d+\]\nSpace=(.+)$', text, re.M)]


def saved(name):
    """What the kit saved about a place, or nothing for a place that is not in its output folder."""
    path = os.path.join(OUT, name, 'place.json')
    if not os.path.exists(path):
        return {}
    with open(path) as f:
        return json.load(f)


def candidates(changed, x, y):
    """The models that can be the building of a place, with the one that the place changes first."""
    first = []
    for number, position, quaternion, _ in assets.near(x, y, FAR_REACH):
        if assets.models()[number][0] in changed:
            first.append(scene.place(number, position, quaternion))
    first.sort(key=lambda t: math.hypot(t.position[0] - x, t.position[1] - y))
    others = [t for t in scene.around(x, y, REACH) if t.name not in changed and not t.name.startswith('ar_')]
    return first, others


def outline(thing, space):
    """The building as (x, y, degrees, half width, half depth), or None when this model cannot be the building around the room."""
    x, y, degrees, half_width, half_depth, bottom, top = space
    if not thing.parts:
        return None
    points = np.vstack([p.v for p in thing.parts])
    low, high = points.min(0), points.max(0)
    size = high - low
    turn = math.radians(degrees)
    along, across = np.array([math.cos(turn), math.sin(turn), 0]), np.array([-math.sin(turn), math.cos(turn), 0])
    corners = np.array([[x, y, thing.position[2]] + a * half_width * along + b * half_depth * across for a in (-1, 1) for b in (-1, 1)])
    local = thing.local(corners)[:, :2]
    if (local < low[:2] - TOLERANCE).any() or (local > high[:2] + TOLERANCE).any():
        return None
    room, area = 4 * half_width * half_depth, size[0] * size[1]
    if area > MOST_TIMES_ROOM * room or size[:2].max() > LONGEST_SIDE:
        return None
    if min(thing.position[2] + high[2], top) - max(thing.position[2] + low[2], bottom) < LOWEST_PART * (top - bottom):
        return None
    # The box of the room can be a little larger than the model, and the mark must contain both.
    low, high = np.minimum(low[:2], local.min(0)), np.maximum(high[:2], local.max(0))
    middle = thing.world([*(low + high) / 2, 0])
    return middle[0], middle[1], math.degrees(math.atan2(thing.rows[0, 1], thing.rows[0, 0])), *(high - low) / 2


def building(changed, space):
    """(model with its position, outline) of the building of a place, or None. Among several other models, the smallest one counts."""
    first, others = candidates(changed, *space[:2])
    for group in (first, others):
        found = [('%s at %.0f, %.0f' % (t.name, *t.position[:2]), o) for t in group for o in [outline(t, space)] if o]
        if found:
            return min(found, key=lambda q: q[1][3] * q[1][4])
    return None


def outlines(places):
    """name -> (where it is from, outline) of the places that get a line. A building
    with several places is not the outline of one of them, so these places keep the outlines of their rooms."""
    out = {}
    for name, space in places:
        place = saved(name)
        found = ('place.json', tuple(place['outline'])) if place.get('outline') else building(place.get('replace', []), space)
        if found:
            out[name] = found
    shared = {name for name, (_, shape) in out.items() if any(other != name and contains(shape, *s[:2]) for other, s in places)}
    return {name: q for name, q in out.items() if q[0] == 'place.json' or name not in shared}


def contains(shape, x, y):
    turn = math.radians(shape[2])
    east, north = x - shape[0], y - shape[1]
    return abs(east * math.cos(turn) + north * math.sin(turn)) < shape[3] and abs(north * math.cos(turn) - east * math.sin(turn)) < shape[4]


def corners(shape):
    x, y, degrees, half_width, half_depth = shape
    turn = math.radians(degrees)
    along, across = np.array([math.cos(turn), math.sin(turn)]) * half_width, np.array([-math.sin(turn), math.cos(turn)]) * half_depth
    return [np.array([x, y]) + a * along + b * across for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]


def common_area(one, other):
    """The square metres that two outlines have in common."""
    cross = lambda a, b: a[0] * b[1] - a[1] * b[0]
    shape, sides = corners(one), corners(other)
    for a, b in zip(sides, sides[1:] + sides[:1]):
        inside, out = [cross(b - a, p - a) for p in shape], []
        for i, p in enumerate(shape):
            k = (i + 1) % len(shape)
            if inside[i] >= 0:
                out.append(p)
            if (inside[i] >= 0) != (inside[k] >= 0):
                out.append(p + (shape[k] - p) * inside[i] / (inside[i] - inside[k]))
        shape = out
    return sum(cross(p, q) for p, q in zip(shape, shape[1:] + shape[:1])) / 2


def problems(places, found):
    """A sentence for each outline that looks wrong."""
    drawn = {name: found[name][1] if name in found else (*s[:3], s[3] + ROOM_MARGIN, s[4] + ROOM_MARGIN) for name, s in places}
    out = []
    for name, space in places:
        x, y, degrees, half_width, half_depth = shape = drawn[name]
        room = (*space[:3], space[3] - TOLERANCE, space[4] - TOLERANCE)
        missing = 4 * room[3] * room[4] - common_area(room, shape)
        if missing > 0.5:
            out.append('%s: %.0f square metres of the room are outside the outline' % (name, missing))
        if 2 * max(half_width, half_depth) > LONGEST_SIDE:
            out.append('%s: %.0f x %.0f metres is larger than a building' % (name, 2 * half_width, 2 * half_depth))
    names = list(drawn)
    for i, one in enumerate(names):
        for other in names[i + 1:]:
            a, b = drawn[one], drawn[other]
            if math.hypot(a[0] - b[0], a[1] - b[1]) > math.hypot(*a[3:]) + math.hypot(*b[3:]):
                continue
            common = common_area(a, b)
            if common > MOST_OVERLAP:
                out.append('%s and %s: %.0f square metres are in both outlines' % (one, other, common))
    return out


def main():
    places = rooms(sys.argv[1])
    found = outlines(places)
    for name, space in places:
        if name in found:
            model, shape = found[name]
            print('%-24s %-34s %.1f times the room' % (name, model, shape[3] * shape[4] / space[3] / space[4]))
        else:
            print('%-24s (the room)' % name)
    lines = ['%s=%s\n' % (name, ', '.join('%.2f' % v for v in shape)) for name, (_, shape) in found.items()]
    with open(MARKS) as f:
        settings = f.read().split('\n[Buildings]')[0].rstrip('\n')
    with open(MARKS, 'w', newline='\n') as f:
        f.write(settings + '\n\n[Buildings]\n; footprints.py writes this section. The numbers are the middle, the direction in degrees, half the width '
                'and half the depth.\n' + ''.join(lines))
    print('%d of %d places have the outline of their building' % (len(lines), len(places)))
    wrong = problems(places, found)
    print('%d outlines look wrong%s' % (len(wrong), ':' if wrong else ''))
    for line in wrong:
        print('  ' + line)


if __name__ == '__main__':
    main()
