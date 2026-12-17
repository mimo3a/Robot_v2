"""Compile normal, G0 and fault-injection images with installed CubeIDE tools.

Never flashes a board. Profiles:
- normal: the normal firmware, no test code at all.
- g0: G0 pair probe (ROBOT_G0_PAIR_PROBE=1).
- fi: fault injection for T023/T024 (ROBOT_G0_PAIR_PROBE=1 and ROBOT_FAULT_INJECT=1).
Each image is checked so that test symbols never leak into an image without them.
"""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess

ROOT = Path(__file__).resolve().parents[2]
INCLUDES = [
    'Core/Inc', 'Tests/target',
    'Drivers/STM32F4xx_HAL_Driver/Inc', 'Drivers/STM32F4xx_HAL_Driver/Inc/Legacy',
    'Middlewares/Third_Party/FreeRTOS/Source/include',
    'Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2',
    'Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F',
    'Drivers/CMSIS/Device/ST/STM32F4xx/Include', 'Drivers/CMSIS/Include',
]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def build(profile, tools):
    output = ROOT / 'Tests/build/g0-pair-probe' / profile
    output.mkdir(parents=True, exist_ok=True)
    manifest_path = output / 'manifest.json'
    manifest = {'status': 'BUILDING', 'profile': profile, 'flashed': False}
    manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    log = []

    def run(args):
        result = subprocess.run([str(a) for a in args], cwd=ROOT,
                                capture_output=True, text=True)
        log.append(' '.join(str(a) for a in args) + '\n' + result.stdout + result.stderr)
        (output / 'build.log').write_text('\n'.join(log), encoding='utf-8')
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)
        return result.stdout

    try:
        compiler = tools / 'arm-none-eabi-gcc.exe'
        sources = set()
        for line in (ROOT / 'Debug/objects.list').read_text().splitlines():
            if not line.strip():
                continue
            obj = Path(line.strip().strip('"'))
            if obj.stem in {'robot_hw', 'robob_hardware'}:  # Renamed source, stale IDE list.
                continue
            if obj.parts[0] not in {'Core', 'Drivers', 'Middlewares'}:
                raise RuntimeError(f'Unexpected source root in objects.list: {obj}')
            # Enumerate actual filenames: .s/.S probes alias on Windows.
            choices = (ROOT / obj).parent.glob(obj.stem + '.*')
            existing = [p.resolve() for p in choices if p.is_file()
                        and p.suffix.lower() in {'.c', '.s'}]
            if len(existing) != 1 or not existing[0].is_relative_to(ROOT):
                raise RuntimeError(f'Cannot resolve one project source for {obj}')
            sources.add(existing[0])
        for name in ('robot_control', 'robot_hardware', 'robot_hw_stm32', 'robot_encoder',
                     'robot_link', 'robot_link_stm32', 'robot_session', 'robot_link_service',
                     'robot_line', 'robot_telemetry'):
            sources.add(ROOT / f'Core/Src/{name}.c')
        probe = profile in {'g0', 'fi'}
        fault_inject = profile == 'fi'
        if probe:
            sources.add(ROOT / 'Tests/target/robot_g0_pair_probe.c')
        if fault_inject:
            sources.add(ROOT / 'Tests/target/robot_fault_injection.c')
            sources.add(ROOT / 'Tests/target/robot_fault_injection_stm32.c')
        machine = ['-mcpu=cortex-m4', '-mthumb', '-mfpu=fpv4-sp-d16', '-mfloat-abi=hard']
        flags = machine + ['-g3', '-O0', '-ffunction-sections', '-fdata-sections',
                           '-DDEBUG', '-DUSE_HAL_DRIVER', '-DSTM32F407xx',
                           '-DROBOT_G0_PAIR_PROBE=' + ('1' if probe else '0'),
                           '-DROBOT_FAULT_INJECT=' + ('1' if fault_inject else '0')]
        flags += ['-I' + str(ROOT / p) for p in INCLUDES]
        objects = []
        print(f'{profile}: compiling {len(sources)} sources', flush=True)
        for source in sorted(sources):
            obj = output / 'obj' / source.relative_to(ROOT).with_suffix('.o')
            obj.parent.mkdir(parents=True, exist_ok=True)
            options = []
            if source.suffix == '.c':
                options = ['-std=gnu11', '-Wall', '-fstack-usage']
                if source.name in {'main.c', 'robot_control.c', 'robot_hardware.c',
                                   'robot_hw_stm32.c', 'robot_encoder.c', 'robot_g0_pair_probe.c',
                                   'robot_link.c', 'robot_link_stm32.c', 'robot_session.c', 'robot_link_service.c', 'robot_line.c', 'robot_telemetry.c',
                                   'robot_fault_injection.c', 'robot_fault_injection_stm32.c'}:
                    options += ['-Wextra', '-Werror']
            run([compiler, *flags, *options, '-c', source, '-o', obj])
            objects.append(obj)
        response = output / 'objects.rsp'
        response.write_text('\n'.join('"' + p.as_posix() + '"' for p in objects), encoding='utf-8')
        elf = output / {'normal': 'Robot_v2_NORMAL.elf', 'g0': 'Robot_v2_G0_PAIR_PROBE.elf',
                        'fi': 'Robot_v2_FAULT_INJECT.elf'}[profile]
        run([compiler, *machine, '-o', elf, '@' + str(response),
             '-T' + str(ROOT / 'STM32F407VGTX_FLASH.ld'), '--specs=nosys.specs',
             '--specs=nano.specs', '-Wl,--gc-sections', '-Wl,-Map=' + str(output / 'image.map'),
             '-static', '-Wl,--start-group', '-lc', '-lm', '-Wl,--end-group'])
        symbols = run([tools / 'arm-none-eabi-nm.exe', elf])
        has_probe = ' g0Probe' in symbols and ' robot_g0_probe_poll' in symbols
        has_diagnostic = ' robotHwCommitDiagnostic' in symbols
        if not has_diagnostic:
            raise RuntimeError('Commit failure diagnostic missing from linked image')
        has_fault_inject = (' faultInjectProbe' in symbols
                            and ' robot_fault_inject_cycle_end' in symbols)
        fault_inject_names = ('faultInjectProbe', 'robot_fault_inject_', 'robot_fi_port_')
        if probe and not has_probe:
            raise RuntimeError('G0 symbols missing from test image')
        if fault_inject and not has_fault_inject:
            raise RuntimeError('Fault-injection symbols missing from test image')
        if profile == 'normal' and ('g0Probe' in symbols or 'robot_g0_probe_' in symbols):
            raise RuntimeError('Test symbols leaked into normal image')
        if not fault_inject and any(name in symbols for name in fault_inject_names):
            raise RuntimeError('Fault-injection symbols leaked into ' + profile + ' image')
        size = run([tools / 'arm-none-eabi-size.exe', elf])
        manifest.update(status='PASS', elf=str(elf), elf_sha256=sha(elf), size=size,
                        compiler=run([compiler, '--version']).splitlines()[0],
                        probe_symbols_present=has_probe,
                        fault_inject_symbols_present=has_fault_inject,
                        commit_diagnostic_present=has_diagnostic,
                        ioc_sha256=sha(ROOT / 'Robot_v2.ioc'),
                        sources={str(p.relative_to(ROOT)): sha(p) for p in sorted(sources)},
                        core_headers={str(p.relative_to(ROOT)): sha(p)
                                      for p in sorted((ROOT / 'Core/Inc').glob('*.h'))})
        manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
        print(size.strip(), flush=True)
        print(f'{profile}: PASS; {elf}; SHA256 {sha(elf)}', flush=True)
    except Exception as error:
        manifest.update(status='FAILED', error=str(error))
        manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
        raise


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    # 'both' keeps its old meaning (normal and g0); 'all' adds the fault-injection image.
    parser.add_argument('--profile', choices=['normal', 'g0', 'fi', 'both', 'all'], default='all')
    parser.add_argument('--toolchain-bin', type=Path)
    args = parser.parse_args()
    tools = args.toolchain_bin
    if tools is None:
        plugins = Path('C:/STM/CubeIDE/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins')
        matches = sorted(plugins.glob('com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.13.3.*/tools/bin'))
        if not matches:
            parser.error('Supply --toolchain-bin with the installed CubeIDE GCC bin directory')
        tools = matches[-1]
    groups = {'both': ['normal', 'g0'], 'all': ['normal', 'g0', 'fi']}
    for profile in groups.get(args.profile, [args.profile]):
        build(profile, tools.resolve())
