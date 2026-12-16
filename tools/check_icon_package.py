"""Check unpacked icon assets before packaging, without loading any resource binaries."""
import argparse
import json
from pathlib import Path, PureWindowsPath


def check_icons(root):
    if not root.is_dir():
        raise ValueError(f"Missing icon directory: {root}")
    folders = [d for d in root.iterdir() if d.is_dir()]
    if not folders:
        raise ValueError(f"No theme folders in {root}")
    errors = set()
    for folder in folders:
        ini = folder / 'theme.ini'
        if not ini.exists():
            meta = folder / 'theme.json'
            try:
                if not isinstance(json.loads(meta.read_text(encoding='utf-8-sig')), dict):
                    raise ValueError('Expected an object')
            except (ValueError, OSError) as exc:
                errors.add(f'{meta}: {exc}')
            continue
        raw = ini.read_bytes()
        enc = 'utf-16' if raw.startswith((b'\xff\xfe', b'\xfe\xff')) else 'utf-8-sig'
        active = found = False
        for line in raw.decode(enc).splitlines():
            line = line.strip()
            if not line or line.startswith((';', '#')):
                continue
            if line.startswith('['):
                active = line.lower() == '[redirections]'
            elif active:
                target, _, value = line.partition('=')
                rel = PureWindowsPath(value.strip())
                if not target.strip() or not rel.parts or rel.anchor or '..' in rel.parts or ':' in value:
                    errors.add(f'{ini}: malformed mapping {line}')
                    continue
                found = True
                module = folder.joinpath(*rel.parts)
                if not module.is_file() or not module.resolve().is_relative_to(folder.resolve()):
                    errors.add(f'{folder.name}: missing or external resource {rel}')
        if not found:
            errors.add(f'{ini}: no redirections')
    if errors:
        raise ValueError('\n'.join(sorted(errors)))
    return len(folders)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    try:
        print(f'{check_icons(parser.parse_args().root)} theme folders checked')
    except ValueError as exc:
        parser.error(str(exc))
