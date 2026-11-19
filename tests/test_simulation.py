"""End-to-end checks of the actual C++ engine, without extra Python dependencies."""
import copy
import csv
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ENGINE = Path(sys.argv.pop(1)).resolve()
ROOT = Path(__file__).resolve().parents[1]


class ModelTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.scenario = json.loads((ROOT / 'scenarios/open.json').read_text())
        self.scenario.update(duration=8, sample_interval=0.1, command_delay=0)
        for u in self.scenario['units']:
            u.update(count=1, columns=1)
        self.scenario['units'][0]['position'] = [45, 40]
        self.scenario['units'][1]['position'] = [55, 40]

    def run_model(self, config=None, name='run'):
        path = self.root / f'{name}.json'
        path.write_text(json.dumps(config or self.scenario))
        out = self.root / name
        result = subprocess.run([str(ENGINE), str(path), str(out)], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        return out

    def rows(self, out, file):
        with (out / file).open() as stream:
            return list(csv.DictReader(stream))

    def test_caracole_repeats_three_cycles(self):
        s = self.scenario
        s.update(duration=180, trajectory=False)
        s['profiles'] = {
            'cycling': {'attributes': {'perception': 25, 'endurance': 10000,
                                      'fatigueMove': 0, 'fatigueFight': 0,
                                      'fatigueStress': 0, 'flankStress': 0},
                        'ranged': {'range': 20, 'minRange': 3, 'preferredRange': 10,
                                   'interval': 1, 'ammunition': 50, 'hitProbability': 0,
                                   'caracole': True, 'keepDistance': False},
                        'mounted': {'chargeMinSpeed': 1}},
            'target': {'attributes': {'endurance': 10000}, 'melee': None}}
        s['units'][0].update(profile='cycling', count=4, columns=2, spacing=3)
        s['units'][1].update(profile='target', count=1, columns=1)
        s['orders'] = []
        events = self.rows(self.run_model(), 'events.csv')
        for ident in ['0', '1', '2', '3']:
            shots = [e for e in events if e['type'] == 'ranged_attack' and e['actor'] == ident]
            completed = [e for e in events if e['type'] == 'cycle_completed' and e['actor'] == ident]
            self.assertGreaterEqual(len(shots), 3, ident)
            self.assertGreaterEqual(len(completed), 3, ident)

    def test_caracole_front_rank_can_fire(self):
        s = self.scenario
        s.update(duration=3)
        s['profiles'] = {'reiter': {'attributes': {'perception': 20},
            'ranged': {'range': 15, 'minRange': 3, 'preferredRange': 10,
                       'interval': 1, 'caracole': True, 'keepDistance': False}}}
        for u in s['units']:
            u.update(profile='reiter', count=2, columns=1)
        s['orders'] = []
        events = self.rows(self.run_model(), 'events.csv')
        self.assertTrue(any(e['type'] == 'ranged_attack' and float(e['time']) < 1
                            for e in events))

    def test_ranged_dead_zone_closes_to_melee(self):
        s = self.scenario
        s['units'][0]['position'] = [48, 40]
        s['units'][1]['position'] = [50, 40]
        s['profiles'] = {'hybrid': {'attributes': {'perception': 20},
            'ranged': {'range': 15, 'minRange': 3, 'preferredRange': 10,
                       'keepDistance': False}}}
        for u in s['units']:
            u['profile'] = 'hybrid'
        events = self.rows(self.run_model(), 'events.csv')
        self.assertTrue(any(e['type'] == 'attack' for e in events))

    def test_invalid_casualty_radius_rejected(self):
        self.scenario['profile']['casualtyShockRadius'] = -1
        path = self.root / 'invalid.json'
        path.write_text(json.dumps(self.scenario))
        result = subprocess.run([str(ENGINE), str(path), str(self.root/'bad')],
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)

    def test_endurance_requires_accumulated_damage(self):
        s = self.scenario
        s['profile'].update(endurance=3, hitProbability=1, attackInterval=1)
        s['units'][0]['position'] = [49.5, 40]
        s['units'][1]['position'] = [50.5, 40]
        s['orders'] = []
        events = self.rows(self.run_model(), 'events.csv')
        damage = [e for e in events if e['type'] == 'damage']
        disabled = [e for e in events if e['type'] == 'disabled']
        self.assertEqual(len(disabled), 2)
        self.assertEqual(len(damage), 6)
        self.assertGreaterEqual(min(float(e['time']) for e in disabled), 2)

    def test_multiple_terrain_obstacles_and_route(self):
        s = self.scenario
        s.update(duration=45)
        s['units'] = s['units'][:1]
        s['units'][0]['position'] = [40, 40]
        s['map']['obstacles'] = [
            dict(type='wall', x=44, y=37, width=1, height=6),
            dict(type='trench', x=49, y=39, width=2, height=7),
        ]
        s['orders'] = [dict(unit=0, type='MoveTo', target=[55, 40], time=0)]
        rows = self.rows(self.run_model(), 'trajectory.csv')
        self.assertGreater(float(rows[-1]['x']), 54.5)
        radius = s['profile']['radius']
        for row in rows:
            x, y = float(row['x']), float(row['y'])
            for o in s['map']['obstacles']:
                self.assertFalse(o['x']-radius < x < o['x']+o['width']+radius and
                                 o['y']-radius < y < o['y']+o['height']+radius)

    def test_wall_blocks_perception_and_attacks(self):
        s = self.scenario
        s['units'][0]['position'] = [49.5, 40]
        s['units'][1]['position'] = [50.5, 40]
        s['map']['obstacles'] = [dict(type='wall', x=49.9, y=0, width=.2, height=80)]
        s['orders'] = [dict(unit=0, type='Engage', target=[55,40], time=0,
                            trigger='enemy_visible')]
        events = self.rows(self.run_model(), 'events.csv')
        self.assertFalse(any(e['type'] in ('attack', 'order_issued') for e in events))

    def test_independent_unit_agents(self):
        s = self.scenario
        s['units'][0].update(count=4, columns=2, position=[40,30])
        s['units'][1].update(count=4, columns=2, position=[60,50])
        s['orders'] = [dict(unit=0, type='MoveTo', target=[45,30], time=0)]
        rows = self.rows(self.run_model(), 'units.csv')
        start = {r['unit']: r for r in rows if float(r['time']) == 0}
        end = {r['unit']: r for r in rows}
        self.assertGreater(float(end['0']['x']), float(start['0']['x'])+3)
        self.assertAlmostEqual(float(end['1']['x']), float(start['1']['x']), places=6)
        self.assertTrue(all(int(r['active']) == 4 for r in rows))

    def test_invalid_terrain(self):
        for obstacle in [dict(type='water',x=1,y=1,width=2,height=2),
                         dict(type='wall',x=99,y=1,width=2,height=2),
                         dict(type='trench',x=1,y=1,width=-1,height=2)]:
            self.scenario['map']['obstacles'] = [obstacle]
            path = self.root / 'invalid.json'
            path.write_text(json.dumps(self.scenario))
            result = subprocess.run([str(ENGINE), str(path), str(self.root/'invalid')],
                                    capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)

    def configure_archer(self, ammunition=3, **weapon):
        self.scenario['profiles'] = {
            'archer': dict(attributes=dict(perception=30), melee=None,
                           ranged=dict(range=25, preferredRange=18, minRange=3,
                                       interval=.5, hitProbability=0, ammunition=ammunition, **weapon))}
        self.scenario['units'][0]['profile'] = 'archer'
        self.scenario['orders'] = []

    def test_ranged_ammunition_and_reload(self):
        self.configure_archer()
        out = self.run_model()
        shots = [e for e in self.rows(out,'events.csv') if e['type']=='ranged_attack']
        self.assertEqual(len(shots), 3)
        times = [float(e['time']) for e in shots]
        self.assertTrue(all(b-a >= .5-1e-9 for a,b in zip(times,times[1:])))
        row = [r for r in self.rows(out,'trajectory.csv') if r['id']=='0'][-1]
        self.assertEqual(row['ammunition'], '0')
        self.assertEqual(row['profile'], 'archer')
        self.assertFalse(any(e['type']=='attack' for e in self.rows(out,'events.csv')))

    def test_ranged_range_arc_and_wall(self):
        self.configure_archer()
        self.scenario['units'][0]['orientation'] = 3.141592653589793
        self.scenario['profile']['turnRate'] = .1
        # Named profile inherits turn rate from the scenario default.
        self.scenario['duration'] = .2
        self.assertFalse(any(e['type']=='ranged_attack' for e in self.rows(self.run_model(name='arc'),'events.csv')))
        self.scenario['duration'] = 8
        self.scenario['units'][0]['orientation'] = 0
        self.scenario['map']['obstacles'] = [dict(type='wall',x=50,y=0,width=1,height=80)]
        self.assertFalse(any(e['type']=='ranged_attack' for e in self.rows(self.run_model(name='wall'),'events.csv')))
        del self.scenario['map']['obstacles']
        self.scenario['units'][1]['position'] = [75,40]
        self.assertFalse(any(e['type']=='ranged_attack' for e in self.rows(self.run_model(name='range'),'events.csv')))
        self.scenario['units'][1]['position'] = [47,40]
        self.assertFalse(any(e['type']=='ranged_attack' for e in self.rows(self.run_model(name='minimum'),'events.csv')))

    def test_ranged_blocked_by_friendly_body(self):
        self.configure_archer()
        friend = copy.deepcopy(self.scenario['units'][0])
        friend.update(id=2, profile='default', position=[50,40])
        self.scenario['units'].append(friend)
        self.assertFalse(any(e['type']=='ranged_attack' for e in self.rows(self.run_model(),'events.csv')))

    def test_ranged_position_fire_does_not_skirmish(self):
        self.configure_archer(ammunition=50)
        self.scenario['profiles']['archer']['ranged']['keepDistance']=False
        self.scenario['orders']=[dict(unit=0,type='Engage',target=[55,40],time=0)]
        rows=[r for r in self.rows(self.run_model(),'trajectory.csv') if r['id']=='0']
        self.assertAlmostEqual(float(rows[-1]['x']),45)
        self.assertTrue(all(float(r['x'])==45 for r in rows))

    def test_kokenhausen_scenario_layout_and_strength(self):
        for filename,total in [('kokenhausen.json',813),('kokenhausen_full.json',8126)]:
            scenario=json.loads((ROOT/'scenarios'/filename).read_text())
            self.assertEqual(sum(u['count'] for u in scenario['units']),total)
            scenario.update(duration=.1,sample_interval=.1,trajectory=False)
            out=self.run_model(config=scenario,name=filename.removesuffix('.json'))
            result=json.loads((out/'summary.json').read_text())
            self.assertEqual(sum(u[k] for u in result['units'] for k in ('active','disabled','exited')),total)
            initial=[r for r in self.rows(out,'units.csv') if float(r['time'])==0]
            self.assertEqual(sum(int(r['active']) for r in initial),total)
        base=json.loads((ROOT/'scenarios/kokenhausen.json').read_text())
        alternative=json.loads((ROOT/'scenarios/kokenhausen_skirmish.json').read_text())
        self.assertEqual(base['units'],alternative['units'])
        self.assertEqual(base['orders'],alternative['orders'])
        alternative['profiles']['reiter']['ranged']['keepDistance']=False
        self.assertEqual(base['profiles'],alternative['profiles'])

    def test_ranged_engage_keeps_distance(self):
        self.configure_archer(ammunition=50)
        s=self.scenario
        s['duration']=10
        s['orders']=[dict(unit=0,type='Engage',target=[55,40],time=0)]
        rows=[r for r in self.rows(self.run_model(),'trajectory.csv') if r['id']=='0']
        self.assertLess(float(rows[-1]['x']),42)
        self.assertGreaterEqual(55-float(rows[-1]['x']),15)

    def test_melee_fallback_after_ammunition_runs_out(self):
        self.configure_archer(ammunition=0)
        s=self.scenario
        s['profiles']['archer']['melee']=dict(hitProbability=1)
        s['units'][0]['position']=[49.5,40]
        s['units'][1]['position']=[50.5,40]
        events=self.rows(self.run_model(),'events.csv')
        self.assertTrue(any(e['type']=='attack' and e['actor']=='0' for e in events))
        self.assertFalse(any(e['type']=='ranged_attack' for e in events))

    def test_mounted_acceleration_and_profile_movement(self):
        s=self.scenario
        s['profiles']={'horse':dict(attributes=dict(radius=.6,speed=4,turnRate=1),
                                   melee=dict(range=1.5),mounted=dict(acceleration=2))}
        s['units']=s['units'][:1]
        s['units'][0].update(profile='horse',spacing=1.5,position=[20,40])
        s['orders']=[dict(unit=0,type='MoveTo',target=[80,40],time=0)]
        rows=self.rows(self.run_model(),'trajectory.csv')
        speeds=[float(r['speed']) for r in rows]
        self.assertGreater(max(speeds),1.2)
        self.assertLessEqual(max(speeds),4+1e-8)
        for a,b in zip(rows,rows[1:]):
            self.assertLessEqual(float(b['speed'])-float(a['speed']),
                                 2*(float(b['time'])-float(a['time']))+1e-7)
        self.assertTrue(all(float(r['radius'])==.6 for r in rows))

    def test_charge_requires_mounted_forward_speed(self):
        s=self.scenario
        s['profiles']={'horse':dict(attributes=dict(radius=.6,speed=4,perception=20),
                                   melee=dict(range=1.5,hitProbability=0),
                                   mounted=dict(acceleration=3,chargeMinSpeed=1,chargeHitBonus=0))}
        s['units'][0].update(profile='horse',spacing=1.5,position=[40,40])
        s['units'][1]['position']=[50,40]
        s['orders']=[dict(unit=0,type='Engage',target=[55,40],time=0)]
        events=self.rows(self.run_model(),'events.csv')
        charges=[e for e in events if e['type']=='charge']
        self.assertTrue(charges)
        self.assertTrue(all(float(e['value'])>=1 and e['actor']=='0' for e in charges))
        s['profiles']['horse']['mounted']['chargeMinSpeed']=4
        events=self.rows(self.run_model(name='slow'),'events.csv')
        self.assertFalse(any(e['type']=='charge' for e in events))

    def test_ranged_success_disables_target(self):
        self.configure_archer(ammunition=1)
        s=self.scenario
        s['profiles']['archer']['ranged']['hitProbability']=1
        s['profile']['fatigueStress']=0
        out=self.run_model()
        shots=[e for e in self.rows(out,'events.csv') if e['type']=='ranged_attack']
        self.assertEqual(len(shots),1)
        self.assertEqual(shots[0]['value'],'1')
        result=json.loads((out/'summary.json').read_text())
        self.assertEqual(result['units'][1]['disabled'],1)
        self.assertEqual(result['first_contact'],float(shots[0]['time']))

    def test_mounted_archer_composes_capabilities(self):
        self.configure_archer(ammunition=2)
        p=self.scenario['profiles']['archer']
        p['attributes'].update(radius=.6,speed=4)
        p['mounted']=dict(acceleration=2)
        self.scenario['units'][0]['spacing']=1.5
        out=self.run_model()
        shots=[e for e in self.rows(out,'events.csv') if e['type']=='ranged_attack']
        self.assertEqual(len(shots),2)
        self.assertEqual(float(self.rows(out,'trajectory.csv')[0]['radius']),.6)

    def test_narrow_legacy_gap_blocks_large_agent(self):
        s=self.scenario
        s['profiles']={'large':dict(attributes=dict(radius=.6,speed=2),melee=dict(range=1.5))}
        s['units']=s['units'][:1]
        s['units'][0].update(profile='large',spacing=1.5,position=[45,40])
        s['map']['trench']=dict(x=50,width=2,gap_y=40,gap_width=1)
        s['orders']=[dict(unit=0,type='MoveTo',target=[55,40],time=0)]
        rows=self.rows(self.run_model(),'trajectory.csv')
        self.assertTrue(all(float(r['x'])<48.4 for r in rows))

    def test_mixed_body_collisions(self):
        s=self.scenario
        s['profiles']={'large':dict(attributes=dict(radius=.9,speed=2),melee=dict(range=2))}
        # Smaller, lower-id agent must detect the larger higher-id neighbour.
        s['units'][0]['position']=[45,40]
        s['units'][1].update(profile='large',spacing=2,position=[47,40])
        s['orders']=[dict(unit=0,type='MoveTo',target=[50,40],time=0)]
        frames={}
        for r in self.rows(self.run_model(),'trajectory.csv'):
            frames.setdefault(r['time'],[]).append(r)
        for frame in frames.values():
            a,b=frame
            distance=((float(a['x'])-float(b['x']))**2+(float(a['y'])-float(b['y']))**2)**.5
            self.assertGreaterEqual(distance,1.2-1e-7)

    def test_invalid_agent_profiles(self):
        invalid=[dict(ranged=dict(ammunition=-1)),dict(ranged=dict(ammunition=1.5)),
                 dict(ranged=dict(minRange=30)),dict(ranged=dict(range=50)),
                 dict(mounted=dict(acceleration=0)),dict(attributes=dict(speed=100)),
                 dict(melee=dict(interval=0)),dict(attributes=dict(radius=-1))]
        for i,profile in enumerate(invalid):
            s=copy.deepcopy(self.scenario)
            s['profiles']={'bad':profile}
            s['units'][0]['profile']='bad'
            path=self.root/f'bad-{i}.json'
            path.write_text(json.dumps(s))
            result=subprocess.run([str(ENGINE),str(path),str(self.root/f'bad-{i}')],capture_output=True,text=True)
            self.assertNotEqual(result.returncode,0,profile)
        s=copy.deepcopy(self.scenario)
        s['units'][0]['profile']='unknown'
        path=self.root/'unknown.json'; path.write_text(json.dumps(s))
        self.assertNotEqual(subprocess.run([str(ENGINE),str(path),str(self.root/'unknown')],capture_output=True).returncode,0)

    def test_repeatability_and_accounting(self):
        a = self.run_model(name='a')
        b = self.run_model(name='b')
        for file in ('events.csv', 'units.csv', 'trajectory.csv', 'summary.json'):
            self.assertEqual((a / file).read_bytes(), (b / file).read_bytes())
        for row in self.rows(a, 'units.csv'):
            self.assertEqual(sum(int(row[k]) for k in ('active','disabled','exited')), 1)
            self.assertLessEqual(int(row['fleeing']), int(row['active']))

    def test_march_and_speed_bound(self):
        s = self.scenario
        s['units'] = s['units'][:1]
        s['orders'] = [dict(unit=0, type='MoveTo', target=[50,40], time=0)]
        s['duration'] = 12
        rows = self.rows(self.run_model(), 'trajectory.csv')
        self.assertLess(abs(float(rows[-1]['x']) - 50), 0.15)
        for a,b in zip(rows, rows[1:]):
            dt = float(b['time']) - float(a['time'])
            distance = ((float(b['x'])-float(a['x']))**2 + (float(b['y'])-float(a['y']))**2)**0.5
            self.assertLessEqual(distance, s['profile']['speed']*dt+1e-7)

    def test_trench_detour(self):
        s = self.scenario
        s['duration'] = 80
        s['units'] = s['units'][:1]
        s['units'][0]['position'] = [42,35]
        s['map']['trench'] = dict(x=50,width=2,gap_y=40,gap_width=4)
        s['orders'] = [dict(unit=0,type='MoveTo',target=[58,35],time=0)]
        out = self.run_model()
        rows = self.rows(out, 'trajectory.csv')
        self.assertGreater(float(rows[-1]['x']), 55)
        for row in rows:
            if 48.7 <= float(row['x']) <= 51.3:
                self.assertTrue(38.3 <= float(row['y']) <= 41.7)
        self.assertEqual(json.loads((out/'summary.json').read_text())['gap_crossings'], 1)

    def test_out_of_range_hold_and_order_delay(self):
        s = self.scenario
        s['command_delay'] = 2
        s['orders'] = [dict(unit=0,type='MoveTo',target=[47,40],time=0)]
        out = self.run_model()
        events = self.rows(out, 'events.csv')
        self.assertFalse(any(e['type']=='attack' for e in events))
        delivered = next(e for e in events if e['type']=='order_delivered')
        self.assertEqual(float(delivered['time']), 2)
        for r in self.rows(out, 'trajectory.csv'):
            if r['id']=='0' and float(r['time'])<=2:
                self.assertEqual(float(r['x']),45)

    def test_simultaneous_hits_and_disabled_stop(self):
        s = self.scenario
        s['units'][0]['position'] = [49.5,40]
        s['units'][1]['position'] = [50.5,40]
        s['profile']['hitProbability'] = 1
        out = self.run_model()
        summary = json.loads((out/'summary.json').read_text())
        self.assertEqual([u['disabled'] for u in summary['units']], [1,1])
        events = self.rows(out,'events.csv')
        self.assertEqual(sum(e['type']=='attack' for e in events),2)
        self.assertEqual(len({e['time'] for e in events if e['type']=='disabled'}),1)

    def test_flee_and_withdraw_are_distinct(self):
        s = self.scenario
        s['units'] = s['units'][:1]
        s['profile']['initialMorale'] = 0.1
        s['orders'] = []
        self.assertTrue(any(e['type']=='flee' for e in self.rows(self.run_model(name='panic'),'events.csv')))
        s['profile']['initialMorale'] = 0.85
        s['orders'] = [dict(unit=0,type='Withdraw',target=[3,40],time=0)]
        rows = self.rows(self.run_model(name='withdraw'),'trajectory.csv')
        self.assertTrue(any(r['behavior']=='withdraw' for r in rows))
        self.assertFalse(any(r['behavior']=='flee' for r in rows))

    def test_collision_queues_and_trench(self):
        s = json.loads((ROOT/'scenarios/trench.json').read_text())
        s.update(duration=18, sample_interval=0.5)
        s['units'][0]['position'] = [43,40]
        s['units'][1]['position'] = [57,40]
        out = self.run_model(s)
        rows = self.rows(out,'trajectory.csv')
        # Engine checks overlaps after every tick, not only output frames.
        self.assertGreater(len(rows),200)

    def test_friendly_rank_blocks_attack(self):
        s = self.scenario
        s['duration'] = 2
        s['profile']['range'] = 3
        s['profile']['hitProbability'] = 0
        s['units'][0]['position'] = [48,40]
        s['units'][1]['position'] = [50,40]
        blocker = copy.deepcopy(s['units'][0])
        blocker.update(id=2,position=[49,40])
        s['units'].append(blocker)
        s['orders'] = []
        events = self.rows(self.run_model(),'events.csv')
        self.assertFalse(any(e['type']=='attack' and e['actor']=='0' and e['target']=='1' for e in events))
        self.assertTrue(any(e['type']=='attack' for e in events))

    def test_order_can_wait_for_local_observation(self):
        s = self.scenario
        s['units'][1]['position'] = [80,40]
        s['orders'] = [dict(unit=0,type='Withdraw',target=[3,40],time=0,trigger='enemy_visible')]
        events = self.rows(self.run_model(name='unseen'),'events.csv')
        self.assertFalse(any(e['type']=='order_issued' for e in events))
        s['units'][1]['position'] = [55,40]
        events = self.rows(self.run_model(name='seen'),'events.csv')
        self.assertTrue(any(e['type']=='order_issued' for e in events))

    def test_rally_requires_recovery_and_safe_time(self):
        s = self.scenario
        s['units'] = s['units'][:1]
        s['orders'] = []
        s['profile'].update(initialMorale=0.1, moraleRecover=1, rallyTime=0.5)
        events = self.rows(self.run_model(), 'events.csv')
        flee = next(e for e in events if e['type'] == 'flee')
        rally = next(e for e in events if e['type'] == 'rally')
        self.assertGreaterEqual(float(rally['time']) - float(flee['time']), 0.5 - 1e-8)
        self.assertGreaterEqual(float(rally['value']), s['profile']['rallyThreshold'])

    def test_attack_arc_respects_turn_rate(self):
        s = self.scenario
        s['duration'] = 1
        s['units'][0].update(position=[49.5,40], orientation=3.141592653589793)
        s['units'][1]['position'] = [50.5,40]
        s['profile'].update(turnRate=0.1, hitProbability=0)
        s['orders'] = []
        events = self.rows(self.run_model(), 'events.csv')
        self.assertFalse(any(e['type'] == 'attack' and e['actor'] == '0' for e in events))
        self.assertTrue(any(e['type'] == 'attack' and e['actor'] == '1' for e in events))

    def test_withdrawal_reaches_exit_with_multiple_ranks(self):
        s = self.scenario
        s['duration'] = 35
        s['units'] = s['units'][:1]
        s['units'][0].update(count=20, columns=4, position=[20,40], rally=[3,40])
        s['orders'] = [dict(unit=0,type='Withdraw',target=[3,40],time=0)]
        summary = json.loads((self.run_model()/'summary.json').read_text())
        self.assertEqual(summary['units'][0]['exited'], 20)

    def test_attack_cooldown_is_independent_of_step_size(self):
        s = self.scenario
        s['duration'] = 6
        s['units'][0]['position'] = [49.5,40]
        s['units'][1]['position'] = [50.5,40]
        s['profile']['hitProbability'] = 0
        counts = []
        for dt in (0.1, 0.05):
            s['dt'] = dt
            events = self.rows(self.run_model(name=f'cooldown-{dt}'), 'events.csv')
            attacks = [e for e in events if e['type'] == 'attack']
            counts.append(len(attacks))
            times = [float(e['time']) for e in attacks if e['actor'] == '0']
            for a, b in zip(times, times[1:]):
                self.assertGreaterEqual(b-a, s['profile']['attackInterval'] - 1e-8)
        self.assertEqual(counts, [8, 8])

    def test_symmetric_duels_have_no_large_side_bias(self):
        s = self.scenario
        s.update(duration=30, trajectory=False, diagnostics=False)
        s['units'][0]['position'] = [49.5,40]
        s['units'][1]['position'] = [50.5,40]
        wins = [0, 0]
        for seed in range(100):
            s['seed'] = seed
            summary = json.loads((self.run_model(name=f'symmetry-{seed}')/'summary.json').read_text())
            if summary['winner'] is not None:
                wins[summary['winner']] += 1
        self.assertGreater(sum(wins), 70)
        self.assertLess(abs(wins[0]-wins[1]), 25)

    def test_flank_stress_changes_morale_from_actual_orientation(self):
        s = self.scenario
        s['duration'] = 1
        s['units'][0].update(position=[49.5,40], orientation=3.141592653589793)
        s['units'][1]['position'] = [50.5,40]
        s['orders'] = []
        s['profile'].update(turnRate=0.001, hitProbability=0, moraleRecover=0,
                            fatigueStress=0, flankStress=0.1)
        with_flank = self.rows(self.run_model(name='flank-on'), 'trajectory.csv')
        s['profile']['flankStress'] = 0
        without_flank = self.rows(self.run_model(name='flank-off'), 'trajectory.csv')
        a = [r for r in with_flank if r['id'] == '0'][-1]
        b = [r for r in without_flank if r['id'] == '0'][-1]
        self.assertGreater(float(b['morale']) - float(a['morale']), 0.05)

    def test_local_casualty_shock_is_applied_once(self):
        s = self.scenario
        s['duration'] = 4
        s['units'][0].update(position=[49.5,40], count=2, columns=1)
        s['units'][1].update(position=[50.5,40], count=2, columns=1)
        s['orders'] = []
        s['profile'].update(hitProbability=1, flankStress=0, moraleRecover=0,
                            supportRecovery=0, fatigueStress=0, fleeingStress=0)
        events = self.rows(self.run_model(), 'events.csv')
        shocks = [e for e in events if e['type'] == 'morale_loss']
        self.assertEqual(len(shocks), 2)
        self.assertEqual({e['actor'] for e in shocks}, {'1', '3'})
        self.assertEqual(len({e['time'] for e in shocks}), 1)

    def test_distant_casualty_does_not_shock_observers(self):
        s = self.scenario
        s['duration'] = 2
        s['units'][0].update(position=[49.5,40], count=2, columns=1, spacing=5)
        s['units'][1].update(position=[50.5,40], count=2, columns=1, spacing=5)
        s['orders'] = []
        s['profile'].update(hitProbability=1, perception=20, casualtyShockRadius=3,
                            flankStress=0, moraleRecover=0, supportRecovery=0,
                            fatigueStress=0, fleeingStress=0)
        events = self.rows(self.run_model(), 'events.csv')
        self.assertTrue(any(e['type'] == 'disabled' for e in events))
        self.assertFalse(any(e['type'] == 'morale_loss' for e in events))

    def test_invalid_scenario_is_rejected(self):
        self.scenario['dt'] = 0
        path = self.root/'bad.json'; path.write_text(json.dumps(self.scenario))
        result = subprocess.run([str(ENGINE),str(path),str(self.root/'bad')],capture_output=True)
        self.assertNotEqual(result.returncode,0)

    def test_step_size_comparison_for_free_march(self):
        s = self.scenario
        s['units'] = s['units'][:1]
        s['orders'] = [dict(unit=0,type='MoveTo',target=[65,40],time=0)]
        a = self.rows(self.run_model(name='dt1'),'trajectory.csv')[-1]
        s['dt'] = 0.05
        b = self.rows(self.run_model(name='dt2'),'trajectory.csv')[-1]
        self.assertLess(abs(float(a['x'])-float(b['x'])),0.15)


if __name__ == '__main__':
    unittest.main()
