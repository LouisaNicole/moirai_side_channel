from pathlib import Path
import csv, json, math, statistics

R = Path(__file__).resolve().parent
FREQ_HZ = 4.0e9  # 4.0 GHz reference clock for kbps conversion
N_BITS = 512

BASE_RUNS = [
    'noise0_native', 'noise0_aux_off', 'noise0_capnet_off', 'noise0_both_off',
    'noise5_native', 'noise10_native', 'noise20_native', 'noise30_native', 'noise40_native',
]
EXTRA_RUNS = [
    f'noise{p}_native_s{s}'
    for s in (1, 2)
    for p in (0, 10, 20, 30, 40)
]
RUN_ORDER = BASE_RUNS + EXTRA_RUNS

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

def h2(p: float) -> float:
    if p <= 0.0 or p >= 1.0:
        return 0.0
    return -p * math.log2(p) - (1.0 - p) * math.log2(1.0 - p)

def asymmetric_mutual_info(p10: float, p01: float) -> float:
    """
    Exact empirical mutual information I(X; Y) in bits/symbol for a general Binary Asymmetric Channel
    under uniform input P(X=0)=P(X=1)=0.5.
    """
    py1 = 0.5 * p10 + 0.5 * (1.0 - p01)
    mi = h2(py1) - 0.5 * h2(p10) - 0.5 * h2(p01)
    return max(0.0, mi)

bit_rows = []
summary_rows = []
asid_proofs = []

for run_id in RUN_ORDER:
    t = R / 'raw' / run_id
    if not (t / 'run.json').exists(): continue
    run = json.loads((t / 'run.json').read_text())
    if run.get('status') != 'EXECUTION_COMPLETE': continue
    seed = int(run.get('seed', 0))
    cp = read_csv(t / 'telemetry/checkpoints.csv')
    lat = read_csv(t / 'telemetry/latencies.csv')
    asid_p = read_csv(t / 'telemetry/asid_translation_proof.csv')

    if len(asid_p) >= 2:
        p0, p1 = asid_p[0], asid_p[1]
        asid_proofs.append(dict(
            run_id=run_id,
            same_va=(p0['va'] == p1['va']),
            disjoint_pa=(p0['pa'] != p1['pa'] and p0['ppage'] != '0' and p1['ppage'] != '0')
        ))

    prep_beg = next((x for x in cp if x['kind'] == '19'), None)
    prep_end = next((x for x in cp if x['kind'] == '20'), None)
    s1_map = {int(x['epoch']): x for x in cp if x['kind'] == '1' and int(x['position']) == 1}
    s3_map = {int(x['epoch']): x for x in cp if x['kind'] == '7' and x['tag'] == '0' and int(x['position']) == 1}
    s7_map = {int(x['epoch']): x for x in cp if x['kind'] == '11' and x['tag'] == '1' and int(x['position']) == 1}
    lat_map = {int(x['epoch']): x for x in lat if x['closing_kind'] == '11' and int(x['position']) == 1}

    per_bit_cycles = []
    n_bits = 0; n0 = 0; n1 = 0; n_correct = 0; n_err_0to1 = 0; n_err_1to0 = 0; n_noise_hits = 0
    for k in range(1, N_BITS + 1):
        s1 = s1_map.get(k); s3 = s3_map.get(k); s7 = s7_map.get(k); lr = lat_map.get(k)
        if not lr or not s1: continue
        meta = int(s1['tag'])
        locked = (meta >> 10) & 1
        tx_bit = (meta >> 9) & 1
        n_hit = (meta >> 8) & 1
        lval = int(lr['latency_cycles'])
        rx_bit = 1 if lval >= 70 else 0
        cyc = (int(s7['cycle']) - int(s3['cycle'])) if (s3 and s7) else 0
        if cyc > 0: per_bit_cycles.append(cyc)
        n_bits += 1
        if tx_bit == 0: n0 += 1
        else: n1 += 1
        n_noise_hits += n_hit
        if rx_bit == tx_bit:
            n_correct += 1
        elif tx_bit == 0 and rx_bit == 1:
            n_err_0to1 += 1
        else:
            n_err_1to0 += 1
        bit_rows.append(dict(
            run_id=run_id, seed=seed, noise_pct=run['noise_pct'],
            capnet_on=run['capnet_on'], aux_on=run['aux_on'],
            bit_idx=k, locked=locked, tx_bit=tx_bit, rx_bit=rx_bit,
            noise_hit=n_hit, latency_cycles=lval, bit_cycles=cyc,
            correct=int(rx_bit == tx_bit)
        ))

    ber = (n_bits - n_correct) / n_bits if n_bits else 1.0
    p10 = n_err_0to1 / n0 if n0 else 1.0
    p01 = n_err_1to0 / n1 if n1 else 1.0
    mi_bits = asymmetric_mutual_info(p10, p01)
    avg_burst_cyc = statistics.mean(per_bit_cycles) if per_bit_cycles else 0.0
    burst_kbps = (FREQ_HZ / avg_burst_cyc) / 1000.0 if avg_burst_cyc > 0 else 0.0
    sustained_cyc = (int(prep_end['cycle']) - int(prep_beg['cycle'])) if (prep_beg and prep_end) else 0
    sustained_kbps = (n_bits * FREQ_HZ / sustained_cyc) / 1000.0 if sustained_cyc > 0 else 0.0

    summary_rows.append(dict(
        run_id=run_id,
        seed=seed,
        noise_pct=run['noise_pct'],
        capnet_on=run['capnet_on'],
        aux_on=run['aux_on'],
        bits=n_bits,
        noise_events=n_noise_hits,
        correct=n_correct,
        err_0to1=n_err_0to1,
        err_1to0=n_err_1to0,
        fpr_0to1_pct=round(100.0 * p10, 2),
        fnr_1to0_pct=round(100.0 * p01, 2),
        ber_pct=round(100.0 * ber, 2),
        mi_bits_per_sym=round(mi_bits, 4),
        avg_burst_cyc_per_bit=round(avg_burst_cyc, 1),
        burst_raw_kbps=round(burst_kbps, 2),
        burst_mi_rate_kbps=round(burst_kbps * mi_bits, 2),
        sustained_cyc_total=sustained_cyc,
        sustained_raw_kbps=round(sustained_kbps, 2),
        sustained_mi_rate_kbps=round(sustained_kbps * mi_bits, 2),
    ))

