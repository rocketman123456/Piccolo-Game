"""Convert a Piccolo render graph snapshot to Graphviz DOT on stdout."""
import argparse
import json
from pathlib import Path


def quote(value):
    return json.dumps(value, ensure_ascii=False)


def cluster(prefix, title, graph, sync):
    print(f'  subgraph cluster_{prefix} {{')
    print(f'    label={quote(title)};')
    slots = {a['slot']: a['name'] for a in graph.get('attachments', [])}
    for node in graph['passes']:
        label = f"{node['index']}: {node['name']}"
        if 'colors' in node:
            outputs = node['colors'] + ([] if node['depth'] is None else [node['depth']])
            label += '\n' + ', '.join(slots[i] for i in outputs)
        print(f"    {prefix}_{node['index']} [label={quote(label)}];")
    for edge in graph['edges']:
        label = edge.get('resource') or f"{slots[edge['slot']]} ({edge['access']})"
        print(f"    {prefix}_{edge['from']} -> {prefix}_{edge['to']} [label={quote(label)}];")
    if sync:
        for dep in graph.get('dependencies', []):
            src = 'import' if dep['from'] == 'external' else dep['from']
            dst = 'export' if dep['to'] == 'external' else dep['to']
            tip = quote(json.dumps(dep))
            print(f'    {prefix}_{src} -> {prefix}_{dst} [style=dashed,color=gray,tooltip={tip}];')
    print('  }')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('snapshot', type=Path)
    parser.add_argument('--graph', help='Only display the named graph, e.g. display, camera or picking')
    parser.add_argument('--sync', action='store_true', help='Include dashed synchronization dependencies')
    args = parser.parse_args()
    data = json.loads(args.snapshot.read_text(encoding='utf-8'))
    if data['version'] != 1:
        parser.error('unsupported snapshot version')
    graphs = {**data['frames'], **data['renderGraphs']}
    if args.graph and args.graph not in graphs:
        parser.error('choose from ' + ', '.join(graphs))
    settings = data['settings']
    title = f"{settings['pipeline']} | FXAA: {settings['fxaa']}"
    print('digraph RenderGraph {')
    print(f'  rankdir=LR; labelloc=t; label={quote(title)}; node [shape=box,style=rounded];')
    for i, (name, graph) in enumerate(graphs.items()):
        if not args.graph or args.graph == name:
            cluster(f'g{i}', name, graph, args.sync)
    print('}')


if __name__ == '__main__':
    main()
