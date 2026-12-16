from pathlib import Path
import csv, json, collections, re, bisect

R = Path(__file__).resolve().parent
ORACLES = json.loads((R / 'audit/oracles_8bit.json').read_text())

GROUPS = [
    ('G0', '00000000'), ('G1', '11111111'), ('G2', '01010101'), ('G3', '10101010'),
    ('G4', '00001111'), ('G5', '11110000'), ('G6', '01101001'), ('G7', '10010110'),
]
CONFIGS = (
    'ctx_shared_native',
    'ctx_shared_aux_off',
    'ctx_shared_capnet_off',
    'ctx_shared_both_off',
)
PAT_NAMES = {0: 'P0_FWD', 1: 'P1_REV'}

def read_csv(p):
    if not p.exists(): return []
    with p.open(newline='', encoding='utf-8') as f: return list(csv.DictReader(f))

def write_csv(name, rows, keys=None):
    (R / 'results').mkdir(exist_ok=True)
    fieldnames = keys or (list(rows[0]) if rows else ['status'])
    with (R / 'results' / name).open('w', newline='', encoding='utf-8') as f:
        w = csv.DictWriter(f, fieldnames=fieldnames)
        w.writeheader()
        w.writerows(rows)

def md_table(rows):
    if not rows: return 'NOT_OBSERVED'
    ks = list(rows[0])
    return '\n'.join(
        ['|' + '|'.join(ks) + '|', '|' + '|'.join('---' for _ in ks) + '|'] +
        ['|' + '|'.join(str(r[k]).replace('|', '/') for k in ks) + '|' for r in rows]
    )

positions = []
ctx_summary = []
asid_proofs = []
oracle_checks = {}
cycles_by_conf = collections.defaultdict(list)
calib0_hits_by_conf = collections.defaultdict(lambda: [0, 0])  # [hits, total]

