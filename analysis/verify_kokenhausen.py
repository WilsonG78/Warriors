"""Summarize archived paired Kokenhausen runs; do not infer historical validation."""
import argparse
import csv
import json
from pathlib import Path


def summarize(root):
    rows = []
    for path in sorted(root.glob('*/summary.json')):
        summary = json.loads(path.read_text())
        scenario = json.loads((path.parent/'scenario.json').read_text())
        ids = {}
        index = 0
        for unit in scenario['units']:
            for _ in range(unit['count']):
                ids[index] = unit.get('profile', 'default')
                index += 1
        shots = 0
        first_shot = None
        with (path.parent/'events.csv').open() as stream:
            for event in csv.DictReader(stream):
                if event['type'] == 'ranged_attack' and ids.get(int(event['actor'])) == 'reiter':
                    shots += 1
                    first_shot = float(event['time']) if first_shot is None else first_shot
        row = dict(run=path.parent.name, seed=scenario['seed'], dt=scenario['dt'],
                   duration=summary['time'], winner=summary['winner'], reiter_shots=shots,
                   reiter_first_shot=first_shot)
        for side in [0, 1]:
            units = [u for u in summary['units'] if u['side'] == side]
            for key in ['active', 'disabled', 'exited', 'fleeing']:
                row[f'side{side}_{key}'] = sum(u[key] for u in units)
        rows.append(row)
    return rows


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    args = parser.parse_args()
    rows = summarize(args.root)
    (args.root/'verification.json').write_text(json.dumps(rows, indent=2)+'\n')
    print(json.dumps(rows, indent=2))
