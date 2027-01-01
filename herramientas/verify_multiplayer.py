"""Check six two-client reports against a single Android build."""
import argparse
import hashlib
import json
from pathlib import Path


def require(ok, label):
    if not ok:
        raise ValueError(label)


def verify(folder, apk):
    with apk.open('rb') as stream:
        sha = hashlib.sha256()
        for chunk in iter(lambda: stream.read(1048576), b''):
            sha.update(chunk)
        digest = sha.hexdigest()
    flows = {
        'party': ('party_events', 'READY NEARBY JOINED CHAT DISBANDED REJOINED LEFT'),
        'guild': ('commerce_events', 'READY NEARBY OFFER TRADED GUARDIAN FOUNDED INVITED JOINED GRADED DISBANDED'),
        'leader': ('leader_events', 'READY NEARBY MEMBER PROMOTED RESTORED'),
        'gear': ('gear_events', 'READY NEARBY GEAR TRANSFERRED'),
        'market': ('market_events', 'READY NEARBY MULTIPLE RECEIVED SIGN VISITED BOUGHT'),
        'buyer': ('market_events', 'READY NEARBY PUBLISHED SOLD'),
    }
    evidence = {}
    for name, (key, sequence) in flows.items():
        report = json.loads((folder/name/'resultado-world-live.json').read_bytes())
        for flag in ('success', 'android_used', 'temporary_accounts_characters_indexes_removed',
                     'android_qa_gate_removed'):
            require(report[flag] is True, name + '/' + flag)
        require(report['credentials_persisted'] is False, name + '/credentials')
        require(report['apk_sha256'].lower() == digest, name + '/apk')
        row = report['results']['android_world']
        require(row[key] == sequence.split(), name + '/events')
        evidence[name] = {key: row[key]}
        fields = {
            'leader': ['grade_history', 'grade_persisted'],
            'gear': ['gear', 'review_pages', 'early_accept_blocked'],
            'market': ['seller', 'buyer', 'storage_reopened'],
            'buyer': ['seller', 'buyer', 'cancel_verified', 'confirmed_purchases', 'receipt_verified'],
            'guild': ['recipient_potions'],
        }
        evidence[name].update({k: row[k] for k in fields.get(name, [])})
    g = evidence['gear']
    require(g['review_pages'] == 3 and g['early_accept_blocked'] and
            g['gear'] == [dict(count=1, sockets=[28030]+[0]*5, attributes=[[5,7]]+[[0,0]]*6)], 'gear')
    require(evidence['leader']['grade_history'] == [15,14,15] and evidence['leader']['grade_persisted'], 'leader')
    require(evidence['guild']['recipient_potions'] == dict(before=0, after_relogin=3), 'guild')
    for name, amount, blue in [('buyer',4900,0), ('market',5025,2)]:
        sale = evidence[name]
        require(sale['buyer'] == dict(yang=amount, red=3, blue=0, bag=0) and
                sale['seller'] == dict(yang=10000-amount, red=0, blue=blue, bag=0), name + '/balances')
    b = evidence['buyer']
    require(b['cancel_verified'] and b['receipt_verified'] and b['confirmed_purchases'] == 1, 'buyer')
    require(evidence['market']['storage_reopened'], 'storage')
    return dict(apk_sha256=digest, flows=evidence)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('apk', type=Path)
    args = parser.parse_args()
    print(json.dumps(verify(args.folder, args.apk), indent=2))
