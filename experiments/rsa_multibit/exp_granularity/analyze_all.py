from pathlib import Path
import csv, json, bisect, statistics, collections

R = Path(__file__).resolve().parent
MODES = ('cross_page', 'same_page')
CONFIGS = ('ctx_shared_native', 'ctx_shared_aux_off', 'ctx_shared_capnet_off')
LOAD_LEVELS = [0, 1, 2, 4, 6, 8, 12, 16, 20, 24, 32, 48, 64]

def read_csv(p):
    if not p.exists(): return []
    with p.open(newline='', encoding='utf-8') as f: return list(csv.DictReader(f))

def write_csv(name, rows):
    (R / 'results').mkdir(exist_ok=True)
    if not rows: return
    with (R / 'results' / name).open('w', newline='', encoding='utf-8') as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)

def md_table(rows):
    if not rows: return 'N/A'
    ks = list(rows[0])
    return '\n'.join(
        ['|' + '|'.join(ks) + '|', '|' + '|'.join('---' for _ in ks) + '|'] +
        ['|' + '|'.join(str(r[k]) for k in ks) + '|' for r in rows]
    )

trials = []
asid_proofs = []
ctx_audit = []

for mode in MODES:
    for conf in CONFIGS:
        t = R / 'raw' / mode / conf
        if not (t / 'run.json').exists(): continue
        cp = read_csv(t / 'telemetry/checkpoints.csv')
        calls = read_csv(t / 'telemetry/calls.csv')
        lat = read_csv(t / 'telemetry/latencies.csv')
        ctx = read_csv(t / 'telemetry/context_switches.csv')
        asid_p = read_csv(t / 'telemetry/asid_translation_proof.csv')

        if len(asid_p) >= 2:
            p0, p1 = asid_p[0], asid_p[1]
            asid_proofs.append(dict(
                mode=mode, configuration=conf,
                same_va=(p0['va'] == p1['va']),
                disjoint_pa=(p0['pa'] != p1['pa'] and p0['ppage'] != '0' and p1['ppage'] != '0'),
                va=p0['va'], pa_asid0=p0['pa'], pa_asid1=p1['pa']
            ))

        if ctx:
            n_sw = len(ctx)
            w_pres = sum(1 for r in ctx if r['weight_preserved'] == '1')
            ht_pres = sum(1 for r in ctx if r['ht_preserved'] == '1')
            ctx_audit.append(dict(mode=mode, configuration=conf, switches=n_sw,
                                  weight_preserved=f'{w_pres}/{n_sw}', ht_preserved=f'{ht_pres}/{n_sw}'))

        cb_seqs = [int(x['seq']) for x in calls]
        def interval_calls(st, en):
            if not st or not en: return []
            return calls[bisect.bisect_right(cb_seqs, int(st['seq'])):bisect.bisect_right(cb_seqs, int(en['seq']))]

        def is_stable(st, en, z):
            return bool(st and en and st['phase'] == en['phase'] == '1'
                        and st['acc'] == en['acc'] == '0'
                        and st['weight'] == en['weight']
                        and all(x['weight_before'] == x['weight_after'] == st['weight']
                                and x['phase_before'] == x['phase_after'] == '1'
                                and x['acc_before'] == '0' and x['acc_after'] == '0' for x in z))

        # Index S1 meta (P23_S1=1), S3 start (P23_S3=7), S7 end (P23_S7=11), and S7 latency by (pos=trial+1, epoch=li+1)
        s1_map = {(int(x['position']), int(x['epoch'])): x for x in cp if x['kind'] == '1'}
        s3_map = {(int(x['position']), int(x['epoch'])): x for x in cp if x['kind'] == '7' and x['tag'] == '0'}
        s7_map = {(int(x['position']), int(x['epoch'])): x for x in cp if x['kind'] == '11' and x['tag'] == '1'}
        lat_map = {(int(x['position']), int(x['epoch'])): x for x in lat if x['closing_kind'] == '11'}

        for trial in range(1, 17):
            for li, L in enumerate(LOAD_LEVELS, start=1):
                s1 = s1_map.get((trial, li))
                st = s3_map.get((trial, li))
                en = s7_map.get((trial, li))
                lr = lat_map.get((trial, li))
                if not lr: continue
                meta = int(s1['tag']) if s1 else 0
                locked = (meta >> 7) & 1
                pat = (meta >> 6) & 1
                b_star = meta & 63
                cc = interval_calls(st, en)
                stable = is_stable(st, en, cc) if conf != 'ctx_shared_capnet_off' else True
                lval = int(lr['latency_cycles'])
                miss_ge70 = 1 if lval >= 70 else 0
                true_3lvl_miss = 1 if (lr['l1d_hit'] == '0' and lr['l2_hit'] == '0' and lr['llc_hit'] == '0') else 0
                trials.append(dict(
                    mode=mode, configuration=conf, trial=trial, load_count=L,
                    locked=locked, pat=pat, b_star=b_star, stable=int(stable),
                    s7_latency=lval, miss_ge70=miss_ge70, true_3lvl_miss=true_3lvl_miss,
                    l1d_hit=lr['l1d_hit'], l2_hit=lr['l2_hit'], llc_hit=lr['llc_hit'],
                    phase_start=st['phase'] if st else 'N/A', phase_end=en['phase'] if en else 'N/A'
                ))