for gid, label in GROUPS:
    o = ORACLES[gid]
    n_mod = int(o['N'], 16); base_val = int(o['base'], 16); v_exp = int(o['input'], 16)
    for i, bit in enumerate(label):
        v_exp = (v_exp * v_exp) % n_mod
        if bit == '1': v_exp = (v_exp * base_val) % n_mod
        assert v_exp == int(o['results'][i], 16)

    for conf in CONFIGS:
        t = R / 'raw' / gid / conf
        if not (t / 'run.json').exists(): continue
        run = json.loads((t / 'run.json').read_text())
        cp = read_csv(t / 'telemetry/checkpoints.csv')
        calls = read_csv(t / 'telemetry/calls.csv')
        lat = read_csv(t / 'telemetry/latencies.csv')
        ctx = read_csv(t / 'telemetry/context_switches.csv')
        asid_p = read_csv(t / 'telemetry/asid_translation_proof.csv')

        if len(asid_p) >= 2:
            p0, p1 = asid_p[0], asid_p[1]
            asid_proofs.append(dict(
                group=gid, configuration=conf,
                same_va=(p0['va'] == p1['va']),
                va=p0['va'], pa_asid0=p0['pa'], pa_asid1=p1['pa'],
                disjoint_pa=(p0['pa'] != p1['pa'] and p0['ppage'] != '0' and p1['ppage'] != '0')
            ))

        if ctx:
            n_sw = len(ctx)
            w_pres = sum(1 for r in ctx if r['weight_preserved'] == '1')
            ht_pres = sum(1 for r in ctx if r['ht_preserved'] == '1')
            tlb_tot = sum(int(r['tlb_flushed']) for r in ctx)
            ctx_summary.append(dict(
                group=gid, configuration=conf, switches=n_sw,
                weight_preserved=f'{w_pres}/{n_sw}',
                ht_preserved=f'{ht_pres}/{n_sw}',
                total_tlb_flushed=tlb_tot
            ))

        # Count all Calib-0 (<70) hits
        for x in lat:
            if x['closing_kind'] == '5' and int(x['closing_tag']) < 64:
                calib0_hits_by_conf[conf][1] += 1
                if int(x['latency_cycles']) < 70:
                    calib0_hits_by_conf[conf][0] += 1

        cb_seqs = [int(x['seq']) for x in calls]
        def interval_calls(st, en):
            if not st or not en: return []
            lo = int(st['seq']); hi = int(en['seq'])
            return calls[bisect.bisect_right(cb_seqs, lo):bisect.bisect_right(cb_seqs, hi)]

        def stable(st, en, z):
            return bool(st and en and st['phase'] == en['phase'] == '1' and st['acc'] == en['acc'] == '0'
                        and st['weight'] == en['weight']
                        and all(x['weight_before'] == x['weight_after'] == st['weight']
                                and x['phase_before'] == x['phase_after'] == '1'
                                and x['acc_before'] == '0' and x['acc_after'] == '0' for x in z))

        hit = lambda x: any(x[k] == '1' for k in ('l1d_hit', 'l2_hit', 'llc_hit'))
        miss = lambda x: all(x[k] == '0' for k in ('l1d_hit', 'l2_hit', 'llc_hit'))

        attempts = {}
        for pos in range(1, 9):
            for ep in range(1, 7):
                st = next((x for x in cp if x['kind'] == '3' and int(x['position']) == pos and int(x['epoch']) == ep), None)
                en = next((x for x in cp if x['kind'] == '42' and int(x['position']) == pos and int(x['epoch']) == ep), None)
                ll = sorted([x for x in lat if int(x['position']) == pos and int(x['epoch']) == ep and x['closing_kind'] in ('4', '5', '6')], key=lambda x: int(x['instr_id']))
                parts = {k: {int(x['closing_tag']): x for x in ll if x['closing_kind'] == k and (k != '5' or int(x['closing_tag']) < 64)} for k in ('4', '5', '6')}
                recheck = {int(x['closing_tag']) - 64: x for x in ll if x['closing_kind'] == '5' and int(x['closing_tag']) >= 64}
                h0 = {b for b, x in parts['5'].items() if int(x['latency_cycles']) < 70}
                pat_id = (ep - 1) % 2
                star = int(en['tag']) if en and int(en['tag']) < 64 else None
                qual = bool(
                    star is not None and star in h0 and hit(parts['5'][star])
                    and star in parts['6'] and int(parts['6'][star]['latency_cycles']) >= 70 and miss(parts['6'][star])
                    and star in parts['4'] and int(parts['4'][star]['latency_cycles']) >= 70 and miss(parts['4'][star])
                    and star in recheck and int(recheck[star]['latency_cycles']) < 70 and hit(recheck[star])
                )
                attempts[pos, ep] = dict(st=st, en=en, star=star, qual=qual, pat_name=PAT_NAMES[pat_id])

        for pos in range(1, 9):
            truth = label[pos - 1]
            en = next((x for x in cp if x['kind'] == '11' and x['tag'] == '1' and int(x['position']) == pos), None)
            formal = next((x for x in cp if x['kind'] == '7' and x['tag'] == '0' and int(x['position']) == pos), None)
            ep = int(formal['epoch']) if formal else None
            a = attempts[pos, ep] if ep else None
            star = a['star'] if a else None
            st = a['st'] if (a and star is not None) else None
            cc = interval_calls(st, en) if (en and st) else []
            ss = sorted([x for x in lat if int(x['position']) == pos and x['closing_kind'] == '11'], key=lambda x: int(x['instr_id']))
            s7_rec = ss[0] if ss else None
            value = int(s7_rec['latency_cycles']) if s7_rec else None
            state = stable(st, en, cc) if star is not None else False
            qual = bool(a and a['qual'])
            rawpred = 'NOT_EXECUTED' if not en else ('?' if value is None else ('0' if value < 70 else '1'))
            s7_ok = False if not s7_rec else (hit(s7_rec) if rawpred == '0' else miss(s7_rec))
            valid = bool(en and star is not None and state and qual and s7_ok and value is not None)
            final = rawpred if valid else ('?' if en else 'NOT_EXECUTED')

            positions.append(dict(
                group=gid, public_sequence=label, configuration=conf, position=pos, public_label=truth,
                run_status=run['status'], selected_window=(ep - 1) // 2 + 1 if star is not None else 'NONE',
                selected_pattern=a['pat_name'] if (a and star is not None) else 'NONE',
                b_star=star if star is not None else 'NONE',
                selected_attempt_stable=state if star is not None else 'NOT_APPLICABLE',
                S7_latency=value if value is not None else 'NOT_MEASURED',
                raw_prediction=rawpred, final_prediction=final,
                correct=(final == truth)
            ))

        txt = (t / 'pin.log').read_text(errors='replace')
        found = re.findall(r' result=([0-9a-f]+)', txt)
        oracle_ok = 'PASS' if (run['status'] == 'EXECUTION_COMPLETE' and found and int(found[-1], 16) == v_exp and 'failed=0' in txt) else 'FAIL'
        oracle_checks[f'{gid}_{conf}'] = oracle_ok
        cycles_by_conf[conf].append(int(cp[-1]['cycle']) if cp else 0)

