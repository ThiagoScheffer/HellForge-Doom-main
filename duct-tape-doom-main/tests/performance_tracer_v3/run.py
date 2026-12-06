#!/usr/bin/env python3
"""Run standalone V3 accounting and actual exporter tests with a fake SDL clock.
Requires Python 3 and a GCC/Clang-compatible C/C++17 toolchain; no WAD or SDL.
Test-only SDL declarations must never be on the production include path.
"""
import csv
import json
import os
from pathlib import Path
import subprocess
import tempfile

here = Path(__file__).resolve().parent
root = here.parents[1]
platform = root / 'platform'
# The core target does not necessarily include platform/ on its search path.
# Check the real source directives and compile them without any -I option.
core = root / 'linuxdoom-1.10'
for name in ('d_main.c', 'd_net.c', 'p_enemy.c', 'p_map.c', 'p_mobj.c',
             'p_swarm.c', 'p_sight.c', 'p_tick.c'):
    source = core / name
    directives = [line.strip() for line in source.read_text(encoding='utf-8-sig').splitlines()
                  if line.lstrip().startswith('#include') and 'performance_engine.h' in line]
    assert directives == ['#include "../platform/performance_engine.h"'], (source, directives)
    subprocess.run([os.environ.get('CC','gcc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                    '-x', 'c', '-fsyntax-only', '-'], cwd=core,
                   input=directives[0] + '\n', text=True, check=True)
print('PASS: all eight core includes resolve without platform include directories.')
with tempfile.TemporaryDirectory(prefix='hf-v3-test-') as tmp:
    tmp = Path(tmp)
    subprocess.run([os.environ.get('CC','gcc'), '-std=c11','-Wall','-Wextra','-Werror',
                    '-I'+str(platform), '-c', str(here/'bridge.c'), '-o', str(tmp/'bridge.o')], check=True)
    executable = tmp / ('test.exe' if os.name == 'nt' else 'test')
    subprocess.run([os.environ.get('CXX','g++'), '-std=c++17','-Wall','-Wextra','-Werror','-pthread',
                    '-I'+str(platform), '-I'+str(here), str(here/'test.cpp'),
                    str(platform/'performance_trace.cpp'), str(tmp/'bridge.o'), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], cwd=tmp, check=True)
    reports = list((tmp/'Diagnostics/Performance').iterdir())
    assert len(reports)==1, reports
    report = reports[0]
    session = json.loads((report/'session.json').read_text())
    assert session['srq_version']==2
    assert session['schema_version']==3 and session['gpu_execution_ms'] is None
    assert session['retained_and_export_budget_bytes'] < 32*1024*1024
    with (report/'frames.csv').open(newline='') as f:
        rows = list(csv.DictReader(f))
    assert all(None not in r and all(v is not None for v in r.values()) for r in rows), 'CSV width mismatch'
    phase_names = [k for k in rows[0] if k.startswith('engine_') and k.endswith('_exclusive_ms')]
    valid = [r for r in rows if r['engine_valid']=='1']
    assert valid
    for r in valid:
        total = sum(float(r[k] or 0) for k in phase_names) + float(r['unattributed_ms'])
        assert abs(total-float(r['frame_ms']))<0.01, (total,r['frame_ms'])
    assert all(not r['total_tic_ms'] for r in rows if r['engine_valid']=='0')
    assert any(r['engine_audio_lock_exclusive_ms']=='80' and r['executed_tics']=='2' for r in valid)
    assert any(r['engine_detailed']=='0' and r['engine_ai_exclusive_ms']=='' for r in valid)
    assert any(r['srq_wear_calls']=='1' and r['srq_wear_ms']=='3' and r['srq_mesh_builds']=='1' and r['engine_ray_mesh_invalidations']=='17' for r in valid)
    assert all(r['srq_wear_ms']=='' for r in rows if r['engine_valid']=='0' or r['engine_detailed']=='0')
    assert any(r['engine_srq_environment_local_hits']=='42' and r['engine_srq_wear_support_reuses']=='12'
               and r['engine_srq_sight_mesh_builds']=='4' and r['engine_srq_mesh_budget_fallbacks']=='7' for r in valid)
    assert all(r['engine_srq_environment_local_hits']=='' for r in rows if r['engine_valid']=='0' or r['engine_detailed']=='0')
    incidents = json.loads((report/'incidents.json').read_text())
    # Existing incidents.json is a top-level array.
    assert len(incidents)==2, incidents
    assert incidents[0]['primary_classification']=='AUDIO_LOCK_STALL'
    assert incidents[1]['primary_classification']=='ENVIRONMENT_BOUND'
    assert 'SIMULATION_CATCHUP' in incidents[1]['contributing_classifications']
    assert 'SIMULATION_CATCHUP' not in incidents[0]['contributing_classifications']
    assert 'schema 3' in (report/'summary.txt').read_text()
    print('PASS: C bridge, timing conservation, nested/transition handling, schema 3 CSV/JSON, incident classification and basic mode.')
    print('Retained/export estimate:', session['retained_and_export_budget_bytes'], 'bytes')
