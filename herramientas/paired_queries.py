"""One short-lived MariaDB client for the isolated two-rider test only."""
from contextlib import contextmanager
import queue
import secrets
import subprocess
import threading

import world_live_smoke as world
from guild_war_live_smoke import guard


@contextmanager
def paired_queries():
    # Pin the exact in-memory Docker container for this run. Never reconnect,
    # retry a write, or fall back to the regular database on a failure.
    from cuentas import _qa_database
    guard()
    cmd = ['docker','exec','-i',_qa_database(),'sh','-c',
           'exec mariadb --protocol=socket -uroot -p"$MARIADB_ROOT_PASSWORD" '
           '--batch --raw --unbuffered --skip-column-names --skip-reconnect']
    lines = queue.Queue()
    proc = subprocess.Popen(cmd, cwd=world.GAME, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=subprocess.DEVNULL, text=True, encoding='utf8')
    def reader():
        try:
            for line in proc.stdout:
                lines.put(line.rstrip('\r\n'))
        finally:
            lines.put(None)

    def run(statement):
        if proc.poll() is not None:
            raise world.SmokeError('PAIR_DB_CLOSED')
        mark = 'end_'+secrets.token_hex(16)
        proc.stdin.write(statement.rstrip().rstrip(';')+';\n'+"SELECT '"+mark+"';\n")
        proc.stdin.flush()
        response = []
        while True:
            try:
                line = lines.get(timeout=30)
            except queue.Empty:
                proc.kill()
                raise world.SmokeError('PAIR_DB_TIMEOUT') from None
            if line is None:
                raise world.SmokeError('PAIR_DB_DISCONNECTED')
            if line==mark:
                return response
            response.append(line.split('\t'))

    thread = threading.Thread(target=reader,daemon=True)
    thread.start()
    prior = world.auth.rows
    try:
        if run('SELECT 1')!=[['1']]:
            raise world.SmokeError('PAIR_DB_INVALID')
        world.auth.rows = run
        yield
    finally:
        world.auth.rows = prior
        try:
            proc.stdin.close()
            proc.wait(timeout=5)
        except (OSError,subprocess.TimeoutExpired):
            proc.kill()
            proc.wait(timeout=5)
        thread.join(timeout=2)
        proc.stdout.close()

