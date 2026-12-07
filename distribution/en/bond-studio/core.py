"""Periodic bond extraction and RG2 parameter generation. Cell vectors are rows."""
from __future__ import annotations
import hashlib
import io
import itertools
import json
import math
import re
import warnings
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path

import numpy as np
import spglib
from ase import Atoms
from ase.data import atomic_numbers, chemical_symbols
from ase.geometry import cellpar_to_cell
from ase.io import read
from ase.neighborlist import neighbor_list
from ase.spacegroup.spacegroup import parse_sitesym

ROOT = Path(__file__).resolve().parent
RADII = json.loads((ROOT / 'rg2_radii.json').read_text())['radii']
MAX_ATOMS = 2000
MAX_LINK = 12


def number(x, name, low, high):
    try:
        x = float(x)
    except (TypeError, ValueError):
        raise ValueError(f'{name} must be numeric.')
    if not math.isfinite(x) or not low <= x <= high:
        raise ValueError(f'{name} must be between {low:g}–{high:g} .')
    return x


def parse_res(text):
    """SHELX/RG2 fractional sites, with SYMM and LATT expansion; ordered sites only."""
    cell = None
    symbols, sites, symops = [], [], ['x,y,z']
    latt = -1
    for line in text.splitlines():
        line = line.split('!')[0].strip()
        t = line.split()
        if not t:
            continue
        key = t[0].upper()
        if key == 'CELL':
            cell = cellpar_to_cell([float(v) for v in t[2:8]])
        elif key == 'LATT':
            latt = int(t[1])
        elif key == 'SYMM':
            symops.append(line[len(t[0]):].strip())
        elif key == 'SFAC':
            symbols = t[1:]
            if any(v not in atomic_numbers for v in symbols):
                raise ValueError('RES  SFAC must be a list of element symbols.')
        elif key == 'END':
            break
        elif symbols and len(t) >= 6 and re.fullmatch(r'\d+', t[1]):
            if key in {'ZERR', 'UNIT', 'FVAR', 'HKLF', 'WGHT', 'BOND', 'FMAP', 'PLAN', 'L.S.', 'ACTA'}:
                continue
            try:
                k = int(t[1]) - 1
                p = [float(re.sub(r'\(\d+\)$', '', v)) for v in t[2:5]]
                occ = float(t[5])
            except ValueError:
                continue
            if not 0 <= k < len(symbols):
                raise ValueError('RES Atom SFAC index is out of range.')
            if not (abs(occ - 1) < 1e-6 or abs(occ - 11) < 1e-6):
                raise ValueError('Resolve partial occupancy or free variables in the RES file before import.')
            sites.append((symbols[k], np.array(p)))
    if cell is None or not sites:
        raise ValueError('No valid CELL, SFAC or site coordinates were found in the RES file.')
    centers = {1: [(0, 0, 0)], 2: [(0, 0, 0), (.5, .5, .5)],
               3: [(0, 0, 0), (2/3, 1/3, 1/3), (1/3, 2/3, 2/3)],
               4: [(0, 0, 0), (0, .5, .5), (.5, 0, .5), (.5, .5, 0)],
               5: [(0, 0, 0), (0, .5, .5)], 6: [(0, 0, 0), (.5, 0, .5)],
               7: [(0, 0, 0), (.5, .5, 0)]}
    if abs(latt) not in centers:
        raise ValueError('RES LATT  index must be ±1…±7. ')
    rots, trans = parse_sitesym(symops)
    out_symbols, out_pos = [], []
    for sym, p in sites:
        for rot, tr in zip(rots, trans):
            for sign in ([1, -1] if latt > 0 else [1]):
                for center in centers[abs(latt)]:
                    new = np.mod(sign * (rot @ p + tr) + center, 1)
                    duplicate = any(s == sym and np.linalg.norm((new-q-np.rint(new-q)) @ cell) < 1e-5
                                    for s, q in zip(out_symbols, out_pos))
                    if not duplicate:
                        out_symbols.append(sym)
                        out_pos.append(new)
                    if len(out_symbols) > MAX_ATOMS:
                        raise ValueError(f' expands to more than {MAX_ATOMS}  atoms.')
    return Atoms(out_symbols, cell=cell, scaled_positions=out_pos, pbc=True)