write_csv('granularity_trials.csv', trials)

summary = []
for mode in MODES:
    for conf in CONFIGS:
        for L in LOAD_LEVELS:
            sub_all = [r for r in trials if r['mode'] == mode and r['configuration'] == conf and r['load_count'] == L]
            if not sub_all: continue
            n_total = len(sub_all)
            n_locked = sum(1 for r in sub_all if r['locked'] == 1)
            all_miss_pct = round(100.0 * sum(r['miss_ge70'] for r in sub_all) / n_total, 2)
            # Strictly NO fallback: CaPNet-on configs ONLY use locked & stable samples; capnet_off baseline uses all samples
            if conf == 'ctx_shared_capnet_off':
                sub = sub_all
            else:
                sub = [r for r in sub_all if r['locked'] == 1 and r['stable'] == 1]
            n_valid = len(sub)
            if n_valid == 0:
                summary.append(dict(
                    mode=mode, configuration=conf, load_count=L,
                    n_total=n_total, n_locked=n_locked, n_valid=0,
                    all_miss_rate_pct=all_miss_pct,
                    miss_rate_pct='N/A', true_3lvl_miss_pct='N/A',
                    mean_lat='N/A', median_lat='N/A', std_lat='N/A',
                    p25_lat='N/A', p75_lat='N/A', min_lat='N/A', max_lat='N/A'
                ))
                continue
            lats = sorted(r['s7_latency'] for r in sub)
            miss_cnt = sum(r['miss_ge70'] for r in sub)
            m3_cnt = sum(r['true_3lvl_miss'] for r in sub)
            p25 = lats[max(0, (n_valid - 1) // 4)]
            p75 = lats[min(n_valid - 1, (3 * (n_valid - 1)) // 4)]
            summary.append(dict(
                mode=mode, configuration=conf, load_count=L,
                n_total=n_total, n_locked=n_locked, n_valid=n_valid,
                all_miss_rate_pct=all_miss_pct,
                miss_rate_pct=round(100.0 * miss_cnt / n_valid, 2),
                true_3lvl_miss_pct=round(100.0 * m3_cnt / n_valid, 2),
                mean_lat=round(statistics.mean(lats), 1),
                median_lat=round(statistics.median(lats), 1),
                std_lat=round(statistics.stdev(lats), 1) if n_valid > 1 else 0.0,
                p25_lat=p25, p75_lat=p75,
                min_lat=lats[0], max_lat=lats[-1]
            ))

write_csv('granularity_summary.csv', summary)

# Build compact markdown report
pivot_rows = []
s_map = {(r['mode'], r['configuration'], r['load_count']): r for r in summary}
for L in LOAD_LEVELS:
    row = dict(L=L)
    for mode, mtag in (('cross_page', 'cp'), ('same_page', 'sp')):
        for conf, ctag in (('ctx_shared_native', 'nat'), ('ctx_shared_aux_off', 'aux'), ('ctx_shared_capnet_off', 'off')):
            r = s_map.get((mode, conf, L))
            if r and r['n_valid'] > 0:
                row[f'{mtag}_{ctag}_n'] = f"{r['n_valid']}/{r['n_total']}"
                row[f'{mtag}_{ctag}_miss%'] = f"{r['miss_rate_pct']:.1f}%"
                row[f'{mtag}_{ctag}_med'] = f"{r['median_lat']:.0f}"
            else:
                row[f'{mtag}_{ctag}_n'] = f"0/{r['n_total']}" if r else 'N/A'
                row[f'{mtag}_{ctag}_miss%'] = 'N/A'
                row[f'{mtag}_{ctag}_med'] = 'N/A'
    pivot_rows.append(row)

md = [
    '# Phase 7 同核跨地址空间 最小访存粒度扫描（`L = 0..64` Loads）实验报告', '',
    '## 1. 跨页（`cross_page`）vs 同页（`same_page`）粒度相变总表', '',
    md_table(pivot_rows), '',
    '## 2. Same-VA Disjoint-PA 与切换边界核验', '',
    f"- Same-VA Disjoint-PA 通过数：**{sum(1 for r in asid_proofs if r['same_va'] and r['disjoint_pa'])}/{len(asid_proofs)}**", '',
    md_table(ctx_audit), '',
]
(R / 'analysis_granularity.md').write_text('\n'.join(md), encoding='utf-8')
print('GRANULARITY_ANALYSIS_DONE trials=', len(trials), 'summary=', len(summary))
