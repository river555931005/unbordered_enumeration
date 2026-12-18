#!/usr/bin/env python3
"""Archive exact source/build provenance without changing any timing inputs."""
import argparse
import hashlib
import json
import os
import subprocess
import zipfile
from pathlib import Path

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=Path('benchmarks/results/crossing_runs_idle_2026-10-15'))
    args=parser.parse_args()
    manifest=json.loads((args.output/'manifest.json').read_text(encoding='utf-8'))
    assert all(sha(Path(p))==h for p,h in manifest['sources'].items())
    assert sha(Path(manifest['binary']))==manifest['binary_sha256']
    files=[Path('CMakeLists.txt')]
    files += [p for p in Path('src').rglob('*') if p.is_file() and p.suffix in ['.cpp','.cc','.h','.hpp','.md']]
    files += [p for p in Path('benchmarks').iterdir() if p.is_file() and p.suffix in ['.cpp','.h']]
    files += list(Path('tests').glob('*.cpp'))
    files += [Path('benchmarks')/name for name in [
        'run_crossing_runs_experiment.py','summarize_crossing_runs_evidence.py',
        'audit_crossing_runs_phases.py','verify_crossing_runs_experiment.py',
        'snapshot_crossing_runs_sources.py','validate_crossing_runs_delivery.py','CROSSING_RUNS_EXPERIMENT.md']]
    with zipfile.ZipFile(args.output/'source_snapshot.zip','w',zipfile.ZIP_DEFLATED) as z:
        for p in files: z.write(p,p.as_posix())
    flags=Path('build-win/CMakeFiles/crossing_runs_experiment.dir/flags.make').read_text()
    assert 'HARDENING' not in flags, 'timing binary must not use diagnostic hardening flags'
    cpu='unavailable'
    if os.name=='nt':
        import winreg
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,r'HARDWARE\DESCRIPTION\System\CentralProcessor\0') as key:
            cpu=winreg.QueryValueEx(key,'ProcessorNameString')[0].strip()
    metadata=dict(cpu=cpu,logical_processors=os.cpu_count(),
        compiler=subprocess.run(['C:/llvm-mingw-20241119-msvcrt-x86_64/bin/g++.exe','--version'],
            capture_output=True,text=True,check=True).stdout,flags=flags,
        binary_sha256=manifest['binary_sha256'],source_sha256={p.as_posix():sha(p) for p in files})
    (args.output/'build_provenance.json').write_text(json.dumps(metadata,indent=2),encoding='utf-8')
    print(f'Archived {len(files)} source files; timing flags exclude diagnostic instrumentation')

if __name__=='__main__': main()
