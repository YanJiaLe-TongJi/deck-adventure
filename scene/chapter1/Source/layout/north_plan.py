"""Surveyed metre stations for the upper catchment. The high bridge's south and north lanes share one deck."""
COURT=4.66
WATCH=(35.60,30.90,COURT)
ARM=(25.0,30.30,COURT);SPAN=(8.65,33.65,4.66);FALL=(4.05,50.35,5.82);GATE=(-6.75,47.13,5.34)
# Western high road runs outside the eastern face of the existing bell court.
# Existing structures: plaza hub (-16.55,14.64), disk radius 10.10; bell court (-17.6,34.14).
# Post upper ward's north cap ends at y=22.08; at its east/front exits meet already published routes.
# The market stair enters the lower drill yard. The road climbs once, to the common upper court.
approach=[(14.12,13.66,2.46),(19.05,13.66,2.46),(24.9,13.66,2.46),(29.8,15.2,2.46),(32.35,19.10,2.46),(34.2,22.08,2.46),(35.0,24.6,3.1),(35.55,27.4,4.04),WATCH]
post=[WATCH,(33.74,30.89,COURT),(31.26,30.81,COURT),(29.02,30.60,COURT),ARM]
store=[(43.85,-1.36,1.12),(47.14,-1.12,1.12),(49.60,-.47,1.12),(51.26,1.10,1.12),(51.72,2.98,1.12),(51.72,6.66,2.38),(51.36,8.37,2.41),(49.91,9.50,2.45),(46.77,10.03,2.46),(43.45,10.04,2.46),(41.5,11.15,2.46),(40.52,14.51,2.48),(40.62,18.32,2.51),(40.21,22.08,2.46),(38.52,24.09,2.94),(32.40,25.78,3.64),(27.91,28.50,4.39),ARM]
# Need cut curb k=5..10 on plaza ENE or use existing endpoint; use exact disk endpoints on the join.
boss=[(-16.55,14.64,3.),(-13.94,15.64,3.),(-11.43,18.32,3.),(-9.53,21.03,3.),(-7.70,23.64,3.),(-5.90,25.25,3.25),(-4.10,27.07,3.67),(-2.54,29.46,4.21),(-2.15,31.65,4.53),(0.,31.77,4.66),(4.37,31.77,4.66),(10.37,31.77,4.66),(17.29,31.77,4.66),(20.26,31.65,COURT),(23.25,30.85,COURT),ARM]
bridge=[SPAN,(12.84,33.66,4.66),(17.29,33.66,4.66),(20.36,33.38,COURT),(22.82,32.48,COURT),ARM]
chapel=[(-17.60,34.14,3.90),(-14.31,33.42,3.90),(-12.20,33.71,3.90),(-10.28,34.51,3.90),(-9.42,36.17,3.90),(-7.33,37.76,4.08),(-6.20,40.01,4.48),(-6.39,43.46,4.98),GATE]
north=[SPAN,(5.38,33.65,4.66),(1.08,33.65,4.66),(-.98,34.16,4.60),(-2.42,36.81,4.57),(-3.22,40.23,4.75),(-4.61,44.15,5.14),GATE]
look=[SPAN,(5.36,33.83,4.66),(2.02,33.85,4.66),(.61,35.31,4.73),(.32,37.73,4.84),(.63,40.07,5.10),(1.62,43.11,5.28),(2.68,46.91,5.53),FALL]
snow=[GATE,(-7.20,49.49,5.42),(-6.71,52.12,5.55),(-4.10,53.91,5.76),(-1.10,54.04,5.95),(1.80,53.12,5.94),(3.12,51.84,5.88),FALL]
ROADS={('post','armory'):post,('store','armory'):store,('boss','armory'):boss,('viaduct','armory'):bridge,
       ('high_chapel','northgate'):chapel,('viaduct','northgate'):north,('viaduct','falls'):look,('northgate','falls'):snow}
CUT={('post','armory'):2,('store','armory'):14,('boss','armory'):11,('viaduct','armory'):3,
     ('high_chapel','northgate'):5,('viaduct','northgate'):4,('viaduct','falls'):5,('northgate','falls'):4}
HUBS={'armory':ARM,'viaduct':SPAN,'northgate':GATE,'falls':FALL}

