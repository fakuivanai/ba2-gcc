#!/usr/bin/env python3
"""Attach the existing BA tools and JN51xx C library to a compiler prefix.

The legacy C++ libraries and GCC runtime are deliberately not attached.
Build the GCC runtime for JN51xx with the new compiler.
"""
from pathlib import Path
import argparse
import shlex
import shutil
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('vendor', type=Path)
parser.add_argument('installation', type=Path)
args = parser.parse_args()
vendor, installation = args.vendor.resolve(), args.installation.resolve()
if vendor == installation:
    raise SystemExit('Vendor and modern installations must be separate')

def link(source, destination):
    source = source.resolve()
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.exists() and destination.resolve() == source:
        return
    if destination.exists() or destination.is_symlink():
        raise SystemExit(f'Refusing to overwrite {destination}')
    destination.symlink_to(source)

for name in ['as', 'ld', 'ld.bfd', 'objcopy', 'objdump',
             'readelf', 'strip', 'size', 'strings', 'addr2line', 'c++filt', 'elfedit']:
    source = vendor / 'bin' / ('ba-elf-' + name)
    if source.exists():
        link(source, installation / 'bin' / source.name)
        link(source, installation / 'ba-elf/bin' / name)

# Vendor ar/nm/ranlib lack plugins. Their native BA operation is retained;
# GCC's --plugin requests use ELF-generic host tools with the matching plugin.
# The bridges name their interpreter by absolute path, like the host tools
# they select: build sandboxes need not provide /usr/bin/env.
shell = shutil.which('bash')
if not shell:
    raise SystemExit('bash is required for the ar/nm/ranlib bridges')
for name in ['ar', 'nm', 'ranlib']:
    host = shutil.which(name)
    if not host:
        raise SystemExit(f'A plugin-capable host GNU {name} is required')
    vendor_program = (vendor / 'bin' / ('ba-elf-' + name)).resolve()
    destination = installation / 'bin' / ('ba-elf-' + name)
    marker = '# BA2 vendor and plugin-aware host tool bridge\n'
    if destination.is_symlink():
        if destination.resolve() != vendor_program.resolve():
            raise SystemExit(f'Refusing to replace unrelated tool {destination}')
        destination.unlink()
    elif destination.exists() and marker not in destination.read_text():
        raise SystemExit(f'Refusing to replace unrelated tool {destination}')
    destination.write_text('#!' + str(Path(shell).resolve()) + '\n' + marker +
        'for argument in "$@"; do\n' +
        '    if [[ "$argument" == --plugin || "$argument" == --plugin=* ]]; then\n' +
        '        exec ' + shlex.quote(str(Path(host).resolve())) + ' "$@"\n' +
        '    fi\ndone\nexec ' + shlex.quote(str(vendor_program)) + ' "$@"\n')
    destination.chmod(0o755)
    target_destination = installation / 'ba-elf/bin' / name
    if target_destination.is_symlink() and target_destination.resolve() == vendor_program.resolve():
        target_destination.unlink()
    link(destination, target_destination)
headers = installation / 'ba-elf/include'
legacy_headers = vendor / 'ba-elf/include'
if headers.is_symlink() and headers.resolve() == legacy_headers.resolve():
    headers.unlink()
headers.mkdir(parents=True, exist_ok=True)
# The vendor installation mixes newlib C and libstdc++ headers in one folder.
# Retain newlib's .h files and its C-only subdirectories. The new GCC supplies C++.
for source in legacy_headers.iterdir():
    if ((source.is_file() and source.suffix == '.h' and source.name != 'cxxabi.h')
            or source.name in {'machine', 'sys', 'rpc'}):
        link(source, headers / source.name)
compiler = vendor / 'bin/ba-elf-gcc'
for name in ['libc.a', 'libg.a', 'libm.a', 'crt0.o']:
    source = Path(subprocess.check_output([str(compiler), '-march=ba2',
            '-mcpu=jn51xx', '-Os', '-print-file-name=' + name], text=True).strip()).resolve()
    if not source.is_file():
        raise SystemExit(f'Vendor compiler did not locate {name}')
    link(source, installation / 'ba-elf/lib' / name)
print('Attached vendor tools, headers and JN51xx C libraries')
