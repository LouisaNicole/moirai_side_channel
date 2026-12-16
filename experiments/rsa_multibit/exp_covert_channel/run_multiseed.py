from pathlib import Path
import subprocess, time, json, gzip, re

R = Path(__file__).resolve().parent
SIM_BIN = R.parent / 'exp_side_channel/phase7_eight_bit_cross_asid/isolated_simulator/bin/champsim'
PIN_BIN = Path('/home/louisa/tools/intel-pin/pin-external-4.4-99977-g54fbb8814-gcc-linux/pin')

# Add seed=1 and seed=2 across {0, 10, 20, 30, 40}% noise on native (10 new runs; existing seed=0 untouched)
RUN_MATRIX = [
    (f'noise{p}_native_s{s}', f'{p:02d}', str(s), '1', '1', '0')
    for s in (1, 2)
    for p in (0, 10, 20, 30, 40)
]

assert SIM_BIN.exists(), f'Missing simulator binary: {SIM_BIN}'
assert (R/'build/covert_bench_multiseed').exists(), 'Missing compiled multiseed workload'

sym = {a[-1]: int(a[0], 16) for line in (R/'build/covert_bench_multiseed.nm.txt').read_text().splitlines() if len(a := line.split()) >= 3}
wsrc = (R/'workload_multiseed.c').read_text()
assert set(re.findall(r'feedback\.([A-Za-z_][A-Za-z_0-9]*)', wsrc)) == {'last_latency'}

for run_id, noise_arg, seed_arg, capnet, aux, isolate in RUN_MATRIX:
    t = R/'raw'/run_id
    if t.exists():
        print('SKIP_EXISTING', run_id, flush=True)
        continue
    t.parent.mkdir(parents=True, exist_ok=True)
    t.mkdir(exist_ok=False)
    rt = t/'runtime'; out = t/'telemetry'
    rt.mkdir(); out.mkdir()
    env = {
        'PATH': '/usr/local/bin:/usr/bin:/bin',
        'LC_ALL': 'C',
        'P23_DIR': str(rt),
        'P23_OUTPUT': str(out),
        'P23_SAMPLE_PC': hex(sym['public_sample']),
        'P23_CHECKPOINT_PC': hex(sym['p23_checkpoint']),
        'MOIRAI_PF_FILL_ALL': '0',
        'MOIRAI_PHASE3_CHAMPSIM_SEED': '0',
        'ABLATION_CAPNET_ON': capnet,
        'ABLATION_AUX_ON': aux,
        'P7_MOIRAI_ISOLATE_ON_SWITCH': isolate,
    }
    pc = ['setarch', 'x86_64', '-R', str(PIN_BIN), '-t', str(R/'bin/champsim_tracer.so'),
          '-o', str(rt/'pin.trace'), '-t', '100000000', '--', str(R/'build/covert_bench_multiseed'), noise_arg, seed_arg]
    sc = [str(SIM_BIN), f'--config={R}/config/moirai_enabled.ini',
          '--llc_replacement_type=lru', '--warmup_instructions=0',
          '--simulation_instructions=100000000', '-traces', str(t/'initial.trace.gz')]
    hs = [(t/'pin.log').open('x'), (t/'simulator.log').open('x')]
    ps = []; start = time.monotonic(); error = None
    print('START', run_id, f'noise={int(noise_arg)}% seed={seed_arg}', flush=True)
    try:
        pin = subprocess.Popen(pc, cwd=R, env=env, stdout=hs[0], stderr=subprocess.STDOUT)
        ps.append(pin)
        ready = rt/'ready_000001.txt'
        while not ready.exists():
            if pin.poll() is not None or time.monotonic() - start > 60:
                raise RuntimeError('No first checkpoint')
            time.sleep(0.02)
        n = int(ready.read_text().split()[6])
        (t/'initial.trace.gz').write_bytes(gzip.compress((rt/'pin.trace').read_bytes()[:n*64], mtime=0))
        sim = subprocess.Popen(sc, cwd=R, env=env, stdout=hs[1], stderr=subprocess.STDOUT)
        ps.append(sim)
        while sim.poll() is None:
            if pin.poll() not in (None, 0):
                raise RuntimeError('Pin failed')
            if time.monotonic() - start > 1200:
                raise RuntimeError('1200s host budget exceeded')
            time.sleep(0.05)
        if sim.returncode:
            raise RuntimeError(f'Simulator exited {sim.returncode}')
        pin.wait(timeout=15)
        if pin.returncode:
            raise RuntimeError(f'Pin exited {pin.returncode}')
        if 'P23_COMPLETE' not in (t/'simulator.log').read_text():
            raise RuntimeError('No retired END')
    except Exception as e:
        error = repr(e)
    finally:
        for p in ps:
            if p.poll() is None:
                p.terminate()
        for p in ps:
            try:
                p.wait(timeout=5)
            except subprocess.TimeoutExpired:
                p.kill(); p.wait()
        for h in hs:
            h.close()
        pt = rt/'pin.trace'
        raw = pt.read_bytes() if pt.exists() else b''
        if raw:
            gz = t/'full_pin.trace.gz'
            gz.write_bytes(gzip.compress(raw, mtime=0))
            if gz.exists() and gz.stat().st_size > 0:
                pt.unlink()
        (t/'run.json').write_text(json.dumps(dict(
            run_id=run_id, noise_pct=int(noise_arg), seed=int(seed_arg),
            capnet_on=int(capnet), aux_on=int(aux),
            status='INCOMPLETE' if error else 'EXECUTION_COMPLETE',
            error=error, wall_seconds=time.monotonic() - start,
            trace_bytes=len(raw), trace_records=len(raw) // 64
        ), indent=2))
    print('FINISH', run_id, error or 'COMPLETE', flush=True)
