from pathlib import Path
import json, math, re
from statistics import median
def metrics(samples):
    values=sorted(samples)
    if not values:raise ValueError('Missing frame data')
    return dict(count=len(values),median=round(median(values),3),p95=round(values[math.ceil(len(values)*.95)-1],3),
                worst=round(values[-1],3),over25=sum(t>25 for t in values), over50=sum(t>50 for t in values),
                over100=sum(t>100 for t in values))

# M2Frame reports nested detail too. For example, "actors" already
# contains sky, ground_items and characters, and ui contains controls.
_RENDER_STAGES = ('update','prepare','setup','shadows','terrain','objects',
                  'trees','actors','player','water','probes','ui')

def render_profile(rows):
    """Elapsed time in instrumented stages (us) and HUD counts per frame."""
    if not rows:raise ValueError('Missing render samples')
    values={k:[] for k in ('work','ui','controls','hud_calls','hud_batches')}
    required=set(_RENDER_STAGES)|{'controls','hud_calls','hud_batches'}
    for row in rows:
        if not required.issubset(row):raise ValueError('Partial render trace')
        if row['hud_batches']>row['hud_calls'] or row['controls']>row['ui']:
            raise ValueError('Inconsistent render counters')
        values['work'].append(sum(row[k] for k in _RENDER_STAGES))
        for key in ('ui','controls','hud_calls','hud_batches'):
            values[key].append(row[key])
    def summarize(samples):
        data=metrics(samples)
        return dict(mean=round(sum(samples)/len(samples),2),
                    **{k:data[k] for k in ('count','median','p95','worst')})
    result={k:summarize(samples) for k,samples in values.items()}
    # Only a budget comparison. Presentation also depends on GPU and OS.
    result['work_over_60hz']=sum(us*60>1000000 for us in values['work'])
    return result

def measure(folder, log, *, with_render=False):
    times=json.loads((folder/'times.json').read_text())
    idle=json.loads((folder/'idle.json').read_text())
    if idle.get('gap') or len(times)<2 or times!=sorted(set(times)):
        raise ValueError('Incomplete SurfaceFlinger trace')
    shown=metrics([(b-a)/1e6 for a,b in zip(times,times[1:])])
    frames=[]
    visual=[]
    render=[]
    for line in log.splitlines():
        match=re.match(r'\s*(\d+\.\d+)\s+\d+\s+\d+\s+I\s+M2Frame\s*:\s*frame=(\d+)',line)
        if match and times[0]/1e9 <= float(match[1]) <= times[-1]/1e9:
            frames.append(int(match[2])/1000)
            if with_render:
                render.append({k:int(v) for k,v in re.findall(r'\b(\w+)=(\d+)',line)})
            sample=re.search(r'\bvisual_us=(\d+)',line)
            if sample:visual.append(int(sample[1])/1000)
    # The game can produce more buffers than SurfaceFlinger presents.
    # Missing log coverage and overproduction must not be conflated.
    if len(frames)<shown['count']*.95:raise ValueError('Frame coverage')
    result=dict(display=shown,game=metrics(frames),fps=idle['presentation']['mean_fps'])
    if visual:
        if len(visual)!=len(frames):raise ValueError('Partial animation trace')
        result['visual_resets']=visual.count(0)
        result['visual']=metrics([v for v in visual if v>0])
    if with_render:result['render']=render_profile(render)
    return result
if __name__=='__main__':
    import argparse
    args=argparse.ArgumentParser()
    args.add_argument('frames',type=Path)
    args.add_argument('runs',type=Path)
    options=args.parse_args()
    data={p.name:measure(p,options.frames.read_text(encoding='utf-8-sig')) for p in options.runs.glob('route-*')}
    if not data:raise ValueError('Missing routes')
    print(json.dumps(data,indent=2))
