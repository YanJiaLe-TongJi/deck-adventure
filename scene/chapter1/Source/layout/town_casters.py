"""Town materials excluded from the directional and contact bakes."""


def configure(bake):
    bake.CLIP.update({
        "road/ivy", "road/pennon", "road/fall", "town/sedge", "town/foamline",
        "town/leaded_glass", "town/rose", "town/saint_face", "honey",
        "nodes/forge/standard", "nodes/forge/hearth_fire", "nodes/forge/foam",
        "nodes/forge/plume", "town/south_wheat0", "town/south_wheat1",
        "town/orchard_tree", "town/hedge_bloom",
    })
    bake.CLIP.update("nodes/post/" + name for name in (
        "fir_broad", "fir_tall", "dry_grass", "snow_brush", "rime",
        "treeline", "valley", "standard", "guard_front",
    ))
    bake.NOCAST.update(bake.CLIP | {
        "town/current", "town/millwater", "town/pool", "town/rapids",
        "road/water", "town/cascade",
    })
