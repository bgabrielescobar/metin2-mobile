"""Regression checks on the local, user-provided PC world."""
import struct
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import region_assets as regions
import portal_live_smoke as live


class RegionTests(unittest.TestCase):
    def test_portal_entry_uses_static_floor(self):
        with tempfile.TemporaryDirectory() as tmp,patch.object(live.world,'PROJECT',Path(tmp)):
            path=Path(tmp)/'build/regions/verification.json'
            path.parent.mkdir(parents=True)
            dest=(241300,1275500)
            path.write_text(json.dumps(dict(portals=[dict(goal=dest,destination_floor=16595.51,
                                                          destination_terrain=16383.5)])))
            state=dict(local_height=16595.5,spawn_terrain_height=16383.5)
            self.assertEqual(live.arrival_height(state,dest),state)
            for bad in (16383.5,16380,None,float('nan'),float('inf')):
                with self.assertRaises(live.world.SmokeError):
                    live.arrival_height(dict(state,local_height=bad),dest)

    def test_server_masks_only_change_blocking_bit(self):
        raw=b'header'+bytes([0xfe,0xff])*32768
        mask=bytes([1,0])*32768
        adjusted,n=regions.apply_walk_flags(raw,mask)
        self.assertEqual(n,65536)
        self.assertEqual(adjusted,b'header'+bytes([0xff,0xfe])*32768)
        self.assertEqual(regions.apply_walk_flags(adjusted,mask),(adjusted,0))
        with self.assertRaises(ValueError):regions.apply_walk_flags(raw,mask[:-1])

    def test_skipia_portal_uses_updated_pc_geometry(self):
        row=next(r for r in regions.index() if r['id']==72)
        index=6+33*256+99
        old=regions.resolve(row,{})/'000000/attr.atr'
        updated=regions.SOURCE/'season3_eu/season2'/row['name']/'000000/attr.atr'
        self.assertEqual(old.read_bytes()[index]&1,1)
        self.assertEqual(updated.read_bytes()[index]&1,0)

    def test_duplicate_and_inherited_terrain(self):
        rows={r['id']:r for r in regions.index()}
        dirs=regions.directory_map()
        for family in ((5,25,45,107),(6,26,46)):
            self.assertEqual(len({regions.resolve(rows[i],dirs) for i in family}),1)
            self.assertEqual(len({(rows[i]['x'],rows[i]['y']) for i in family}),len(family))
        self.assertEqual(rows[64]['source'],'map_a2')
        self.assertEqual(rows[66]['source'],'metin2_map_deviltower1')

    def test_all_indexed_fixed_routes_have_matching_live_fixture(self):
        routes=regions.portals(list(regions.index()))
        valid=[r for r in routes if r['destination'] is not None]
        self.assertEqual({r['warp'] for r in routes if not r['destination']},{10061,10065,10066})
        self.assertEqual(len(valid),len(live.PORTALS))
        for r in valid:
            x,y=r['start']
            self.assertEqual(sum(p.start[2]==r['origin'] and p.destination==tuple(r['goal'])
                                 and (x-p.start[0])**2+(y-p.start[1])**2<=300**2
                                 for p in live.PORTALS.values()),1,r)

    def test_supplemental_maps_separate_from_registered(self):
        rows=regions.client_index()
        extra=[r for r in rows if r.get('client_only')]
        self.assertEqual(sum(r['w']*r['h'] for r in extra),49)
        self.assertEqual(len({r['id'] for r in rows}),len(rows))
        routes=regions.portals(rows)
        self.assertTrue(all(p['destination'] is not None for p in routes))
        remote=[p for p in routes if {p['destination'],p['origin']}&set(regions.SUPPLEMENTAL)]
        self.assertEqual(len(remote),8)
        for p in remote:
            matches=[f for f in live.EXTRA_PORTALS.values()
                     if f.start==(p['start'][0],p['start'][1],p['origin'])]
            self.assertEqual(len(matches),1)
            goal=matches[0].destination
            if p['warp']==10061:
                self.assertNotEqual(goal,tuple(p['goal']))
                town=regions.SERVER/regions.SUPPLEMENTAL[74]/'Town.txt'
                self.assertIn('90 78',[' '.join(l.split()) for l in town.read_text().splitlines()])
                self.assertEqual(goal,(460800+9000,1049600+7800))
            else:self.assertEqual(goal,tuple(p['goal']))

    def test_supplemental_collision_fails_closed(self):
        rows=list(regions.index())
        for overlap in [dict(rows[0],id=74),dict(rows[0],x=460800,y=1049600)]:
            with patch.object(regions,'index',return_value=rows+[overlap]):
                with self.assertRaisesRegex(ValueError,'Local map conflict'):
                    regions.client_index()

    def test_texture_mip_uses_original_bytes(self):
        header=bytearray(128)
        header[:4]=b'DDS '
        struct.pack_into('<5I',header,12,512,512,131072,0,2)
        header[84:88]=b'DXT1'
        with tempfile.TemporaryDirectory() as folder,patch.object(regions,'OUTPUT',Path(folder)):
            src=Path(folder)/'original.dds'
            src.write_bytes(header+bytes(131072)+b'X'*32768)
            converted=regions.layer(src).read_bytes()
            self.assertEqual(converted[128:],b'X'*32768)
            self.assertEqual(struct.unpack_from('<5I',converted,12),(256,256,32768,0,1))
            src.write_bytes(header+bytes(131072))
            with self.assertRaises(ValueError):regions.layer(src)

    def test_paths_stay_in_asset_root(self):
        for item in ('d:/../mount','/etc','C:/file','ymir work//maps','a\\..\\b'):
            with self.assertRaises(ValueError):regions.relative(item)

    def test_no_substitution_for_unknown_region(self):
        self.assertIsNone(regions.resolve(dict(source=None),{}))
        with self.assertRaises(KeyError):regions.resolve(dict(id=12345,source='absent'),{})
