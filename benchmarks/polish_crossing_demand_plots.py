#!/usr/bin/env python3
"""Postprocess derived figures only: readable labels above seed-range whiskers."""
import argparse
import csv
import hashlib
import json
import time
import zipfile
from pathlib import Path

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

import run_crossing_adaptive as harness
import run_crossing_demand as demand


def read(path): return list(csv.DictReader(path.open(encoding='utf-8')))
def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()
def number(row,field): return float(row[field])


def per_point(root,rows):
    for family,sigma,n in sorted({(r['family'],int(r['sigma']),int(r['n'])) for r in rows}):
        d={r['method']:r for r in rows if (r['family'],int(r['sigma']),int(r['n']))==(family,sigma,n)}
        methods=harness.METHODS
        fig,axes=plt.subplots(1,3,figsize=(17,6))
        for ax,field,title,minimum,maximum in [
            (axes[0],'total_us','Uninstrumented total (generation included)','min_total_us','max_total_us'),
            (axes[1],'coarse_crossing_us','Crossing only (separate coarse pass)','min_crossing_us','max_crossing_us')]:
            ys=[number(d[m],field) for m in methods]
            tops=[number(d[m],maximum) for m in methods]
            ax.bar(range(len(methods)),ys,color=[harness.COLORS[m] for m in methods],
                   yerr=[[max(0,y-number(d[m],minimum)) for m,y in zip(methods,ys)],
                         [max(0,top-y) for top,y in zip(tops,ys)]],capsize=4)
            limit=max(tops)*1.22
            for i,(y,top) in enumerate(zip(ys,tops)):
                label=f'{y:.4f}' if y<100 else f'{y:,.1f}'
                ax.text(i,top+limit*.015,label,ha='center',va='bottom',fontsize=10)
            ax.set_ylim(0,limit); ax.set_title(title,fontsize=11)
        bottom=[0.]*len(methods)
        for label in harness.STAGES:
            hs=[number(d[m],label) for m in methods]
            axes[2].bar(range(len(methods)),hs,bottom=bottom,label=label)
            bottom=[a+b for a,b in zip(bottom,hs)]
        axes[2].set_ylim(0,max(bottom)*1.2)
        axes[2].set_title('Disjoint stages (separate coarse pass)',fontsize=11)
        for ax in axes:
            ax.set_xticks(range(len(methods)),[harness.LABELS[m] for m in methods],rotation=18,ha='right')
            ax.set_ylabel('microseconds / implicit output word')
            ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True)
        fig.legend(*axes[2].get_legend_handles_labels(),ncol=4,loc='upper center',bbox_to_anchor=(.5,.91),frameon=False)
        fig.suptitle(f'Exact demand crossing | {family}, sigma={sigma}, n=2^{n.bit_length()-1} ({n:,})')
        fig.text(.5,.015,'Seed means; whiskers = seed ranges (not confidence intervals). Actual K agrees. Direct totals and profiles are separate passes.',ha='center',fontsize=10)
        fig.tight_layout(rect=(0,.05,1,.81))
        fig.savefig(root/'per_point'/f'{family}_sigma{sigma}_n{n}.png',dpi=150)
        plt.close(fig)


def overview(root,rows):
    largest=max(int(r['n']) for r in rows)
    d={(int(r['sigma']),r['method']):r for r in rows if int(r['n'])==largest}
    sigmas=sorted({s for s,m in d}); methods=['base','00','11']; width=.25
    fig,axes=plt.subplots(1,2,figsize=(17,6.5))
    for ax,field,minimum,maximum,title in [
        (axes[0],'total_us','min_total_us','max_total_us','Total: generation + backend + output scan'),
        (axes[1],'coarse_crossing_us','min_crossing_us','max_crossing_us','Crossing only: separate coarse profile')]:
        high=max(number(d[s,m],maximum) for s in sigmas for m in methods)
        for j,method in enumerate(methods):
            xs=[i+(j-1)*width for i in range(len(sigmas))]
            ys=[number(d[s,method],field) for s in sigmas]
            tops=[number(d[s,method],maximum) for s in sigmas]
            ax.bar(xs,ys,width,color=harness.COLORS[method],label=harness.LABELS[method],
                   yerr=[[max(0,y-number(d[s,method],minimum)) for s,y in zip(sigmas,ys)],
                         [max(0,top-y) for top,y in zip(tops,ys)]],capsize=2)
            for x,y,top in zip(xs,ys,tops):
                ax.text(x,top+high*.012,f'{y:.3f}',rotation=45,ha='left',va='bottom',fontsize=8)
        ax.set_ylim(0,high*1.22)
        ax.set_xticks(range(len(sigmas)),[str(s) for s in sigmas]); ax.set_xlabel('Alphabet size (sigma)')
        ax.set_ylabel('microseconds / implicit output word'); ax.set_title(title,fontsize=12)
        ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True)
    fig.suptitle(f'Exact demand crossing | n=2^{largest.bit_length()-1} ({largest:,})',fontsize=16)
    fig.legend(*axes[0].get_legend_handles_labels(),loc='upper center',bbox_to_anchor=(.5,.94),ncol=3,frameon=False)
    fig.text(.5,.025,'Three-seed means; whiskers = seed ranges. Same actual K. All five methods and disjoint stages are retained in the per-point figures.',ha='center',fontsize=10)
    fig.tight_layout(rect=(0,.065,1,.86)); fig.savefig(root/'largest_n.png',dpi=160); plt.close(fig)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root',type=Path,default=Path('benchmarks/results/crossing_demand_verified_2026-10-16'))
    p.add_argument('--stress',type=Path,default=Path('benchmarks/results/crossing_demand_stress_verified_2026-10-16'))
    a=p.parse_args(); demand.configure()
    for root in [a.root,a.stress]:
        rows=read(root/'summary.csv'); per_point(root,rows)
        if any(r['family']=='uniform' for r in rows): overview(root,rows)
        with zipfile.ZipFile(root/'figures.zip','w',zipfile.ZIP_DEFLATED) as z:
            for path in sorted(root.rglob('*.png')): z.write(path,path.relative_to(root))
        meta=dict(generated=time.strftime('%Y-%m-%d %H:%M:%S'),script_sha256=sha(Path(__file__)),
                  raw_sha256=sha(root/'raw.csv'),summary_sha256=sha(root/'summary.csv'),
                  note='Figure labels/range whiskers only; no raw data or frozen timing code modified')
        (root/'figure_postprocessing.json').write_text(json.dumps(meta,indent=2),encoding='utf-8')
        print(root,flush=True)


if __name__=='__main__': main()