def import_structure(name, text):
    if len(text) > 12_000_000:
        raise ValueError('Each input file must be 12 MB or smaller.')
    ext = Path(name).suffix.lower()
    with warnings.catch_warnings(record=True) as caught:
        warnings.simplefilter('always')
        if ext == '.res':
            atoms = parse_res(text)
        elif ext == '.cif' or text.lstrip().lower().startswith('data_'):
            # ASE expands asymmetric CIF sites using the CIF space-group operations.
            frames = read(io.BytesIO(text.encode('utf-8')), format='cif', index=':', store_tags=True)
            if len(frames) != 1:
                raise ValueError('CIF  contains multiple blocks. Import each block as a separate file.')
            atoms = frames[0]
            for occ in atoms.info.get('occupancy', {}).values():
                if len(occ) != 1 or abs(sum(occ.values()) - 1) > 1e-6:
                    raise ValueError('CIF  contains mixed or partial occupancies. Prepare an ordered structure first.')
        elif ext in {'.vasp', '.poscar', ''} or Path(name).name.upper() in {'POSCAR', 'CONTCAR'}:
            atoms = read(io.StringIO(text), format='vasp')
        else:
            raise ValueError('Supported formats include CIF, POSCAR / CONTCAR,.vasp  and .res  files.')
    structure = {'symbols': atoms.get_chemical_symbols(), 'cell': atoms.cell.array.tolist(),
                 'frac': atoms.get_scaled_positions(wrap=True).tolist(),
                 'sha256': hashlib.sha256(text.encode('utf-8')).hexdigest()}
    checked_atoms(structure)
    return {'structure': structure, 'warnings': list(dict.fromkeys(str(w.message) for w in caught))}


def checked_atoms(structure):
    syms = structure['symbols']
    cell, frac = np.asarray(structure['cell'], float), np.asarray(structure['frac'], float)
    if not 1 <= len(syms) <= MAX_ATOMS:
        raise ValueError(f'The structure must contain 1 to{MAX_ATOMS}  atoms.')
    if cell.shape != (3, 3) or frac.shape != (len(syms), 3):
        raise ValueError('Cell or coordinate arrays have the wrong size.')
    if not np.isfinite(cell).all() or not np.isfinite(frac).all() or abs(np.linalg.det(cell)) < 1e-5:
        raise ValueError('The lattice must have three independent vectors and the coordinates must be finite.')
    if np.linalg.svd(cell, compute_uv=False)[-1] < .15:
        raise ValueError('The cell is too thin or ill-conditioned. Convert it to a suitable cell.')
    if any(s not in atomic_numbers or not 1 <= atomic_numbers[s] <= 111 for s in syms):
        raise ValueError('RG2 Supported atomic numbers range from 1 to 111.')
    return Atoms(syms, cell=cell, scaled_positions=np.mod(frac, 1), pbc=True)


def stats(values):
    if not values:
        return {'n': 0, 'mean': None, 'min': None, 'max': None}
    return {'n': len(values), 'mean': float(np.mean(values)), 'min': float(min(values)), 'max': float(max(values))}


def analyze(structure, settings=None):
    return _analyze_cached(json.dumps([structure, settings or {}], sort_keys=True, allow_nan=False))


