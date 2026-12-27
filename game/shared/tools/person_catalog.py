"""Shared data for character generation and the editor. IDs are stable within each slot."""
import json
from pathlib import Path
from math import isfinite


def load_catalog(path):
    data = json.loads(path.read_text(encoding='utf8'))
    options = data['options']
    for slot,table in [('face','profiles'), ('expression','expressions'), ('brows','browShapes'), ('gait','gaits')]:
        if set(options[slot]) != set(data[table]):
            raise ValueError(f'{slot}: inconsistent {table} IDs')
    if set(options['action']) != {'default', *data['gestures']}:
        raise ValueError('Incomplete gesture catalog')
    for key,spec in data['gestures'].items():
        if not isfinite(spec['seconds']) or spec['seconds']<=0 or (not spec.get('tracks') and
            key not in {'wave','nod','bow','stretch','cheer','lookAround'}):
            raise ValueError(f'Invalid gesture {key}')
    for panel in data['panels']:
        for widget,label,*field in panel['fields']:
            if widget in ('title','sets','note'):
                continue
            if widget not in ('choice','color','slider','segments','extras') or not field or field[0] not in (
                data['ranges'] if widget=='slider' else options):
                raise ValueError(f'Invalid field {label}')
    for slot,parts in data['parts'].items():
        for name,part in parts.items():
            if name not in options[slot] or (slot!='extras' and part.get('base') not in set(options[slot])-parts.keys()):
                raise ValueError(f'Invalid part {slot}/{name}')
            for piece in part['pieces']:
                if (piece['shape'] not in ('box','puff') or len(piece['position'])!=3 or len(piece['size'])!=3 or
                    any(not isfinite(n) or n<=0 for n in piece['size']) or not all(map(isfinite,piece['position']))):
                    raise ValueError(f'Invalid geometry {slot}/{name}')
    return data


catalog = load_catalog(Path(__file__).resolve().parents[1]/'data/people.json')
