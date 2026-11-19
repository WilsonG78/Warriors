"""Paired-seed pilot runs with raw results and Wilson 95% win-rate intervals."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import json
import math
from pathlib import Path
import shutil
import statistics
import subprocess


def wilson(wins, total):
    z = 1.96
    p = wins / total
    denominator = 1 + z*z/total
    center = (p + z*z/(2*total)) / denominator
    half = z*math.sqrt(p*(1-p)/total + z*z/(4*total*total)) / denominator
    return [center-half, center+half]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--engine', type=Path, default=Path('build/release/warriors'))
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--runs', type=int, default=100)
    parser.add_argument('--jobs', type=int, default=1)
    parser.add_argument('--resume', action='store_true')
    parser.add_argument('--scenarios', nargs='+', default=[
        'scenarios/open.json', 'scenarios/trench.json', 'scenarios/flank.json'])
    parser.add_argument('--dt', type=float, nargs='+', default=[0.1, 0.05])
    args = parser.parse_args()
    if args.runs <= 0 or args.jobs <= 0:
        parser.error('--runs and --jobs must be positive')
    args.output.mkdir(parents=True, exist_ok=args.resume)
    engine = str(args.engine.resolve())
    fingerprint = hashlib.sha256(Path(engine).read_bytes()).hexdigest()
    manifest = args.output / 'manifest.json'
    if manifest.exists() and json.loads(manifest.read_text())['engine_sha256'] != fingerprint:
        raise RuntimeError('Cannot resume results produced by a different engine binary')
    archived_engine = args.output / ('warriors-used.exe' if engine.endswith('.exe') else 'warriors-used')
    if not archived_engine.exists():
        shutil.copy2(engine, archived_engine)
    elif hashlib.sha256(archived_engine.read_bytes()).hexdigest() != fingerprint:
        raise RuntimeError('Archived engine binary does not match this experiment')
    manifest.write_text(json.dumps(dict(engine_sha256=fingerprint, engine=engine,
                                        archived_engine=str(archived_engine.resolve())), indent=2)+'\n')
    tasks = []
    for path in args.scenarios:
        base = json.loads(Path(path).read_text())
        for dt in args.dt:
            for seed in range(args.runs):
                scenario = dict(base, seed=seed, dt=dt, trajectory=False, diagnostics=False)
                name = f'{Path(path).stem}-dt{dt}-seed{seed}'
                tasks.append((name, scenario))
    if len({name for name, _ in tasks}) != len(tasks):
        parser.error('Scenario filenames and dt values must be unique')

    def run(task):
        name, scenario = task
        config = args.output / f'{name}.json'
        dest = args.output / name
        if dest.exists():
            if not args.resume or not config.exists() or json.loads(config.read_text()) != scenario:
                raise RuntimeError(f'Existing run has different input: {dest}')
            if not (dest/'summary.json').exists():
                # This directory belongs to this exact generated task and contains a partial run.
                shutil.rmtree(dest)
        config.write_text(json.dumps(scenario))
        if not (dest/'summary.json').exists():
            subprocess.run([engine, str(config), str(dest)], check=True, stdout=subprocess.DEVNULL)
        summary = json.loads((dest/'summary.json').read_text())
        return dict(scenario=scenario['name'], dt=scenario['dt'], seed=scenario['seed'],
                    winner=summary['winner'], disabled=sum(u['disabled'] for u in summary['units']),
                    first_contact=summary['first_contact'], gap_crossings=summary['gap_crossings'])

    rows = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for row in pool.map(run, tasks):
            rows.append(row)
            if len(rows) % 25 == 0:
                print(f'Completed {len(rows)}/{len(tasks)}', flush=True)
    aggregates = []
    for name, dt in dict.fromkeys((r['scenario'], r['dt']) for r in rows):
        group = [r for r in rows if r['scenario'] == name and r['dt'] == dt]
        losses = [r['disabled'] for r in group]
        aggregates.append(dict(scenario=name, dt=dt, runs=len(group),
                               mean_disabled=statistics.mean(losses),
                               median_disabled=statistics.median(losses),
                               min_disabled=min(losses), max_disabled=max(losses),
                               side0_wins=sum(r['winner'] == 0 for r in group),
                               side1_wins=sum(r['winner'] == 1 for r in group),
                               side0_win_interval=wilson(sum(r['winner'] == 0 for r in group), len(group)),
                               unresolved=sum(r['winner'] is None for r in group)))
    with (args.output/'results.csv').open('w') as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0])
        writer.writeheader()
        writer.writerows(rows)
    (args.output/'aggregate.json').write_text(json.dumps(aggregates, indent=2)+'\n')
    print(json.dumps(aggregates, indent=2))


if __name__ == '__main__':
    main()
