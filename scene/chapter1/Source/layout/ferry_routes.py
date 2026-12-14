"""Public ground behind both bridge abutments and the quay's stair landing."""
from field_edges import walk_strip
from east_bank import grade
import ferry_survey as plan
def east_approach():
    walk_strip(plan.TOWPATH,grade)
    # Run into the first board perpendicular to the abutment.
    y=plan.axis(plan.EAST)
    walk_strip([(plan.EAST-.07,y,1.24),(-5.53,y,1.26),(-4.47,-40.95,1.28)],grade)
def west_approach():
    def shelf(x,y):return plan.QUAY
    walk_strip([(plan.WEST+.35,plan.axis(plan.WEST),1.25),(-23.17,-39.30,1.38),(*plan.DOCK_HUB,1.55),(-26.52,-39.0,1.40)],shelf)
    walk_strip([(*plan.DOCK_HUB,1.49),(-25.35,-41.34,1.28),(-25.08,-43.38,.94),(-24.065,-43.38,.75)],shelf)

