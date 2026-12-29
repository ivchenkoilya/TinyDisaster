"""Package a cooked Win64 Shipping build. Only files in the UAT archive and listed credits are shipped."""
import argparse
import hashlib
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED


def package(out):
    root = Path(__file__).resolve().parents[1]
    build = root / 'Saved/AfterDark/Windows'
    files = {}
    for file in build.rglob('*'):
        if not file.is_file():
            continue
        rel = file.relative_to(build)
        if rel.parts[0] not in ('Engine', 'TinyDisaster', 'TinyDisaster.exe', 'NOTICES.txt'):
            continue
        if any(part.lower() in ('saved', 'logs', 'intermediate', 'crashes') for part in rel.parts):
            continue
        if file.suffix.lower() not in ('.dll', '.exe', '.pak', '.utoc', '.ucas', '.bin', '.cur', '.ini', '.txt'):
            raise ValueError(f'Check before distributing {rel}')
        files[rel.as_posix()] = file
    for name in ('TinyDisaster.exe', 'TinyDisaster/Binaries/Win64/TinyDisaster-Win64-Shipping.exe',
                 'TinyDisaster/Content/Paks/TinyDisaster-Windows.ucas', 'Engine/Extras/Redist/en-us/vc_redist.x64.exe'):
        if name not in files:
            raise FileNotFoundError(name)
    files['START_HERE.txt'] = root / 'Docs/QuickStart.txt'
    for name in ('Docs/AfterDark.md', 'Docs/AfterDarkContracts.md', 'Docs/NightGear.md', 'Tools/MixNight.py', 'Docs/KitchenChaos.md', 'Docs/KitchenContracts.md', 'Docs/KitchenGear.md', 'Docs/KitchenResident.md', 'Tools/MixKitchen.py', 'Docs/Contracts.md', 'Docs/Gear.md', 'Docs/Hideout.md', 'Docs/Voice.md', 'Docs/Opus_License.txt', 'ASSET_LICENSES.md', 'Art/Gear/README.md', 'Tools/MixGear.py', 'Tools/MixHideout.py', 'Tools/MixHouse.py'):
        files[name] = root / name
    for file in (root / 'Art').glob('*/SOURCES.md'):
        files[file.relative_to(root).as_posix()] = file
    out.mkdir(parents=True, exist_ok=True)
    archive = out / 'TinyDisaster-0.9.0-AfterDark-Win64.zip'
    with ZipFile(archive, 'x', ZIP_DEFLATED, compresslevel=4) as z:
        for name, src in sorted(files.items()):
            z.write(src, name, ZIP_STORED if src.suffix in ('.ucas', '.pak') else ZIP_DEFLATED)
    with ZipFile(archive) as z:
        bad = z.testzip()
        if bad:
            raise IOError(bad)
    with archive.open('rb') as stream:
        digest = hashlib.file_digest(stream, 'sha256').hexdigest()
    archive.with_suffix('.sha256').write_text(f'{digest}  {archive.name}\n', encoding='ascii')
    print(archive, archive.stat().st_size, len(files), digest)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out', type=Path)
    package(parser.parse_args().out)
