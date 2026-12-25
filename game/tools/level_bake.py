"""Keep level-specific edits when rebaking shared day/night scenery."""


def merge_level(previous, generated):
    player = generated['character_name']
    objects = {o['name']:o for o in generated['objects']}
    if len(objects) != len(generated['objects']):
        raise ValueError('Duplicate generated instance')
    names = list(objects)
    managed = set(previous.get('generated_instances', names))
    if 'generated_instances' not in previous:
        # Legacy street meshes were grouped in four blocks on each side.
        managed.update(f'{side}Block{i}' for side in ('North','South') for i in range(4))
        managed.update(previous.get('prefab_instances', ()))
    for obj in previous.get('objects', ()):
        key = obj['name']
        if key == player:
            objects[key] = obj
        elif key not in managed:
            if key in objects:
                raise ValueError('Generated name conflicts with authored object: '+key)
            objects[key] = obj

    triggers = generated['triggers'].copy()
    # Hand-authored interactions can share a target with a generated one.
    prior = previous.get('generated_triggers', ())
    for trigger in previous.get('triggers', ()):
        if trigger not in prior and trigger not in triggers:
            triggers.append(trigger)
    result = {**previous, **generated, 'objects':list(objects.values()), 'triggers':triggers,
              'generated_instances':names, 'generated_triggers':generated['triggers']}
    result.pop('generated_hints', None)
    return result
