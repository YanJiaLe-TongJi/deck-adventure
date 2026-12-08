"""Survey lines and field levels south of the tax yard, metres, Y to town."""
from math import sin,cos
FORK=(22.,-59.45)
FARM=(2.35,-52.20)
BARN=(2.35,-48.70)
# Half widths widen inside the fork and at the threshing yard.
TO_LEVY=[(22.,-59.45,2.35),(21.88,-55.3,2.08),(21.56,-51.65,1.55),
         (20.62,-48.20,1.51),(20.08,-45.5,1.65),(20.,-42.65,1.72)]
TO_BARN=[(22.,-59.45,2.24),(19.4,-58.24,2.0),(15.65,-56.16,1.74),
         (12.2,-54.3,1.61),(9.7,-53.35,1.59),(6.85,-52.68,1.89),(2.35,-52.20,2.12)]
TO_CHAPEL=[(22.,-59.45,2.20),(25.3,-57.74,1.90),(29.0,-55.10,1.73),(34.4,-51.9,1.54),(38.3,-49.9,1.46)]
MILL_LANE=[(2.35,-52.20,2.12),(-.38,-51.92,1.73),(-2.8,-50.89,1.59),(-5.02,-48.8,1.31)]
ARRIVAL=[(22.,-59.45,2.2),(22.23,-61.2,1.69),(22.3,-63.2,1.56),(21.85,-66.4,1.40)]
ROADS=(TO_LEVY,TO_BARN,TO_CHAPEL,MILL_LANE,ARRIVAL)
BARN_HEIGHT=-.48
def clamp(t):return max(0.,min(1.,t))
def elevation(x,y):
    # Three metres of unchanging farmyard at the scuffed stair toe.
    down=clamp((-y-44.0)/12.)
    east=clamp((x-5.)/11.)
    h=-.21-(.27+.35*east)*down*down*(3.-2.*down)
    pad=clamp((10.3-x)/3.5)*clamp((y+54.5)/2.0)*clamp((-y-41.1)/3.1)
    return h+(BARN_HEIGHT-h)*pad
def district(x,y):
    if y>=-45.5:return 'toll'
    return 'start' if x>=12.2 else 'barn'

