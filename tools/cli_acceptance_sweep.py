"""Drive the CLI through creation and validate each emitted character."""

import argparse, json, os, re, select, subprocess, sys, tempfile
from pathlib import Path
root = Path(__file__).resolve().parents[1]
races = json.loads((root / 'data/races.json').read_text())['races']
classes = [x['id'] for x in json.loads((root / 'data/classes.json').read_text())['classes']]
all_races = [r['id'] for r in races]
attrs = {r['id']: r['attributes'] for r in races}
skill_attr = {'acrobatics': 3,
 'aim': 0,
 'climbing': 5,
 'dexterity': 0,
 'fighting': 0,
 'grappling': 5,
 'perception': 0,
 'riding': 3,
 'stealth': 3,
 'swimming': 3,
 'throwing': 0,
 'animal_handling': 4,
 'bravado': 4,
 'charisma': 4,
 'deception': 4,
 'insight': 0,
 'negotiation': 2,
 'academia': 2,
 'knowledge_celestial': 2,
 'thaumetic_study.elemental': 2,
 'disguise': 2,
 'healing': 2,
 'investigation': 0,
 'repair': 2,
 'sailing': 2,
 'survival': 2,
 'creature_study.constructs': 2,
 'creature_study.beasts': 2}
for school in json.loads((root / 'data/thaumaturgy.json').read_text())['schools']:
    if school['aspects']:
        skill_attr[f"thaumetic_study.{school['id']}"] = 2
skill_attr['thaumetic_study.invocation'] = 2

def allowed(r, c):
    if c == 'berserker' and r in {'high_elf', 'golem', 'atlantean', 'sarophu'}:
        return False
    if c == 'scion' and r in {'atlantean', 'golem'}:
        return False
    return True
binary = Path(os.environ.get('THAUMATURGE_CLI', root / 'build/thaumaturge'))
catalog = json.loads((root / 'data/classes.json').read_text())['classes']

