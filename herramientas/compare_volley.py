"""Compare timed five-character Android volleys with no screen capture.

Use reports generated with --touch --measure. The character draw counter is a
proxy for rendering throughput, not a measurement of display presentation.
"""
import argparse
import json
from pathlib import Path


def measure(folder):
    result=json.loads((folder/'result.json').read_text(encoding='utf-8'))
    android=result['results']['android_world']
    remote=android['volley']
    if not (result['success'] and result['android_qa_gate_removed'] and
            result['cleanup_results']==[True]*5 and remote['confirmed_damage']==4 and
            remote['remote_flights_started']==remote['remote_flights_released']==remote['remote_flights_impacted']==4
            and remote['remote_flights_timeout']==0 and android['touch']['damage_events']>0):
        raise ValueError(f'Incomplete run in {folder}')
    samples=json.loads((folder/'samples.json').read_text(encoding='utf-8'))
    def closest(t):
        row=min(samples,key=lambda s:abs(s['seconds']-t))
        if abs(row['seconds']-t)>.15 or row['remote_players_visible']!=4:
            raise ValueError(f'Missing measurement near {t} seconds in {folder}')
        return row
    # The sustained sampling loop starts at 15.6 s, after the last input command.
    begin,end=closest(15.8),closest(18.5)
    span=end['seconds']-begin['seconds']
    draws=end['character_draws']-begin['character_draws']
    if draws<=0:raise ValueError(f'No character draws in {folder}')
    return dict(run=folder.name,sha256=result['apk_sha256'],start=begin['seconds'],end=end['seconds'],
                draws=draws,draws_per_second=round(draws/span,2),trail_frames=remote['remote_trail_frames'],
                peak_in_flight=remote['remote_flying_peak'],damage_confirmations=remote['confirmed_damage']+1)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('folders',type=Path,nargs='+')
    args=parser.parse_args()
    print(json.dumps([measure(folder) for folder in args.folders],indent=2))