@lru_cache(maxsize=48)
def _analyze_cached(key):
    structure, settings = json.loads(key)
    atoms = checked_atoms(structure)
    symbols, n = atoms.get_chemical_symbols(), len(atoms)
    scale = number(settings.get('scale', 1.15), 'Bond multiplier', .4, 2.5)
    symprec = number(settings.get('symprec', .01), 'Symmetry tolerance', 1e-6, .5)
    elements = sorted(set(symbols), key=lambda s: atomic_numbers[s])
    radii = {s: number(settings.get('radii', {}).get(s, RADII[atomic_numbers[s]]), f'{s} Radius', .05, 4)
             for s in elements}
    cutoffs = {}
    pairs = []
    for a, b in itertools.combinations_with_replacement(elements, 2):
        pair_key = '-'.join(sorted([a, b]))
        default = scale * (radii[a] + radii[b])
        cutoff = number(settings.get('cutoffs', {}).get(pair_key, default), f'{a}–{b} Cutoff', 0, 12)
        cutoffs[(a, b)] = cutoff
        pairs.append({'key': pair_key, 'a': a, 'b': b, 'default': default, 'cutoff': cutoff})
    # ASE enumerates ALL images inside each pair cutoff, including same-site images.
    # This is independent of the display supercell and valid for skew cells.
    i, j, shifts, ds, vectors = neighbor_list('ijSdD', atoms, cutoffs, self_interaction=False)
    if len(i) > 250_000:
        raise ValueError('Too many neighbors. Reduce the bond cutoff.')
    if np.any(ds < 1e-4):
        raise ValueError('Sites overlap. Check coordinates and CIF occupancies.')
    order = np.lexsort((shifts[:, 2], shifts[:, 1], shifts[:, 0], j, i)) if len(i) else []
    neighbors = [[] for _ in range(n)]
    edges = []
    for k in order:
        u, v, shift = int(i[k]), int(j[k]), [int(x) for x in shifts[k]]
        neighbors[u].append({'j': v, 'shift': shift, 'd': float(ds[k]), 'vec': vectors[k].tolist()})
        forward = (u, v, *shift)
        reverse = (v, u, *[-x for x in shift])
        if forward < reverse:
            edges.append({'i': u, 'j': v, 'shift': shift, 'd': float(ds[k])})
    notices = []
    dataset = spglib.get_symmetry_dataset((atoms.cell.array, atoms.get_scaled_positions(), atoms.numbers), symprec=symprec)
    if dataset is None:
        equivalence = np.arange(n)
        sg = {'number': None, 'symbol': 'Unidentified'}
        notices.append('Symmetry identification failed. Sites are provisionally distinct. Adjust the tolerance and retry.')
    else:
        equivalence = dataset.equivalent_atoms
        sg = {'number': int(dataset.number), 'symbol': dataset.international}
    representatives = sorted(set(int(v) for v in equivalence))
    site_labels, counts = {}, Counter()
    for r in representatives:
        counts[symbols[r]] += 1
        site_labels[r] = f'{symbols[r]}{counts[symbols[r]]}'
    atom_info = []
    for u in range(n):
        ns = neighbors[u]
        angles = []
        for na, nb in itertools.combinations(ns, 2):
            cosine = np.dot(na['vec'], nb['vec']) / (na['d'] * nb['d'])
            angles.append(float(np.degrees(np.arccos(np.clip(cosine, -1, 1)))))
        atom_info.append({'i': u, 'element': symbols[u], 'site': site_labels[int(equivalence[u])],
                          'cn': len(ns), 'angles': angles, 'angle': stats(angles),
                          'neighbors': ns, 'composition': dict(Counter(symbols[v['j']] for v in ns))})
    max_cn = max(a['cn'] for a in atom_info)
    if max_cn > MAX_LINK:
        notices.append(f'Maximum coordination {max_cn}  exceeds MAXLINK=12. Reduce the cutoff or change the engine before export.')
    if any(a['cn'] == 0 for a in atom_info):
        notices.append(' contains isolated atoms. Check the cutoff.')
    for site in set(a['site'] for a in atom_info):
        if len({a['cn'] for a in atom_info if a['site'] == site}) > 1:
            notices.append(f'{site}  has symmetry-equivalent sites with different coordination. Check cutoffs near a bond length and adjust symmetry tolerance.')
    return {'symbols': symbols, 'cell': atoms.cell.array.tolist(), 'frac': atoms.get_scaled_positions().tolist(),
            'positions': atoms.positions.tolist(), 'radii': radii, 'pairs': pairs, 'edges': edges,
            'atoms': atom_info, 'spacegroup': sg, 'site_count': len(representatives),
            'formula': atoms.get_chemical_formula(), 'warnings': notices,
            'cellpar': atoms.cell.cellpar().tolist()}


def classify(source, analysis, mode):
    mapping = source.get('mappings', {}).get(mode, {})
    labels, groups = [], {}
    for a in analysis['atoms']:
        group = a['element'] if mode == 'element' else (f"{a['element']}{a['cn']}" if mode == 'coordination' else a['site'])
        default = f"{source['id']}_{group}" if mode == 'site' else group
        label = mapping.get(group, default).strip()
        if not re.fullmatch(r'[A-Za-z][A-Za-z0-9_]{0,39}', label):
            raise ValueError('Type labels must start with a letter and use up to 40 ASCII letters, digits or underscores.')
        labels.append(label)
        groups.setdefault(group, {'group': group, 'label': label, 'element': a['element'], 'atoms': [], 'cn': set()})
        groups[group]['atoms'].append(a['i'])
        groups[group]['cn'].add(a['cn'])
    return labels, [dict(v, cn=sorted(v['cn'])) for v in groups.values()]