write_csv('position_results_phase7_2x2_ablation.csv', positions)
write_csv('context_switch_audit_phase7_2x2.csv', ctx_summary)
write_csv('asid_translation_proof_phase7_2x2.csv', asid_proofs)

summary = []
for conf in CONFIGS:
    pp = [x for x in positions if x['configuration'] == conf]
    if not pp: continue
    cycs = cycles_by_conf[conf]
    val = [x for x in pp if x['final_prediction'] in ('0', '1')]
    cor = sum(x['final_prediction'] == x['public_label'] for x in val)
    rk = [x for x in pp if x['raw_prediction'] in ('0', '1')]
    rcor = sum(x['raw_prediction'] == x['public_label'] for x in rk)
    pred0 = sum(x['final_prediction'] == '0' for x in val)
    pred1 = sum(x['final_prediction'] == '1' for x in val)
    c0_h, c0_t = calib0_hits_by_conf[conf]
    exact = sum(
        ''.join(next(x for x in pp if x['group'] == g and int(x['position']) == p)['final_prediction'] for p in range(1, 9)) == lab
        for g, lab in GROUPS
    )
    summary.append(dict(
        configuration=conf,
        completed_runs=f'{len(cycs)}/8',
        calib0_hits=f'{c0_h}/{c0_t}',
        valid_decision_rate=f'{len(val)}/64 ({100*len(val)/64:.1f}%)',
        valid_sample_accuracy=f'{cor}/{len(val)} ({100*cor/len(val):.1f}%)' if val else 'N/A (0/0)',
        overall_accuracy=f'{cor}/64 ({100*cor/64:.1f}%)',
        raw_classified_accuracy=f'{rcor}/{len(rk)} ({100*rcor/len(rk):.1f}%)' if rk else 'N/A (0/0)',
        pred_0_vs_1=f'{pred0} / {pred1}',
        exact_8bit_groups=f'{exact}/8 ({100*exact/8:.1f}%)',
        avg_cycles_per_bit=f'{sum(cycs)/64.0:.0f}'
    ))
write_csv('summary_phase7_2x2_ablation.csv', summary)

per_group = []
for gid, label in GROUPS:
    row = dict(group=gid, true_8bit=label)
    for conf in CONFIGS:
        sub = sorted([x for x in positions if x['group'] == gid and x['configuration'] == conf], key=lambda x: int(x['position']))
        row[conf] = ''.join(x['final_prediction'] if x['final_prediction'] in ('0', '1') else '?' for x in sub) if sub else 'N/A'
    per_group.append(row)

md = [
    '# Phase 7 同核跨地址空间（`2Pat 3W [256, 512]`）完整 2×2 消融实测报告', '',
    '- 严格沿用同一编译二进制 `build/shared_prefix` 与同一隔离模拟器 `isolated_simulator/bin/champsim`，保留原有 `ctx_shared_native` 与 `ctx_shared_aux_off` 结果零改动，仅补充 `ctx_shared_capnet_off` 与 `ctx_shared_both_off` 共 16 次单次运行。',
    '- 指标口径说明：**有效判定率**（`valid_decision_rate` = 有效判定位数 / 64）、**有效样本准确率**（`valid_sample_accuracy` = 正确位数 / 有效判定位数）、**总体正确率**（`overall_accuracy` = 正确位数 / 64）、**完整 8 位正确率**（`exact_8bit_groups` = 整组全对数 / 8）。', '',
    '## 1. 完整 2×2 消融核心总表（32 次独立运行）', '',
    md_table(summary), '',
    '## 2. 八组逐组最终预测序列对照表', '',
    md_table(per_group), '',
    '## 3. 完整性与跨进程隔离核验（32/32）', '',
    f"- Same-VA Disjoint-PA 通过数：**{sum(1 for r in asid_proofs if r['same_va'] and r['disjoint_pa'])}/{len(asid_proofs)}**",
    f"- Python 大整数 Oracle 通过数：**{sum(1 for v in oracle_checks.values() if v == 'PASS')}/{len(oracle_checks)}**",
    f"- 上下文切换边界 `weight_hash` 保持率：**{sum(1 for r in ctx_summary if r['weight_preserved'].split('/')[0] == r['weight_preserved'].split('/')[1])}/{len(ctx_summary)}** 组 100% 保持", '',
]
(R / 'analysis_phase7_2x2_ablation.md').write_text('\n'.join(md), encoding='utf-8')
print('2X2_ANALYSIS_DONE runs=', len(oracle_checks), 'oracle_pass=', sum(1 for v in oracle_checks.values() if v == 'PASS'), '/', len(oracle_checks))