write_csv('covert_bits.csv', bit_rows)
write_csv('covert_summary.csv', summary_rows)

# Aggregate 3-seed native statistics per noise level (0, 10, 20, 30, 40%)
multiseed_rows = []
for p in (0, 10, 20, 30, 40):
    sub = [r for r in summary_rows if r['capnet_on'] == 1 and r['aux_on'] == 1 and r['noise_pct'] == p]
    if not sub: continue
    n_runs = len(sub)
    tot_bits = sum(r['bits'] for r in sub)
    tot_cor = sum(r['correct'] for r in sub)
    tot_e01 = sum(r['err_0to1'] for r in sub)
    tot_e10 = sum(r['err_1to0'] for r in sub)
    pooled_p10 = tot_e01 / (tot_bits / 2.0)
    pooled_p01 = tot_e10 / (tot_bits / 2.0)
    pooled_mi = asymmetric_mutual_info(pooled_p10, pooled_p01)

    bers = [r['ber_pct'] for r in sub]
    mis = [r['mi_bits_per_sym'] for r in sub]
    bmis = [r['burst_mi_rate_kbps'] for r in sub]
    smis = [r['sustained_mi_rate_kbps'] for r in sub]
    sraws = [r['sustained_raw_kbps'] for r in sub]

    multiseed_rows.append(dict(
        noise_pct=p,
        n_seeds=n_runs,
        total_bits=tot_bits,
        pooled_ber_pct=round(100.0 * (tot_bits - tot_cor) / tot_bits, 2),
        ber_mean_pct=round(statistics.mean(bers), 2),
        ber_std_pct=round(statistics.stdev(bers), 2) if n_runs > 1 else 0.0,
        pooled_mi_bits=round(pooled_mi, 4),
        mi_mean_bits=round(statistics.mean(mis), 4),
        mi_std_bits=round(statistics.stdev(mis), 4) if n_runs > 1 else 0.0,
        burst_mi_mean_kbps=round(statistics.mean(bmis), 2),
        burst_mi_std_kbps=round(statistics.stdev(bmis), 2) if n_runs > 1 else 0.0,
        sustained_raw_mean_kbps=round(statistics.mean(sraws), 2),
        sustained_mi_mean_kbps=round(statistics.mean(smis), 2),
        sustained_mi_std_kbps=round(statistics.stdev(smis), 2) if n_runs > 1 else 0.0,
    ))

write_csv('covert_multiseed_summary.csv', multiseed_rows)

md = [
    '# Phase 7 同核跨地址空间 隐蔽信道（`M* = 12`, `512-bit × 3-Seed`, 精确非对称经验互信息）实验报告', '',
    '- 参考主频：`4.0 GHz`；发送脉冲：`M* = 12` 次跨页冷 Load；帧长：`16` bit / 周期性黑盒 `Recheck` 重锁。',
    '- 信息速率口径：采用一般**二元非对称信道（BAC）经验互信息** $I(X;Y) = H_2(P(Y=1)) - \\frac{1}{2}H_2(p_{1|0}) - \\frac{1}{2}H_2(p_{0|1})$，并明确标注为经验互信息速率估计（不直接等同于理论信道容量或编码后可靠净吞吐量）。',
    f"- Same-VA Disjoint-PA 通过数：**{sum(1 for r in asid_proofs if r['same_va'] and r['disjoint_pa'])}/{len(asid_proofs)}**", '',
    '## 1. 3-Seed 多随机载荷统计泛化汇总（Native，`1,536 bit / 档`，Mean ± Std）', '',
    md_table(multiseed_rows), '',
    '## 2. 全部 19 次独立运行明细（含 2×2 消融与 3-Seed 逐次结果）', '',
    md_table(summary_rows), '',
]
(R / 'analysis_covert_channel.md').write_text('\n'.join(md), encoding='utf-8')
print('COVERT_ANALYSIS_DONE runs=', len(summary_rows), 'bits=', len(bit_rows), 'multiseed=', len(multiseed_rows))
