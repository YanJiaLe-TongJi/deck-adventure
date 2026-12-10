"""Run in Blender to resurvey the chapter JSON against the solid terrain, bridges and stairs."""
import json
import math
import sys
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parent))
import build
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from shapely.geometry import LineString
from shapely.ops import substring
from plan import EDGE_LINES,NODES,xy,curve

LANDMARKS=[
 ('ENTRANCE','红旗石柱入口','START','entrance','entrance'),
 ('WHEAT_PATH','麦田南口土路','COMBAT','ash_raider','wheat_path'),
 ('WHEAT_BARN','麦田农舍与谷堆','COMBAT','field_patrol','west_field'),
 ('RIVER_DOCK','河畔起重机木码头','EVENT','lost_crate','dock'),
 ('WILLOW_BRIDGE','柳树小木桥头','COMBAT','bog_spider','wood_bridge'),
 ('WINDMILL','大风车与干草车','EVENT','hidden_miller','mill_yard'),
 ('STONE_BRIDGE','石拱桥头哨卡','COMBAT','bridge_raiders','bridge_head'),
 ('SOUTH_GATE','小镇双塔正门','ELITE','gate_guard','main_gate'),
 ('RUINED_CHAPEL','残破石质小教堂','EVENT','dusty_shrine','chapel_garden'),
 ('SOUTH_ORCHARD','果园南坡小径','COMBAT','orchard_spider','ditch'),
 ('ORCHARD_ARCH','果园侧墙石拱门外','EVENT','untended_orchard','arch_foot'),
 ('EAST_WATCH','东侧城墙小石门','COMBAT','east_patrol','tower_gate'),
 ('WATERFALL_MILL','瀑布旁河岸民居','EVENT','refuge','river_street'),
 ('WEST_TERRACE','西区阶梯民居巷','COMBAT','poison_throwers','grain_hall'),
 ('UPPER_WEST','广场西侧民居高台','ELITE','shield_wardens','upper_lane'),
 ('MARKET_STALLS','露天集市摊位','EVENT','salvage_market','cloth_market'),
 ('BLACKSMITH','露天铁匠铺','EVENT','warm_anvil','smith_court'),
 ('PLAZA_STAIRS','广场宽石阶防线','COMBAT','vanguard','grand_stair'),
 ('EAST_COTTAGE','东门内坡道民居','COMBAT','town_raiders','orchard_inner'),
 ('UPPER_EAST','广场东侧民居小巷','COMBAT','ash_ambush','east_square'),
 ('TOWN_PLAZA','镇中心圆形石砖广场','BOSS','barlok','square')]

