#!/usr/bin/env python3
"""Run release and libc++-hardened checks separately from timing."""
import argparse
import ctypes
import json
import subprocess
import time
import xml.etree.ElementTree as ET
from pathlib import Path

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=Path('benchmarks/results/crossing_runs_idle_2026-10-15'))
    args=parser.parse_args()
    directory=args.output/'verification'
    directory.mkdir(parents=True,exist_ok=True)
    if hasattr(ctypes,'windll'):
        # Inherited by children: do not open a modal OS dialog on a failed probe.
        ctypes.windll.kernel32.SetErrorMode(0x0001 | 0x0002)
    cases=[('probe_original',['build-win/crossing_bounds_probe.exe','original']),
           ('probe_helper',['build-win/crossing_bounds_probe.exe','experimental'])]
    for name in ['release','hardened']:
        binary='build-win/test_all.exe' if name=='release' else 'build-win/test_all_hardened.exe'
        cases.append((name,[binary,'--gtest_output=xml:'+str((directory/(name+'.xml')).resolve())]))
    results=[]
    for name,command in cases:
        begin=time.monotonic()
        result=subprocess.run(command,capture_output=True,text=True,timeout=300)
        (directory/(name+'.txt')).write_text(result.stdout+result.stderr,encoding='utf-8')
        item=dict(name=name,returncode=result.returncode,seconds=time.monotonic()-begin)
        if name in ['release','hardened'] and result.returncode==0:
            root=ET.parse(directory/(name+'.xml')).getroot()
            item.update(tests=int(root.attrib['tests']),failures=int(root.attrib['failures']),
                        disabled=int(root.attrib['disabled']))
            assert item['tests']>=89 and item['failures']==item['disabled']==0
        results.append(item)
        print(json.dumps(item),flush=True)
        if result.returncode:
            raise RuntimeError(f'{name} failed; see {directory/(name+".txt")}')
    (args.output/'verification.json').write_text(json.dumps(results,indent=2),encoding='utf-8')
    (args.output/'verification.txt').write_text('\n'.join(json.dumps(r) for r in results)+'\n',encoding='utf-8')

if __name__=='__main__': main()
