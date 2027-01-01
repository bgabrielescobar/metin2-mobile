"""Retry interrupted ADB observations only. Never replay a touch or a login."""
import subprocess
import time

import world_live_smoke as world


class RetryReads:
    read_retries = 0

    def command(self, arguments, payload=None, allow_failure=False, timeout=20):
        args = list(arguments)
        # A wm setter succeeds silently. Never replay it as an empty observation.
        read = (args[:2] in (['shell','pidof'], ['shell','dumpsys'])
                or args in (['shell','wm','size'], ['shell','wm','density'])
                or args[:4] == ['shell','run-as',self.package,'cat']
                or args[:4] == ['shell','run-as',self.package,'sha256sum'])
        if not read or payload is not None or allow_failure:
            return super().command(arguments,payload,allow_failure,timeout)
        digest = args[:4] == ['shell','run-as',self.package,'sha256sum']
        deadline = time.monotonic()+(100 if digest else 35)
        while True:
            try:
                result = super().command(arguments,None,False,90 if digest else min(timeout,12))
                if result.stdout.strip():
                    return result
            except (subprocess.TimeoutExpired,world.SmokeError) as exc:
                if isinstance(exc,world.SmokeError) and str(exc)!='ANDROID_OPERATION_FAILED':
                    raise
            if time.monotonic()>=deadline:
                raise world.SmokeError('ADB_OBSERVATION_LOST')
            self.read_retries += 1
            time.sleep(1)