def write():
    bpy.ops.wm.open_mainfile(filepath=str(build.BLEND))
    deps=bpy.context.evaluated_depsgraph_get()
    paths=dict(EDGE_LINES)
    for a,b,name,t in [('village_fork','west_field','wheat_path',.60),('orchard_lane','small_arch','arch_foot',.78)]:
        line=paths[a,b];paths[a,name]=substring(line,0,t,normalized=True);paths[name,b]=substring(line,t,1,normalized=True)
    def direct(a,b,points):
        paths[a,b]=LineString(points)
    pts={name:xy(*uv) for name,uv in NODES.items()}
    for name in ('wheat_path','arch_foot'):
        line=next(v for (a,b),v in paths.items() if b==name);pts[name]=line.coords[-1]
    # Meadow/outer orchard shortcuts have no separate crossroads in the logical graph.
    direct('wheat_path','mill_yard',[pts['wheat_path'],xy(550,867),xy(616,822),xy(664,774),pts['mill_yard']])
    # The bridge crossing is one physical choke. The lateral trail meets the north bank
    # at the orchard arch, then crosses downstream by the existing eastern bank path.
    direct('bridge_head','ditch',[pts['bridge_head'],xy(856,599),xy(931,600),pts['orchard_lane'],*list(paths['ditch','orchard_lane'].coords)[-2::-1]])
    direct('chapel_garden','ditch',[pts['chapel_garden'],xy(1146,685),xy(1102,698),pts['ditch']])
    direct('arch_foot','apple_track',[pts['arch_foot'],xy(1011,578),xy(1093,609),xy(1161,617),xy(1232,595),pts['apple_track']])
    direct('upper_lane','grand_stair',[pts['upper_lane'],xy(784,255),xy(817,259),xy(859,261),xy(898,271),pts['grand_stair']])
    direct('east_square','grand_stair',[pts['east_square'],xy(1129,242),xy(1053,245),pts['south_square'],*list(paths['grand_stair','south_square'].coords)[-2::-1]])
    routes=[(0,1,'village_fork'),(0,5,'village_fork mill_fork'),(0,8,'village_fork east_fork chapel_turn'),
      (1,2,''),(2,3,'lower_bridge'),(3,4,'warehouse_yard west_steps'),(4,12,''),(12,13,''),(13,14,'west_climb'),(14,20,'west_square'),
      (5,6,'bridge_foot'),(6,7,''),(7,15,'weigh_house'),(15,16,''),(16,17,'guild_lane upper_market'),(17,20,'south_square'),
      (8,9,''),(9,10,'orchard_lane'),(10,11,'apple_track upper_orchard_steps'),(11,18,''),(18,19,'barracks_lane'),(19,20,''),
      (1,5,''),(6,9,''),(13,15,'west_wicket weigh_house'),(10,16,'small_arch'),(16,18,'guild_lane barracks_lane'),(14,17,''),(19,17,'')]
    blocks={(3,4):('willow_bridge_timber','west_steps','wood_bridge',.48),(5,6):('stone_bridge_cart','bridge_foot','bridge_head',.50),
       (16,17):('plaza_stair_barricade','upper_market','grand_stair',.74),(13,15):('river_wicket_rubble','grain_hall','west_wicket',.96),
       (10,16):('orchard_arch_gate','arch_foot','small_arch',.95)}
    walking=[o for o in bpy.context.scene.objects if o.type=='MESH' and
             (o.name=='Valley relief • solid cutaway' or o.name.startswith(('Mill bridge •','Timber crossing •','Town ascent • flights','Quay cross street •','Upper terrace • individually')))]
    trees=[(BVHTree.FromObject(o,deps),o.matrix_world.copy(),o.matrix_world.inverted()) for o in walking]
    def world(x,y):
        heights=[];origin=Vector((x,y,80));down=Vector((0,0,-1))
        for tree,mat,inv in trees:
            hit=tree.ray_cast(inv@origin,inv.to_3x3()@down)[0]
            if hit is not None:heights.append((mat@hit).z)
        if not heights:raise ValueError((x,y))
        return [round(x,2),round(max(heights)+.08,2),round(-y,2)]
    nodes=[dict(id=f'N{i}_{key}',name=name,kind=kind,content=content,position=world(*pts[at]),offset=[0,0,0])
           for i,(key,name,kind,content,at) in enumerate(LANDMARKS)]
    edges=[]
    for a,b,stops in routes:
        chain=[LANDMARKS[a][-1],*stops.split(),LANDMARKS[b][-1]];points=[]
        for start,end in zip(chain,chain[1:]):
            line=paths.get((start,end))
            coords=list(line.coords) if line is not None else list(paths[end,start].coords)[::-1]
            points+=coords[1:] if points else coords
        road=LineString(points);sections=math.ceil(road.length/.88)
        samples=[world(*road.interpolate(i/sections,normalized=True).coords[0]) for i in range(sections+1)]
        # Keep vertical detail on the real treads and curve detail on switchbacks.
        from mathutils.geometry import intersect_point_line
        def simplify(pts):
            if len(pts)<3:return pts
            left,right=Vector(pts[0]),Vector(pts[-1])
            errors=[(Vector(p)-intersect_point_line(Vector(p),left,right)[0]).length for p in pts[1:-1]]
            j=1+errors.index(max(errors))
            return simplify(pts[:j+1])[:-1]+simplify(pts[j:]) if max(errors)>.115 else [pts[0],pts[-1]]
        e={'from':nodes[a]['id'],'to':nodes[b]['id'],'breakable':(a,b) in blocks,'bends':simplify(samples)[1:-1]}
        if (a,b) in blocks:
            prop,start,end,t=blocks[a,b];e.update(roadblock_prop_id=prop,roadblock_position=world(*paths[start,end].interpolate(t,normalized=True).coords[0]))
        edges.append(e)
    data=dict(id='valley_v1',name='雪山脚下的牧场与沦陷小镇',scenery='3d/valley/valley.mesh',boss_visual='VALLEY_BARLOK',
        initial_ap=10,blocked_count=2,overtime=dict(tier1_boss=dict(initial_block=8,strength=2),
        tier2_global=dict(enemy_strength=1,player_vulnerable=1),tier3_extra=dict(initial_block=8,strength=2),chase_bonus_gold=45),nodes=nodes,edges=edges)
    text=json.dumps(data,ensure_ascii=False,indent=2)
    import re
    text=re.sub(r'\[\s*([-\d.]+),\s*([-\d.]+),\s*([-\d.]+)\s*\]',r'[\1, \2, \3]',text)
    (build.ROOT/'assets/maps/chapter1_legacy.json').write_text(text+'\n',encoding='utf8')

if __name__=='__main__':write()
