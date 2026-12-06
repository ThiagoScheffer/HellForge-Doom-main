"""Export the packaged engine's F4 layout and append advanced balance overrides."""
from pathlib import Path
import argparse
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--engine', type=Path, default=ROOT / 'build/Release/doom.exe')
parser.add_argument('--output', type=Path, default=ROOT / 'launcher/settings-schema.xml')
arguments = parser.parse_args()
engine = arguments.engine.resolve()
output = arguments.output.resolve()

with tempfile.TemporaryDirectory(prefix='settings-', dir=output.parent) as directory:
    export = Path(directory) / 'native.xml'
    try:
        subprocess.run([str(engine), '-export-launcher-settings', str(export), '-solidmaps'],
                       check=True, timeout=30)
        catalogue = ET.parse(export)
    except (OSError, ET.ParseError, subprocess.SubprocessError) as error:
        parser.exit(1, f'Could not export settings from {engine}. Rebuild the engine before packaging. {error}\n')
    settings = catalogue.getroot()
    if settings.tag != 'settings' or settings.get('layout') != 'F4' or not settings.findall('option'):
        parser.exit(1, f'{engine} did not export an F4 settings catalogue.\n')

    # These advanced overrides are already supported in graphics.cfg.
    keys = {option.get('key') for option in settings}
    weakpoints = (ROOT / 'duct-tape-doom-main/linuxdoom-1.10/p_weakpoints.cpp').read_text(encoding='utf-8')
    for suffix, low, high in re.findall(r'WP_KEY\(\w+,"([a-z_0-9]+)",(-?\d+),(-?\d+)\)', weakpoints):
        key = 'wp_' + suffix
        if key not in keys:
            ET.SubElement(settings, 'option', key=key, title=suffix.replace('_', ' ').title(),
                          category='Advanced / tuning', page='Weak points', kind='slider',
                          min=low, max=high, step='1')
            keys.add(key)
    ET.indent(settings)

# Stage beside the destination so the XML inherits the destination directory's
# Windows permissions rather than those of the private export directory.
staged = tempfile.NamedTemporaryFile(dir=output.parent, delete=False)
stage = Path(staged.name)
try:
    with staged:
        catalogue.write(staged, encoding='utf-8', xml_declaration=True)
    stage.replace(output)
finally:
    stage.unlink(missing_ok=True)

print(f'Generated {len(keys)} settings from the packaged engine and balance registry')
