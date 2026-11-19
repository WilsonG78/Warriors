"""Build a schematic Kokenhausen (1601) scenario, inspired by Waniek (2014)."""
import argparse
import json
import math
from pathlib import Path

PAPER = 'https://www.mimuw.edu.pl/~vua/files/waniek2014petro.pdf'
ABSTRACT = 'https://www.ifaamas.org/Proceedings/aamas2014/aamas/p1407.pdf'


def build_scenario(scale=0.1, skirmish=False):
    if not math.isfinite(scale) or not 0 < scale <= 1:
        raise ValueError('scale must be in (0, 1]')
    # Strength categories follow Petro IV-A; group splits and coordinates are assumptions.
    groups = [
        (0, 0, 'Commonwealth left cavalry', 'hussar', 1000, 180, 110, 50, 1.4),
        (1, 0, 'Commonwealth right cavalry', 'hussar', 1300, 180, 250, 50, 1.4),
        (2, 0, 'Commonwealth reserve', 'hussar', 600, 100, 180, 40, 1.4),
        (3, 0, 'Commonwealth infantry', 'infantry', 300, 150, 180, 50, .85),
        (4, 0, 'Commonwealth guns (proxies)', 'gun_proxy', 9, 190, 180, 9, 3),
        (5, 1, 'Swedish right cavalry', 'reiter', 2000, 310, 110, 50, 1.4),
        (6, 1, 'Swedish left cavalry', 'reiter', 2000, 310, 250, 50, 1.4),
        (7, 1, 'Swedish infantry', 'infantry', 900, 330, 180, 50, .85),
        (8, 1, 'Swedish guns (proxies)', 'gun_proxy', 17, 290, 180, 17, 3),
    ]
    units = []
    order_times = {0: 5, 1: 5, 2: 35, 3: 12, 5: 0, 6: 0, 7: 0}
    targets = {0: [310,110], 1: [310,250], 2: [240,110], 3: [260,180],
               5: [180,110], 6: [180,250], 7: [230,180]}
    orders = []
    for uid, side, name, profile, strength, x, y, columns, spacing in groups:
        count = max(1, round(strength*scale))
        # Reduce frontage and depth together rather than leaving long empty ranks.
        cols = min(count, max(1, round(columns*math.sqrt(scale))))
        units.append(dict(id=uid, side=side, name=name, profile=profile,
                          count=count, columns=cols, spacing=spacing,
                          position=[x,y], orientation=math.pi if side else 0,
                          rally=[510 if side else 10,y],
                          historical_category_strength=strength))
        if uid in order_times:
            orders.append(dict(unit=uid, type='Engage', target=targets[uid], time=order_times[uid]))
    return dict(
        format_version=1, name=('kokenhausen-full' if scale==1 else 'kokenhausen-pilot')+('-skirmish' if skirmish else ''),
        seed=42, dt=.1, duration=240, sample_interval=2, command_delay=.5,
        report_interval=1, break_fraction=.5, trajectory=True, diagnostics=False,
        map=dict(width=520,height=360,obstacles=[]),
        profile=dict(fatigueMove=.002, fatigueFight=.005, fatigueRecover=.01,
                     casualtyShock=.035, moraleRecover=.006, supportRecovery=.001),
        profiles=dict(
            hussar=dict(attributes=dict(radius=.6,speed=4,turnRate=1.6,perception=55,
                                       initialMorale=.85,panicThreshold=.22),
                        melee=dict(range=2,interval=1.5,hitProbability=.16),
                        mounted=dict(acceleration=2,chargeMinSpeed=2.5,chargeHitBonus=.15)),
            reiter=dict(attributes=dict(radius=.6,speed=3,turnRate=1.6,perception=55,
                                       initialMorale=.85,panicThreshold=.22),
                        melee=dict(range=1.5,interval=1.5,hitProbability=.12),
                        ranged=dict(minRange=3,range=40,preferredRange=30,interval=10,
                                    hitProbability=.12,ammunition=18,keepDistance=skirmish),
                        mounted=dict(acceleration=2,chargeMinSpeed=2.5,chargeHitBonus=0)),
            infantry=dict(attributes=dict(speed=1.2,perception=65,initialMorale=.8),
                          melee=dict(range=1.15,interval=2,hitProbability=.1),
                          ranged=dict(minRange=3,range=50,preferredRange=40,interval=12,
                                      hitProbability=.12,ammunition=16,keepDistance=False)),
            gun_proxy=dict(attributes=dict(radius=.7,speed=.05,turnRate=.5,perception=150,
                                           casualtyShock=.01,initialMorale=.8),
                           melee=None,
                           ranged=dict(minRange=10,range=140,preferredRange=120,interval=20,
                                       hitProbability=.35,ammunition=12,keepDistance=False))),
        units=units, orders=orders,
        historical_metadata=dict(
            battle='Kokenhausen / Koknese', date='1601-06-23',
            sources=[dict(url=PAPER,sections=['III-C','IV-A','V']),dict(url=ABSTRACT,section='3')],
            strength_basis=dict(commonwealth_cavalry=2900,commonwealth_infantry=300,
                                commonwealth_guns=9,swedish_cavalry=4000,
                                swedish_infantry=900,swedish_guns=17),
            agent_fraction=scale, tactical_variant='skirmish' if skirmish else 'position_fire',
            side_names={'0':'Rzeczpospolita','1':'Szwecja'},
            status='Exploratory schematic scenario, not a reproduction of Petro or a validated historical reconstruction.',
            assumptions=[
                'Reduced runs sample force composition; agents are not ten-person squads and losses must not be multiplied by ten.',
                'Coordinates, frontage, group splits and order times are author assumptions; map is not georeferenced.',
                'Open field only; siege, town, river and terrain elevations are outside this scenario.',
                'All Commonwealth cavalry is approximated as hussars; mixed cavalry composition is omitted.',
                'Gun proxies use single-target instantaneous ranged attacks; no crews, splash, scatter or ballistics.',
                'Position fire is not caracole; skirmish changes only keepDistance and is not the full Petro alternative.',
                'No endurance, armour, lance breakage, regrouped charges or coordinated volleys.',
                'Numeric profiles are working hypotheses in metres/seconds, not Petro table values or historical measurements.',
                'No scripted winner, forced rout or historical casualty targets.'
            ]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--scale',type=float,default=.1)
    parser.add_argument('--skirmish',action='store_true')
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    try:
        scenario=build_scenario(args.scale,args.skirmish)
    except ValueError as error:
        parser.error(str(error))
    # Avoid accidental replacement of hand-edited scenarios.
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with args.output.open('x') as stream:
        json.dump(scenario,stream,indent=2,ensure_ascii=False)
        stream.write('\n')
    print(f'{args.output}: {sum(u["count"] for u in scenario["units"])} agents')


if __name__=='__main__':
    main()
