"""Local survey of the summit. X runs north wing to south wing, Y through the halls."""
import math
from mathutils import Vector as V


RIGHT = V((1.5, -9.5, 0)).normalized()
FORWARD = V((9.5, 1.5, 0)).normalized()
# Body width, barrel depth, clear inner radius, spring, arch rise, eaves and roof rise.
WINGS = {
    24: (7.95, 6.80, 2.32, 2.18, 2.18, 7.45, 4.52),
    23: (10.55, 8.10, 3.02, 2.65, 3.06, 10.55, 8.35),
    19: (8.55, 7.15, 2.50, 2.38, 2.65, 8.04, 6.85),
}


def courtyard(n, center, routes):
    """One contiguous paved T-shaped apron, from the west cross street to the east sill."""
    half = 3.72
    west, street, mouth = -10.30, -7.70, -4.73
    _, depth, radius, *_ = WINGS[n]
    lane, east = radius + .18, depth / 2 + 1.1
    exit_edge = (n, 25)
    openings = {
        24: ([], [], [((23, 24), street)]),
        23: ([((21, 23), -1.78), ((20, 23), 1.78)], [((23, 24), street)], [((19, 23), street)]),
        19: ([((20, 19), -1.78), ((16, 19), 1.78)], [((19, 23), street)], [((17, 19), -6.55)]),
    }
    front, left, right = openings[n]

    def world(x, y):
        return center + RIGHT*x + FORWARD*y

    def socket(edge, x, y, direction, inside):
        r = routes[edge]
        r[n] = (world(x, y), direction)
        r.setdefault('inside_apron', {})[n] = [world(*p) for p in inside]
        return r['w'] / 2

    outline = ([(-half,-7.70),(-3.25,-8.67),(-2.19,-9.43),(-.64,-9.80),(1.85,-9.80)]
               if n==24 else [(-half, west)])
    for edge, x in front:
        w = socket(edge, x, west, -FORWARD, [(0, mouth), (x*.75, street)])
        outline.extend([(x-w, west), (x+w, west)])
    outline.append((half, -9.47 if n==24 else west))
    for edge, y in right:
        w = socket(edge, half, y, RIGHT, [(0, mouth), (0, y)])
        outline.extend([(half, y-w), (half, y+w)])
    w = socket(exit_edge, 0, east, FORWARD, [])
    outline.extend([(half, mouth), (lane, mouth), (lane, east-.68), (w, east),
                    (-w, east), (-lane, east-.68), (-lane, mouth), (-half, mouth)])
    for edge, y in reversed(left):
        w = socket(edge, -half, y, -RIGHT, [(0, mouth), (0, y)])
        outline.extend([(-half, y+w), (-half, y-w)])
    return [world(*p) for p in outline]


def dock_cavern_roads(center, polygon, routes):
    """Dock the three approaches against the surveyed, splayed cavern threshold."""
    for n,degrees in ((24,-166),(23,-101),(19,-36)):
        route=routes[n,25];width=route['w'];angle=math.radians(degrees)
        outward=V((math.cos(angle),math.sin(angle),0));across=V((-outward.y,outward.x,0))
        rim=[((p-center).dot(across),(p-center).dot(outward)) for p in polygon]

        def boundary(x):
            hits=[]
            for (x0,y0),(x1,y1) in zip(rim,rim[1:]+rim[:1]):
                if min(x0,x1)-1e-6<=x<=max(x0,x1)+1e-6 and abs(x1-x0)>1e-6:
                    hits.append(y0+(y1-y0)*(x-x0)/(x1-x0))
            return max(hits)

        radius=boundary(0)
        route[25]=(center+outward*radius,outward)
        cuts={-width/2,0,width/2}
        cuts.update(x for x,y in rim if abs(x)<width/2 and abs(y-boundary(x))<.001)
        # The deck builder numbers its cross-section from +across to -across.
        route['landing_rim']=[(.5-x/width,boundary(x)-radius) for x in sorted(cuts,reverse=True)]
