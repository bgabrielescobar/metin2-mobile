"""Coordinate two independent Android QA sessions on the same host clock."""
import json
import os
from pathlib import Path
import re
import time


class PairClock:
    def __init__(self, folder, peer, serial):
        self.folder = Path(folder)
        self.peer = Path(peer)
        self.serial = serial
        if (not re.fullmatch(r'emulator-[0-9]+', serial or '') or
                self.peer.parent != self.folder.parent or self.peer == self.folder or
                not re.fullmatch(r'qa[0-9]+[a-z]?', self.peer.name)):
            raise ValueError('Invalid emulator pair')

    def require_running(self):
        # world.main writes each report via atomic rename on this same host.
        other = self.peer/'result.json'
        if other.is_file():
            report = json.loads(other.read_bytes())
            if report.get('completed_utc') and not report.get('success'):
                raise RuntimeError('Peer exited before completing its session')

    def meet(self, phase, timeout=120):
        marker = self.folder / (phase + '.json')
        temp = marker.with_suffix('.tmp')
        now = time.monotonic()
        payload = dict(serial=self.serial, at=now, peer=self.peer.name, phase=phase)
        with temp.open('x', encoding='utf8') as stream:
            json.dump(payload, stream)
        os.replace(temp, marker)
        other = self.peer / marker.name
        while not other.is_file():
            self.require_running()
            if time.monotonic() - now >= timeout:
                raise TimeoutError('Peer did not reach ' + phase)
            time.sleep(.25)
        data = json.loads(other.read_bytes())
        if (data.get('phase') != phase or data.get('peer') != self.folder.name or
                not re.fullmatch(r'emulator-[0-9]+', data.get('serial','')) or
                data['serial'] == self.serial or abs(now-data['at']) > timeout):
            raise ValueError('Mismatched or stale peer')
        return max(data['at'], now)