def run_pair(race, cls, tenet='', ability='', gear=False):
    name = next((r['name'] for r in races if r['id'] == race))
    profile = next((r for r in races if r['id'] == race))
    traits = ['Attractive', 'Legendary', 'Noble'] if profile.get('literate', True) else ['Literate', 'Legendary', 'Noble']
    skill_ranks = {}
    spells = 0
    steps = 0
    purchases = iter(['enchanted_scroll', 'mundane_source', 'scroll', 'potion', 'sword', 'done'] if gear else ['done'])
    writing = False
    with tempfile.TemporaryFile() as output:
        p = subprocess.Popen([binary], stdin=subprocess.PIPE, stdout=output, stderr=subprocess.PIPE, bufsize=0)
        tail = ''
        try:
            while True:
                if not select.select([p.stderr], [], [], 4)[0]:
                    raise RuntimeError('timeout')
                chunk = os.read(p.stderr.fileno(), 65536)
                if not chunk:
                    break
                tail += chunk.decode(errors='replace')
                if not tail.endswith(': '):
                    continue
                last = tail.splitlines()[-1]
                if last == 'Selection: ':
                    options = re.findall('^  \\d+\\) (.*)$', tail, re.M)
                    label = tail.splitlines()[-2 - len(options)]
                    ans = '1'
                    if label == 'Choose a race:':
                        ans = str(options.index(name) + 1)
                    elif label == 'Choose a class:':
                        ans = str(options.index(cls) + 1)
                    elif label.startswith('Choose class tenet') and tenet in options:
                        ans = str(options.index(tenet) + 1)
                    elif label.startswith('Spend the level') and ability:
                        ans = str(options.index(tenet + ': ' + ability) + 1)
                    elif label.startswith('Trait '):
                        ans = str(next((i + 1 for i, v in enumerate(options) if v.startswith(traits[0] + ' —')))) if traits else 'done'
                        if traits:
                            traits.pop(0)
                    elif label.startswith('Berserk empowered attribute 2'):
                        ans = '2'
                    elif label.startswith('Effect category') and 'finish' not in options and ('damage' in options):
                        kind = ['damage', 'cloak', 'conjuration_illusion', 'blessing', 'curse', 'displacement'][spells % 6]
                        ans = str(options.index(kind if kind in options else 'damage') + 1)
                    elif label.startswith('Primary aspect') and 'fire' in options:
                        ans = str(options.index('fire') + 1)
                    elif label.startswith('Cosmetic descriptors'):
                        ans = '2'
                    elif label == 'appearance:':
                        ans = str(2 + spells % 4)
                    elif label == 'form:':
                        ans = str(2 + spells // 4 % 4)
                    elif label == 'Confirm psalm:':
                        spells += 1
                    elif label.startswith('Written psalms') and (not writing):
                        ans = '2'
                        writing = True
                elif last == 'Character name: ':
                    ans = 'Test'
                elif last == 'Companion name: ':
                    ans = 'Scout'
                elif last.startswith('Extra '):
                    ans = '0'
                elif last.startswith('Choose a skill ID'):
                    ans = 'aim'
                elif last.startswith('Varied Experience skill'):
                    ans = ['academia', 'acrobatics', 'aim'][int(last.split()[-1][0]) - 1]
                elif last.startswith('Remaining '):
                    for ranks, school in re.findall('Reserved (\\d+) ranks in (thaumetic_study[.]\\w+)', tail):
                        skill_ranks[school] = int(ranks)
                    remaining = int(last.split()[1].strip(';'))
                    priority = ['thaumetic_study.elemental', 'thaumetic_study.nature']
                    skill = next((s for s in priority + list(skill_attr) if s not in skill_ranks and attrs[race][skill_attr[s]] > 0))
                    rank = min(remaining, attrs[race][skill_attr[skill]])
                    skill_ranks[skill] = rank
                    ans = skill
                elif last.startswith('Ranks to add'):
                    ans = str(rank)
                elif last.startswith('Equipment item ID'):
                    ans = next(purchases)
                elif 'Quantity' in last or 'potions' in last:
                    ans = '1'
                elif 'Convert how many' in last:
                    ans = '0'
                else:
                    continue
                steps += 1
                if steps > 180:
                    raise RuntimeError('repeated prompts')
                p.stdin.write((ans + '\n').encode())
                tail = ''
            if p.wait() != 0:
                raise RuntimeError('creation failed')
            output.seek(0)
            text = output.read()
            data = json.loads(text)
            assert data['schema_version'] == 54 and data['identity']['race'] == race and (data['identity']['class'] == cls)
            assert not re.search(b'\\bGM\\b|gm_adjudicat|legacy_unspecified', text)
            if gear:
                inventory = {item['id']: item for item in data['inventory']}
                assert {'scroll', 'sword'} <= inventory.keys()
                assert not {'enchanted_scroll', 'mundane_source', 'potion'}.intersection(inventory)
                assert len(inventory['scroll']['written_psalms']) == 1
            if ability:
                assert data['class_features']['purchased_abilities'][0]['name'] == ability
            reload = subprocess.run([binary, '--validate'], input=text, capture_output=True)
            if reload.returncode or reload.stdout != text:
                raise RuntimeError('reload: ' + reload.stderr.decode())
            if gear:
                for key, value in (('schema_version', 51), ('unrecognized', True), ('resources', 10000)):
                    modified = dict(data)
                    modified[key] = value
                    result = subprocess.run([binary, '--validate'], input=json.dumps(modified).encode(), capture_output=True)
                    assert result.returncode != 0 and (not result.stdout)
            return data
        except Exception:
            print('FAIL', race, cls, tenet, ability, tail[-600:], file=sys.stderr)
            raise
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    modes = parser.add_mutually_exclusive_group()
    for mode in ('all-races', 'all-tier-one', 'gear'):
        modes.add_argument('--' + mode, action='store_true')
    args = parser.parse_args()
    if args.all_tier_one:
        jobs = [('human', c['id'], t['id'], a) for c in catalog for t in c['tenets'] for a in t['tier1']]
    elif args.gear:
        jobs = [('human', 'warrior', '', '', True)]
    else:
        jobs = [(r, c) for r in all_races for c in classes if allowed(r, c)]
    for job in jobs:
        run_pair(*job)
    print(len(jobs), 'routes passed with validated reload')
