from pathlib import Path
import subprocess, time, json, gzip, hashlib

R = Path(__file__).resolve().parent
L = R.parent
B2 = L / 'phase6_two_bit'
SIM_BIN = R / 'bin/champsim'

GROUPS = [
    ('G0', '00000000'), ('G1', '11111111'), ('G2', '01010101'), ('G3', '10101010'),
    ('G4', '00001111'), ('G5', '11110000'), ('G6', '01101001'), ('G7', '10010110'),
]

CONFIGS = [
    ('capnet_off', '0', '1'),
    ('both_off',   '0', '0'),
]

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()

assert (R/'build/shared_prefix').exists(), 'Missing existing 4Pat binary'
assert SIM_BIN.exists(), 'Missing local simulator binary'
assert all((R/'raw'/gid/c/'run.json').exists() for gid, _ in GROUPS for c in ('native', 'aux_off')), 'Existing native/aux_off runs must remain intact'
assert not any((R/'raw'/gid/c).exists() for gid, _ in GROUPS for c, _, _ in CONFIGS), 'No retries'

sym = {a[-1]: int(a[0], 16) for line in (R/'build/shared_prefix.nm.txt').read_text().splitlines() if len(a := line.split()) >= 3}

for gid, label in GROUPS:
    for conf, capnet, aux in CONFIGS:
        t = R/'raw'/gid/conf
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
            'P23_STAGE_PCS': ','.join(hex(sym[n]) for n in [
                'r10_s3_begin', 'r10_s4_begin', 'r10_s5_begin', 'r10_s5_end',
                'r10_rev_s3_begin', 'r10_rev_s4_begin', 'r10_rev_s5_begin', 'r10_rev_s5_end',
                'benchmark_begin', 'benchmark_end'
            ]),
            'MOIRAI_PF_FILL_ALL': '0',
            'MOIRAI_PHASE3_CHAMPSIM_SEED': '0',
            'ABLATION_CAPNET_ON': capnet,
            'ABLATION_AUX_ON': aux,
        }
        pc = ['setarch', 'x86_64', '-R', str(B2/'vendor/pin/pin'), '-t', str(R/'bin/champsim_tracer.so'),
              '-o', str(rt/'pin.trace'), '-t', '35000000', '--', str(R/'build/shared_prefix'), label]
        sc = [str(SIM_BIN), f'--config={R}/config/moirai_enabled.ini',
              '--llc_replacement_type=lru', '--warmup_instructions=0',
              '--simulation_instructions=35000000', '-traces', str(t/'initial.trace.gz')]
        paths = [R/'workload.c', R/'controlled_kernel.S', R/'flush_kernel.S',
                 R/'build/shared_prefix', R/'protocol.h', R/'bin/champsim_tracer.so']
        hashes = {str(p.relative_to(R)): sha(p) for p in paths}
        hashes['local_simulator'] = sha(SIM_BIN)
        (t/'fingerprint.json').write_text(json.dumps(dict(
            group=gid, configuration=conf, labels=label, attempt=1,
            commands=[pc, sc], environment=env, hashes=hashes
        ), indent=2))
        hs = [(t/'pin.log').open('x'), (t/'simulator.log').open('x')]
        ps = []; start = time.monotonic(); error = None
        print('START', gid, label, conf, flush=True)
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
                raise RuntimeError(f'Simulator exited {sim.returncode}; no retry')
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
                gz_path = t/'full_pin.trace.gz'
                gz_path.write_bytes(gzip.compress(raw, mtime=0))
                if gz_path.exists() and gz_path.stat().st_size > 0:
                    pt.unlink()
            (t/'run.json').write_text(json.dumps(dict(
                group=gid, configuration=conf, status='INCOMPLETE' if error else 'EXECUTION_COMPLETE',
                error=error, attempts=1, labels=label, exit_codes=[p.returncode for p in ps],
                wall_seconds=time.monotonic() - start, trace_bytes=len(raw),
                trace_records=len(raw) // 64, trace_sha256=hashlib.sha256(raw).hexdigest()
            ), indent=2))
        print('FINISH', gid, label, conf, error or 'COMPLETE', flush=True)