def union_project(project):
    mode = project.get('mode', 'coordination')
    if mode not in {'element', 'coordination', 'site'}:
        raise ValueError('Unknown classification mode.')
    sources = [s for s in project.get('sources', []) if s.get('included', True)]
    rule_map, classes, pair_values, source_results = {}, {}, defaultdict(list), []
    notices, errors = [], []
    seen_ids = set()
    for source in sources:
        sid = source['id']
        if sid in seen_ids or not re.fullmatch(r'S\d+', sid):
            raise ValueError('Reference IDs are invalid or duplicated.')
        seen_ids.add(sid)
        a = analyze(source['structure'], source.get('settings', {}))
        labels, groups = classify(source, a, mode)
        source_results.append({'id': sid, 'groups': groups, 'labels': labels})
        notices.extend(f"{source['name']}: {x}" for x in a['warnings'])
        for atom, label in zip(a['atoms'], labels):
            element = atom['element']
            if label in classes and classes[label]['element'] != element:
                raise ValueError(f'Labels {label}  is assigned to different elements and cannot be merged.')
            item = classes.setdefault(label, {'label': label, 'element': element, 'count': 0, 'angles': [], 'cn': set(), 'sources': set()})
            item['count'] += 1
            item['angles'].extend(atom['angles'])
            item['cn'].add(atom['cn'])
            item['sources'].add(sid)
            near = tuple(sorted(labels[k['j']] for k in atom['neighbors']))
            key = (label, near)
            row = rule_map.setdefault(key, {'center': label, 'neighbors': list(near), 'count': 0, 'sources': set()})
            row['count'] += 1
            row['sources'].add(sid)
        for edge in a['edges']:
            pair_values[tuple(sorted([labels[edge['i']], labels[edge['j']]]))].append(edge['d'])
    # Optional explicit extra environments. Their names must refer to imported classes.
    for line in project.get('extraRules', '').splitlines():
        line = line.split('#')[0].strip()
        if not line:
            continue
        if ':' not in line:
            raise ValueError('Use a rule in the form C3: C3 C4 C4, , one rule per line.')
        center, rest = line.split(':', 1)
        center, near = center.strip(), tuple(sorted(rest.split()))
        if center not in classes or any(v not in classes for v in near):
            raise ValueError(f'Undefined type in added rule: {line}')
        key = (center, near)
        row = rule_map.setdefault(key, {'center': center, 'neighbors': list(near), 'count': 0, 'sources': set()})
        row['sources'].add('Manual')
    rules = [dict(v, sources=sorted(v['sources'])) for _, v in sorted(rule_map.items())]
    # Preserve multiplicity within an environment; union only removes identical full rows.
    for row in rules:
        if len(row['neighbors']) == 0 or len(row['neighbors']) > MAX_LINK:
            errors.append(f"{row['center']}  has a {len(row['neighbors'])} -coordinate rule. Export supports coordination 1 to 12.")
        for near in row['neighbors']:
            if not any(r['center'] == near and row['center'] in r['neighbors'] for r in rules):
                errors.append(f"Missing reciprocal bond permission: {near}  needs a rule containing {row['center']}. ")
            pair_values.setdefault(tuple(sorted([row['center'], near])), [])
    physical = sorted(set(v['element'] for v in classes.values()), key=lambda s: atomic_numbers[s])
    ids, used = {}, {atomic_numbers[e] for e in physical}
    spare = [i for i in range(111, 0, -1) if i not in used]
    type_rows = []
    for element in physical:
        group = sorted(k for k, v in classes.items() if v['element'] == element)
        for index, label in enumerate(group):
            # Reserve each real element ID. Extra site types get currently unused IDs.
            split = len(group) > 1
            if split and not spare:
                errors.append('Too many types for the 111 available IDs. Merge some types.')
                eid = 0
            else:
                eid = spare.pop(0) if split else atomic_numbers[element]
            ids[label] = eid
            v = classes[label]
            measured = stats(v['angles'])
            angle = project.get('targets', {}).get(label, {}).get('angle', measured['mean'] if measured['n'] else -1)
            angle = number(angle, f'{label} Target angle', -180, 180)
            if abs(angle) < 1e-8:
                errors.append(f'{label}  target angle cannot be zero.')
            ranges = project.get('targets', {}).get(label, {}).get('range', '1-3')
            if not re.fullmatch(r'\d+(?:-\d+)?', str(ranges)):
                errors.append(f'{label} Specify an integer or range such as 1-3 for the inequivalent site count.')
            else:
                nums = [int(x) for x in str(ranges).split('-')]
                if not 1 <= nums[0] <= nums[-1] <= 200:
                    errors.append(f'{label} Inequivalent site counts must satisfy 1 ≤ minimum ≤ maximum ≤ 200.')
            if measured['n'] and measured['max'] - measured['min'] > 15:
                notices.append(f'{label}  has a reference angle span of {measured["max"]-measured["min"]:.1f}°; RG2 . Each type has one target angle. Split the type for finer control.')
            if len(v['cn']) > 1:
                notices.append(f'{label}  includes multiple coordinations (' + '/'.join(map(str, sorted(v['cn']))) + '), . They share one target angle. Split by site or coordination if needed.')
            type_rows.append({'label': label, 'element': element, 'eid': eid, 'cn': sorted(v['cn']),
                              'count': v['count'], 'sources': sorted(v['sources']), 'angleStats': measured,
                              'angle': angle, 'range': str(ranges)})
    pairs = []
    for (a, b), values in sorted(pair_values.items()):
        measured = stats(values)
        default = measured['mean'] or (RADII[atomic_numbers[classes[a]['element']]] + RADII[atomic_numbers[classes[b]['element']]])
        key = a + '|' + b
        target = number(project.get('pairTargets', {}).get(key, default), f'{a}–{b} Target length', .05, 12)
        pairs.append({'key': key, 'a': a, 'b': b, 'stats': measured, 'target': target})
        if not values:
            if key in project.get('pairTargets', {}):
                notices.append(f'{a}–{b}  is a manual rule with no reference length. Its target is {target:g} Å. ')
            else:
                notices.append(f'{a}–{b}  is a manual rule with no reference length. Adjust the target initialized from the sum of radii.')
    carbon3 = [t['label'] for t in type_rows if t['element'] == 'C' and t['cn'] == [3]]
    carbon4 = [t['label'] for t in type_rows if t['element'] == 'C' and t['cn'] == [4]]
    if carbon3 and carbon4 and not any(tuple(sorted((a, b))) in pair_values for a in carbon3 for b in carbon4):
        notices.append('Both three- and four-coordinate carbon are present, with no rule connecting them. Import a mixed reference or add reciprocal rules for cross-type bonds.')
    if not sources:
        errors.append('Add at least one reference structure.')
    result = {'types': type_rows, 'pairs': pairs, 'rules': rules, 'sources': source_results,
              'warnings': list(dict.fromkeys(notices)), 'errors': list(dict.fromkeys(errors))}
    if not errors:
        fragment, full = export_ini(project, result)
        result.update(fragment=fragment, ini=full)
    else:
        result.update(fragment='', ini='')
    return result


