"""Validate the running game's JSON monitor and campaign-test snapshots (stdlib only)."""
import argparse
import json
import socket
import time
import urllib.error
import urllib.request
from pathlib import Path


def validate(data):
    assert data['schemaVersion'] == 2 and data['ready'] is True and data['sessionId']
    assert data['world']['width'] == 1536 and data['world']['depth'] == 1536
    assert len(data['world']['roads']) == 36
    assert data['sequence'] > 0 and data['sampledAtUnixMs'] > 0
    assert len(data['regions']) == 19
    npcs, enemies, counts = data['npcs'], data['enemies'], data['counts']
    assert len({n['id'] for n in npcs + enemies}) == len(npcs) + len(enemies)
    assert counts['npcs'] == len(npcs) == sum(r['npcs'] for r in data['regions'])
    assert counts['npcsActive'] == sum(n['active'] for n in npcs)
    assert counts['monsters'] == sum(not e['boss'] for e in enemies)
    assert counts['monsters'] == sum(r['monsters'] for r in data['regions'])
    assert counts['spawnedBosses'] == sum(e['boss'] for e in enemies)
    assert counts['enemiesActive'] == sum(e['active'] for e in enemies)
    assert counts['enemiesSimulating'] == sum(e['simulating'] for e in enemies)
    for r in data['regions']:
        assert r['npcs'] == sum(n['region'] == r['id'] for n in npcs)
        assert r['monsters'] == sum(e['region'] == r['id'] and not e['boss'] for e in enemies)
        assert 0 <= r['mainStage'] <= 5 and 0 <= r['sideStage'] <= 3
        assert r['settlementType'] and r['ethos'] and r['situation']
    for n in npcs:
        assert n['name'] and 0 <= n['facing'] < 8 and 0 <= n['hp'] <= 65 and n['alive'] == (n['hp'] > 0)
        assert not n['simulating'] or n['active']
        assert n['housingStory'] and n['familyRole'] and n['houseNumber'] > 0
    households = {h['id']: h for h in data['households']}
    assert len({(h['region'], h['houseNumber']) for h in households.values()}) == len(households)
    assert len({n['residentId'] for n in npcs}) == len(npcs)
    for n in npcs:
        h = households[n['householdId']]
        assert n['residentId'] in h['members']
        assert n['familyId'] == h['familyId'] and n['region'] == h['region']
        assert n['houseNumber'] == h['houseNumber']
    assert sum(len(h['members']) for h in households.values()) == len(npcs)
    assert all(e['hp'] > 0 for e in enemies)
    assert all(0 <= e['facing'] < 8 and e['restSeconds'] >= 0 for e in enemies)
    people = data['adventurers']
    assert counts['adventurers'] == len(people)
    assert counts['adventurersAlive'] == sum(not a['dead'] for a in people)
    assert all(a['concept'] and len(a['equipment']) == 4 and a['hp'] >= 0 for a in people)
    assert all(n['purpose'] for n in npcs)
    assert 0 <= data['player']['stamina'] <= data['player']['maxStamina']
    assert data['eventMonitoring']['adventurerCombat']
    events = data['events']
    assert len(events) <= 200
    assert [int(e['id']) for e in events] == sorted({int(e['id']) for e in events})
    assert data['eventMonitoring']['total'] == len(events) + data['eventMonitoring']['dropped']
    assert data['eventMonitoring']['npcMurderGameplay'] is False


def read(url):
    with urllib.request.urlopen(url, timeout=3) as response:
        assert response.headers['Content-Type'] == 'application/json; charset=utf-8'
        assert response.headers['Cache-Control'] == 'no-store'
        assert response.headers.get('Access-Control-Allow-Origin') is None
        raw = response.read().decode('utf-8')
        return json.loads(raw, parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--url', default='http://127.0.0.1:8765')
    parser.add_argument('--snapshots', type=Path, default=Path('artifacts'))
    parser.add_argument('--snapshots-only', action='store_true',
                        help='Validate saved game snapshots without starting or contacting a server')
    args = parser.parse_args()
    for phase in ('overworld', 'dungeon', 'completed'):
        data = json.loads((args.snapshots / f'monitor-{phase}.json').read_text(encoding='utf-8'))
        validate(data)
        assert data['counts']['npcs'] == 950
        if phase == 'dungeon':
            assert data['instance'] == 4
            assert data['counts']['npcsActive'] == 0
            assert data['counts']['monsters'] == 1140
            assert data['counts']['spawnedBosses'] == 1
            assert data['counts']['enemiesActive'] == 1
        elif phase == 'completed':
            assert all(r['mainStage'] == 5 for r in data['regions']) and data['finalDefeated']
            assert sum(e['kind'] == 'invasion' for e in data['events']) == 1
        print(f'PASS snapshot {phase}: counts, Korean UTF-8, regions, inactive actors')
    if args.snapshots_only:
        return
    first = read(args.url + '/api/state')
    health = read(args.url + '/api/health')
    assert health['running'] and health['published'] > 0 and health['requests'] > 0
    validate(first)
    time.sleep(1.1)
    second = read(args.url + '/api/state')
    validate(second)
    assert second['processId'] == first['processId'] and second['sequence'] > first['sequence']
    assert second['sessionId'] == first['sessionId']
    assert second['sampledAtUnixMs'] > first['sampledAtUnixMs']
    assert second['npcs'] != first['npcs'], 'NPC behavior/position should update'
    assert '미라' in [n['name'] for n in second['npcs']]
    print('PASS live JSON sequence, timestamps, behavior updates')
    with urllib.request.urlopen(args.url, timeout=3) as response:
        assert response.headers['Content-Type'] == 'text/html; charset=utf-8'
        assert '등불이 머무는 세계' in response.read().decode('utf-8-sig')
    for path, headers, method, code in [('/missing', {}, 'GET', 404),
                                         ('/api/state', {'Host': 'example.invalid'}, 'GET', 403),
                                         ('/api/state', {}, 'POST', 404)]:
        request = urllib.request.Request(args.url + path, headers=headers, method=method)
        try:
            urllib.request.urlopen(request, timeout=3)
        except urllib.error.HTTPError as error:
            assert error.code == code
        else:
            raise AssertionError(f'Expected HTTP {code}')
    endpoint = urllib.parse.urlsplit(args.url)
    # A client stalled halfway through a request must not block subsequent readers.
    with socket.create_connection((endpoint.hostname, endpoint.port), timeout=3) as client:
        client.sendall(b'GET /api/state HTTP/1.1\r\n')
        before = time.monotonic()
        validate(read(args.url + '/api/state'))
        assert time.monotonic() - before < 2
    print('PASS HTML, loopback Host, unknown path, method and stalled-client handling')
    print(json.dumps({'performance': second['performance'], 'counts': second['counts']}, ensure_ascii=True))


if __name__ == '__main__':
    main()
