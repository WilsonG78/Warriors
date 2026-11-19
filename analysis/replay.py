"""Create a standalone HTML trajectory player: python analysis/replay.py outputs/open."""
import argparse
import csv
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('run', type=Path)
    args = parser.parse_args()
    scenario = json.loads((args.run/'scenario.json').read_text())
    frames = {}
    with (args.run/'trajectory.csv').open() as f:
        for r in csv.DictReader(f):
            frames.setdefault(r['time'], []).append([int(r['id']),int(r['side']),float(r['x']),float(r['y']),r['ability'],r['behavior'],float(r['orientation']),float(r.get('radius',scenario.get('profile',{}).get('radius',.3))),r.get('profile','default'),int(r['unit'])])
    data = json.dumps(dict(scenario=scenario,frames=list(frames.values()),times=list(frames))).replace('<','\\u003c')
    html = '''<!doctype html><meta charset="utf-8"><title>Warriors — replay</title>
<style>body{font:16px system-ui;background:#182028;color:#eef;margin:24px}canvas{display:block;background:#e3dfc9;width:min(100%,1100px)}input{width:65%}button{padding:8px}p{max-width:950px}</style>
<h1 id="title">Warriors — trajectory replay</h1><p id="context"></p><p>Blue / red: sides. Orange: fleeing. Gray: disabled (not necessarily killed). Circle size follows the agent profile. Dark outline: mounted. Exited soldiers are hidden.</p>
<button id="play">Play / pause</button> <input id="frame" type="range" min="0" value="0"> <span id="time"></span> <label><input id="labels" type="checkbox" style="width:auto" checked> Unit labels</label>
<canvas id="map" width="1100" height="880"></canvas>
<script>const data=DATA; const slider=document.querySelector('#frame'), canvas=document.querySelector('canvas'),ctx=canvas.getContext('2d');
slider.max=data.frames.length-1;let playing=false;
const labels=document.querySelector('#labels'),meta=data.scenario.historical_metadata;
document.querySelector('#title').textContent='Warriors — '+data.scenario.name;
if(meta)document.querySelector('#context').textContent='Blue: '+meta.side_names?.['0']+'; red: '+meta.side_names?.['1']+'. '+meta.status;
function draw(){const i=+slider.value,s=data.scenario,m=s.map;canvas.height=canvas.width*m.height/m.width;const scale=canvas.width/m.width;
ctx.clearRect(0,0,canvas.width,canvas.height);ctx.save();ctx.scale(scale,scale);
if(m.trench){const t=m.trench;ctx.fillStyle='#645b4b';ctx.fillRect(t.x-t.width/2,0,t.width,t.gap_y-t.gap_width/2);ctx.fillRect(t.x-t.width/2,t.gap_y+t.gap_width/2,t.width,m.height);}
for(const o of m.obstacles||[]){ctx.fillStyle=o.type==='wall'?'#353d46':'#645b4b';ctx.fillRect(o.x,o.y,o.width,o.height);}
for(const [id,side,x,y,ability,behavior,angle,radius,profile,unit] of data.frames[i]){if(ability==='exited')continue;ctx.fillStyle=ability==='disabled'?'#777':behavior==='flee'?'#e88b14':side===0?'#176dc0':'#b92d43';ctx.beginPath();ctx.arc(x,y,radius,0,Math.PI*2);ctx.fill();if(s.profiles?.[profile]?.mounted){ctx.strokeStyle='#161616';ctx.lineWidth=.13;ctx.stroke();}if(ability==='active'){ctx.strokeStyle='#222';ctx.lineWidth=.08;ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(x+Math.cos(angle)*.6,y+Math.sin(angle)*.6);ctx.stroke();}}
if(labels.checked){const centers=new Map();for(const a of data.frames[i]){if(a[4]!=='active')continue;const c=centers.get(a[9])||[0,0,0];c[0]+=a[2];c[1]+=a[3];c[2]++;centers.set(a[9],c);}ctx.font=(m.width/110)+'px system-ui';ctx.textAlign='center';ctx.lineWidth=m.width/500;for(const u of s.units){const c=centers.get(u.id);if(!c)continue;const x=c[0]/c[2],y=c[1]/c[2]-m.width/100;ctx.strokeStyle='#e3dfc9';ctx.strokeText(u.name,x,y);ctx.fillStyle=u.side===0?'#104b85':'#8e1830';ctx.fillText(u.name,x,y);}}
ctx.restore();document.querySelector('#time').textContent=data.times[i]+' s';}
slider.oninput=draw;labels.onchange=draw;document.querySelector('#play').onclick=()=>playing=!playing;
setInterval(()=>{if(playing){slider.value=(+slider.value+1)%data.frames.length;draw();}},100);draw();</script>'''.replace('DATA',data)
    target=args.run/'replay.html';target.write_text(html)
    print(target.resolve())


if __name__=='__main__':
    main()
