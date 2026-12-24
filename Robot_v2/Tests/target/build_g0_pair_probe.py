"""Build and check the normal image and the three test images with CMake.

Never flashes a board. Profiles (each one uses a preset from CMakePresets.json):
- normal (preset Debug): the normal firmware, no test code at all.
- g0 (preset G0): G0 pair probe (ROBOT_G0_PAIR_PROBE=1).
- fi (preset FaultInject): fault injection for T023/T024
  (ROBOT_G0_PAIR_PROBE=1 and ROBOT_FAULT_INJECT=1).
- lm (preset Measure): load measurement for T043 (ROBOT_LOAD_MEASURE=1).
Each image is checked so that test symbols never leak into an image without them.

The source files and compiler flags come only from CMake. This script has no own list.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
PRESETS = {'normal': 'Debug', 'g0': 'G0', 'fi': 'FaultInject', 'lm': 'Measure'}
ELF_NAMES = {'normal': 'Robot_v2_NORMAL.elf', 'g0': 'Robot_v2_G0_PAIR_PROBE.elf',
             'fi': 'Robot_v2_FAULT_INJECT.elf', 'lm': 'Robot_v2_LOAD_MEASURE.elf'}
# These files decide how the image is built, so their hashes go into the manifest.
BUILD_FILES = ['CMakeLists.txt', 'CMakePresets.json', 'cmake/gcc-arm-none-eabi.cmake',
               'cmake/stm32cubemx/CMakeLists.txt', 'STM32F407XX_FLASH.ld']


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def hashes(paths):
    result = {}
    for path in sorted(paths):
        result[str(path.relative_to(ROOT))] = sha(path)
    return result


def find_bundle_bin(pattern):
    """Return the bin directory of a tool that the STM32Cube VS Code extension installed."""
    bundles = Path(os.environ.get('LOCALAPPDATA', '')) / 'stm32cube/bundles'
    matches = sorted(bundles.glob(pattern + '/bin'))
    if not matches:
        raise SystemExit(f'Not found: {bundles / pattern}. '
                         'Install the STM32Cube extension for VS Code.')
    return matches[-1]


def compiled_sources(build_dir):
    """Return the source files that CMake really compiles into this image."""
    commands = json.loads((build_dir / 'compile_commands.json').read_text(encoding='utf-8'))
    sources = set()
    for command in commands:
        source = Path(command['file']).resolve()
        if not source.is_relative_to(ROOT):
            raise RuntimeError(f'Source file outside the project: {source}')
        sources.add(source)
    return sources


def check_symbols(profile, symbols):
    """Stop with an error if the image has test code it must not have, or misses its own."""
    if ' robotHwCommitDiagnostic' not in symbols:
        raise RuntimeError('Commit failure diagnostic missing from linked image')

    has_probe = ' g0Probe' in symbols and ' robot_g0_probe_poll' in symbols
    has_fault_inject = (' faultInjectProbe' in symbols
                        and ' robot_fault_inject_cycle_end' in symbols)
    has_measure = (' loadMeasure' in symbols
                   and ' robot_load_measure_cycle_begin' in symbols
                   and ' robot_load_measure_cycle_end' in symbols)
    if profile == 'lm' and not has_measure:
        raise RuntimeError('Load measurement symbols missing from test image')
    if profile != 'lm':
        for name in ('loadMeasure', 'robot_load_measure_', 'robot_lm_port_'):
            if name in symbols:
                raise RuntimeError('Load measurement symbols leaked into ' + profile + ' image')

    if profile in {'g0', 'fi'} and not has_probe:
        raise RuntimeError('G0 symbols missing from test image')
    if profile == 'fi' and not has_fault_inject:
        raise RuntimeError('Fault-injection symbols missing from test image')

    if profile in {'normal', 'lm'} and ('g0Probe' in symbols or 'robot_g0_probe_' in symbols):
        raise RuntimeError('Test symbols leaked into ' + profile + ' image')
    if profile != 'fi':
        for name in ('faultInjectProbe', 'robot_fault_inject_', 'robot_fi_port_'):
            if name in symbols:
                raise RuntimeError('Fault-injection symbols leaked into ' + profile + ' image')
    return has_probe, has_fault_inject, has_measure


def build(profile, gcc_bin):
    preset = PRESETS[profile]
    build_dir = ROOT / 'build' / preset
    output = ROOT / 'Tests/build/g0-pair-probe' / profile
    output.mkdir(parents=True, exist_ok=True)
    manifest_path = output / 'manifest.json'
    manifest = {'status': 'BUILDING', 'profile': profile, 'preset': preset, 'flashed': False}
    manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    log = []

    # Put the ST tools first in PATH. Another Arm GCC on this computer may be too old.
    tool_dirs = [str(gcc_bin), str(find_bundle_bin('cmake/4.*')), str(find_bundle_bin('ninja/1.*'))]
    environment = dict(os.environ)
    environment['PATH'] = os.pathsep.join(tool_dirs + [environment['PATH']])

    def run(program, *args):
        # Windows searches the old PATH for a program name, so find the full path first.
        program_path = shutil.which(program, path=environment['PATH'])
        if program_path is None:
            raise RuntimeError(f'Program not found: {program}')
        command = [program_path] + [str(arg) for arg in args]
        result = subprocess.run(command, cwd=ROOT, env=environment, capture_output=True, text=True)
        log.append(' '.join(command) + '\n' + result.stdout + result.stderr)
        (output / 'build.log').write_text('\n'.join(log), encoding='utf-8')
        if result.returncode != 0:
            raise RuntimeError(result.stdout + result.stderr)
        return result.stdout + result.stderr

    try:
        print(f'{profile}: building CMake preset {preset}', flush=True)
        # Start from zero each time. Then the log shows every compiler warning.
        run('cmake', '--fresh', '--preset', preset)
        build_text = run('cmake', '--build', '--preset', preset, '--clean-first')
        if 'warning:' in build_text:
            raise RuntimeError('Compiler warnings found, see ' + str(output / 'build.log'))

        elf = output / ELF_NAMES[profile]
        shutil.copyfile(build_dir / 'Robot_v2.elf', elf)
        shutil.copyfile(build_dir / 'Robot_v2.map', output / 'image.map')

        symbols = run('arm-none-eabi-nm', elf)
        has_probe, has_fault_inject, has_measure = check_symbols(profile, symbols)
        size = run('arm-none-eabi-size', elf)
        compiler = run('arm-none-eabi-gcc', '--version').splitlines()[0]

        manifest.update(status='PASS', elf=str(elf), elf_sha256=sha(elf), size=size,
                        compiler=compiler,
                        probe_symbols_present=has_probe,
                        fault_inject_symbols_present=has_fault_inject,
                        load_measure_symbols_present=has_measure,
                        commit_diagnostic_present=True,
                        ioc_sha256=sha(ROOT / 'Robot_v2.ioc'),
                        build_files=hashes([ROOT / name for name in BUILD_FILES]),
                        sources=hashes(compiled_sources(build_dir)),
                        core_headers=hashes((ROOT / 'Core/Inc').glob('*.h')))
        manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
        print(size.strip(), flush=True)
        print(f'{profile}: PASS; {elf}; SHA256 {sha(elf)}', flush=True)
    except Exception as error:
        manifest.update(status='FAILED', error=str(error))
        manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
        raise


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    # 'both' keeps its old meaning (normal and g0); 'all' means every image.
    parser.add_argument('--profile', choices=['normal', 'g0', 'fi', 'lm', 'both', 'all'], default='all')
    parser.add_argument('--toolchain-bin', type=Path,
                        help='bin directory of another Arm GCC (default: the one from VS Code)')
    args = parser.parse_args()
    if args.toolchain_bin is None:
        gcc_bin = find_bundle_bin('gnu-tools-for-stm32/13.3*')
    else:
        gcc_bin = args.toolchain_bin.resolve()
    groups = {'both': ['normal', 'g0'], 'all': ['normal', 'g0', 'fi', 'lm']}
    for profile in groups.get(args.profile, [args.profile]):
        build(profile, gcc_bin)
