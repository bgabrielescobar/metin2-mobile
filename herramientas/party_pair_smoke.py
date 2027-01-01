"""Native LAN group round trip with two temporary characters."""
import json
import subprocess
from pathlib import Path
import world_live_smoke as world


def run(output, *, commerce=False, market=False):
    if output.exists():
        raise SystemExit("Use a new output path")
    probe=world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe'
    host=json.loads((world.GAME/'network.json').read_bytes())['host']
    args=(probe,host,11000,11011,60)
    accounts=[]
    report=dict(host=host,auth_port=11000,game_port=11011,android_used=False,success=False,cleanup_results=[])
    def checkpoint():
        report['qa_accounts']=[a.metadata() for a in accounts]
        temp=output.with_suffix('.tmp')
        temp.write_text(json.dumps(report,indent=2))
        temp.replace(output)
    clients=[]
    try:
        for i in range(2):
            account=world.TemporaryWorldAccount.new(checkpoint)
            accounts.append(account)
            account.create()
            account.create_character(*args)
        for i,mode in enumerate(['--market-peer','--market-guest'] if market else ['--commerce-peer','--commerce-guest'] if commerce else ['--party-peer','--party-lead']):
            a=accounts[i]
            if not a.discover_character():raise world.SmokeError('PARTY_ACCOUNT_MISSING')
            client=subprocess.Popen([str(probe),mode,host,'11000','11011','0'],cwd=world.GAME,
                                    text=True,stdin=subprocess.PIPE,stdout=subprocess.PIPE)
            clients.append(client)
            client.stdin.write(a.login+'\n'+a.password+'\n'+accounts[1-i].character_name+'\n')
            if market and i==1:client.stdin.write(a.storage_key+'\n')
            client.stdin.close()
        for i in [1,0]:
            client=clients[i]
            code=client.wait(timeout=(100 if commerce else 70) if i else 15)
            events=[s for s in client.stdout.read().splitlines() if s.isupper() and s.isalpha()]
            report[str(i)]=dict(code=code,events=events)
            print(i,code,events,flush=True)
            if code and (not market or clients[0].poll() is None):break
        report['success']=all(c.returncode==0 for c in clients)
    finally:
        for c in clients:
            if c.poll() is None:
                c.terminate()
                c.wait(timeout=10)
        for a in accounts:
            try:ok=a.remove_after_disconnect(*args)
            except world.SmokeError:ok=False
            report['cleanup_results'].append(ok)
        report['success'] &= all(report['cleanup_results'])
        checkpoint()
        print('Cleanup',report['cleanup_results'])
    return report['success']


if __name__=='__main__':
    import sys
    raise SystemExit(0 if run(Path(sys.argv[1])) else 1)
