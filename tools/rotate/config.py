"""Generate a first-run profile without duplicate TOML keys or edits to player preferences."""
import sys
import tomllib
from pathlib import Path

overrides = {
    'gpu': '"vulkan"',
    'gpu_native': 'true',
    'gpu_native_bc_textures': 'false',
    'vulkan_require_fill_mode_non_solid': 'false',
    'gpu_native_msaa': '1',
    'outrun_aspect': '0',
    'outrun_render_percent': '50',
    'outrun_big_little': 'false',
    'gpu_native_trust_static': '8',
    'outrun_reflection_update': '1',
    'outrun_reflection_every': '2',
}
base = Path(sys.argv[1]).read_text().splitlines()
lines = [line for line in base if line.partition('=')[0].strip() not in overrides]
text = '\n'.join(lines + [f'{key} = {value}' for key, value in overrides.items()])
tomllib.loads(text)
print(text)