def export_ini(project, result):
    types, pairs, rules = result['types'], result['pairs'], result['rules']
    ids = {t['label']: t['eid'] for t in types}
    lines = ['# Generated by RG2 Bond Studio 1.0', '# Target: RG2 v2.0.1 numeric ADDBONDLIST / MAPELE syntax',
             '# Bond lists are a union of complete environments, not a sum of neighbors.', '# Type IDs:']
    for t in types:
        lines.append(f"# {t['eid']} = {t['label']} -> {t['element']}")
    maps = defaultdict(list)
    for t in types:
        maps[atomic_numbers[t['element']]].append(t['eid'])
    for real, virtual in sorted(maps.items()):
        if len(virtual) > 1 or virtual != [real]:
            lines.append('MAPELE ' + str(real) + ' ' + ' '.join(map(str, virtual)))
    lines.extend(['', 'AELE= ' + ' '.join(str(t['eid']) for t in types),
                  'AELENUM= ' + ' '.join(t['range'] for t in types), ''])
    for r in rules:
        lines.append(f"# {r['center']}: {' '.join(r['neighbors'])}")
        lines.append('ADDBONDLIST ' + ' '.join(str(ids[k]) for k in [r['center']] + r['neighbors']))
    lines.append('')
    for t in types:
        lines.append(f"BONDANG[{t['eid']}]={t['angle']:.6f}")
    for p in pairs:
        lines.append(f"BONDLEN[{ids[p['a']]}][{ids[p['b']]}]={p['target']:.8f}")
    # If an element has virtual classes, supply real-element union rules as well.
    # RG2 maps types BEFORE checknew; AN_cmp then rebuilds bonds on physical IDs.
    mapped_elements = {e for e, vs in maps.items() if len(vs) > 1 or vs != [e]}
    if mapped_elements:
        by_label = {t['label']: t for t in types}
        lines.extend(['', '# Physical-element rule union for RG2 post-mapping comparison.'])
        physical_rules = set()
        for r in rules:
            center = atomic_numbers[by_label[r['center']]['element']]
            ns = tuple(sorted(atomic_numbers[by_label[v]['element']] for v in r['neighbors']))
            physical_rules.add((center, ns))
        # Avoid mixing these into a search type: all split elements use virtual-only IDs.
        for center, ns in sorted(physical_rules):
            lines.append('ADDBONDLIST ' + ' '.join(map(str, (center, *ns))))
        real_pairs = defaultdict(list)
        for p in pairs:
            a, b = sorted([atomic_numbers[by_label[p['a']]['element']], atomic_numbers[by_label[p['b']]['element']]])
            real_pairs[(a, b)].append((p['target'], max(1, p['stats']['n'])))
        for (a, b), values in sorted(real_pairs.items()):
            if a in mapped_elements or b in mapped_elements:
                value = sum(v*n for v, n in values) / sum(n for _, n in values)
                lines.append(f'BONDLEN[{a}][{b}]={value:.8f}')
    fragment = '\n'.join(lines) + '\n'
    settings = project.get('search', {})
    dimension = int(settings.get('dimension', 3))
    if dimension not in (2, 3):
        raise ValueError('Search dimension must be 2 or 3.')
    gid = str(settings.get('gid', '1-230' if dimension == 3 else '1-80')).strip()
    if not re.fullmatch(r'\d+(?:-\d+)?(?:\s+\d+(?:-\d+)?)*', gid):
        raise ValueError('Enter group numbers or ranges such as 1-230 or 75 143-194.')
    for block in gid.split():
        ns = list(map(int, block.split('-')))
        if not 1 <= ns[0] <= ns[-1] <= (230 if dimension == 3 else 80):
            raise ValueError('Group numbers do not match the search dimension.')
    lc = str(settings.get('lcpara', '6-16 6-16 6-16 60-120 60-120 60-120')).strip()
    if len(lc.split()) != 6 or any(not re.fullmatch(r'\d+(?:\.\d+)?(?:-\d+(?:\.\d+)?)?', x) for x in lc.split()):
        raise ValueError('LCPARA  requires six values or ranges, e.g. 6-16 6-16 6-16 60-120 60-120 60-120.')
    for index, token in enumerate(lc.split()):
        ns = list(map(float, token.split('-')))
        zero_layer = dimension == 2 and index == 2 and ns[0] == 0
        if not ((zero_layer or ns[0] > 0) and ns[0] <= ns[-1]) or (index >= 3 and ns[-1] >= 180):
            raise ValueError('Lengths must be positive, angles between 0 and 180 degrees, and range endpoints in ascending order.')
    if dimension == 2 and lc.split()[3:5] != ['90', '90']:
        raise ValueError('For a 2D search set alpha and beta to 90 degrees. In RG2, c specifies layer thickness.')
    runlimit = int(number(settings.get('runlimit', 10000), 'Attempt budget', 1, 1000000000))
    common = ['# Search settings: editable in the studio; not inferred uniquely from references.',
              'RANDMOD=0', f'DIMENSION={dimension}', 'GID=' + gid, 'LCPARA=' + lc,
              'RUNLIMITMOD=0', 'RUNLIMIT=' + str(runlimit), 'OUTPUTRES=0', 'OUTPUTCIF=1', 'OUTPUTVASP=1',
              'OUTDIR=out', 'LIBDIR=slib', 'REPEATCHECK=3',
              '# RG2 search cutoff; independent of the reference-extraction cutoff.', 'BONDLENMAX=5.0',
              'BONDLENTOLER=0.15', 'BONDLENERRMAX=0.30', 'BONDANGTOLER=0.15', 'BONDANGERRMAX=0.30']
    if dimension == 2:
        common.append('VACUSIZE=15')
    return fragment, '\n'.join(common) + '\n\n' + fragment
