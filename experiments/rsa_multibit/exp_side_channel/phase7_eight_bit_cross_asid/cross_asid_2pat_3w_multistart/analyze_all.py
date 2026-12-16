from pathlib import Path
import csv, json, collections, re, bisect

R = Path(__file__).resolve().parent
P7 = R.parent
RUN1_BASE = P7 / 'cross_asid_2pat_3w'
ORACLES = json.loads((R / 'audit/oracles_8bit.json').read_text())

GROUPS = [
    ('G0', '00000000'), ('G1', '11111111'), ('G2', '01010101'), ('G3', '10101010'),
    ('G4', '00001111'), ('G5', '11110000'), ('G6', '01101001'), ('G7', '10010110'),
]
CONFIGS = ('ctx_shared_native', 'ctx_shared_aux_off')
PAT_NAMES = {0: 'P0_FWD', 1: 'P1_REV'}
RUNS = [
    (1, 'run1_baseline_0p', RUN1_BASE / 'raw'),
    (2, 'run2_shift256p',   R / 'raw' / 'run2_shift256'),
    (3, 'run3_shift640p',   R / 'raw' / 'run3_shift640'),
    (4, 'run4_shift832p',   R / 'raw' / 'run4_shift832'),
]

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
start_states = []
ctx_summary = []
asid_proofs = []
oracle_checks = {}
cycles_by_run_conf = collections.defaultdict(list)

for run_idx, run_name, raw_root in RUNS:
    for gid, label in GROUPS:
        o = ORACLES[gid]
        n_mod = int(o['N'], 16); base_val = int(o['base'], 16); v_exp = int(o['input'], 16)
        for i, bit in enumerate(label):
            v_exp = (v_exp * v_exp) % n_mod
            if bit == '1': v_exp = (v_exp * base_val) % n_mod
            assert v_exp == int(o['results'][i], 16)

        for conf in CONFIGS:
            t = raw_root / gid / conf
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
                    run=run_name, group=gid, configuration=conf,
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
                    run=run_name, group=gid, configuration=conf, switches=n_sw,
                    weight_preserved=f'{w_pres}/{n_sw}',
                    ht_preserved=f'{ht_pres}/{n_sw}',
                    total_tlb_flushed=tlb_tot
                ))

            # Record P1 S2 entry state (kind=3, position=1, epoch=1) to verify distinct starting states
            p1_s2 = next((x for x in cp if x['kind'] == '3' and int(x['position']) == 1 and int(x['epoch']) == 1), None)
            if p1_s2:
                start_states.append(dict(
                    run=run_name, group=gid, configuration=conf,
                    p1_s2_cycle=p1_s2['cycle'], p1_s2_phase=p1_s2['phase'],
                    p1_s2_counter=p1_s2['counter'], p1_s2_weight=p1_s2['weight']
                ))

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
                    run_idx=run_idx, run=run_name, group=gid, public_sequence=label,
                    configuration=conf, position=pos, public_label=truth,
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
            oracle_checks[f'{run_name}_{gid}_{conf}'] = oracle_ok
            cycles_by_run_conf[(run_idx, conf)].append(int(cp[-1]['cycle']) if cp else 0)

write_csv('position_results_p7_multistart.csv', positions)
write_csv('start_states_p7_multistart.csv', start_states)
write_csv('context_switch_audit_p7_multistart.csv', ctx_summary)
write_csv('asid_translation_proof_p7_multistart.csv', asid_proofs)

# Build single-run and cumulative union summaries
summary = []
union_rows = []
pos_map = {(r['run_idx'], r['configuration'], r['group'], r['position']): r for r in positions}

for conf in CONFIGS:
    # Single runs
    for run_idx, run_name, _ in RUNS:
        pp = [r for r in positions if r['configuration'] == conf and r['run_idx'] == run_idx]
        val = [x for x in pp if x['final_prediction'] in ('0', '1')]
        cor = sum(x['final_prediction'] == x['public_label'] for x in val)
        rk = [x for x in pp if x['raw_prediction'] in ('0', '1')]
        rcor = sum(x['raw_prediction'] == x['public_label'] for x in rk)
        exact = sum(
            ''.join(pos_map[(run_idx, conf, g, p)]['final_prediction'] for p in range(1, 9)) == lab
            for g, lab in GROUPS if all((run_idx, conf, g, p) in pos_map for p in range(1, 9))
        )
        cycs = cycles_by_run_conf[(run_idx, conf)]
        summary.append(dict(
            mode=f'Single_Run_{run_idx} ({run_name})',
            configuration=conf,
            valid_coverage=f'{len(val)}/64 ({100*len(val)/64:.1f}%)',
            valid_accuracy=f'{cor}/{len(val)} ({100*cor/len(val):.1f}%)' if val else 'N/A',
            conservative_accuracy=f'{cor}/64 ({100*cor/64:.1f}%)',
            raw_classified_accuracy=f'{rcor}/{len(rk)} ({100*rcor/len(rk):.1f}%)' if rk else 'N/A',
            conflicts=0,
            exact_8bit_groups=f'{exact}/8 ({100*exact/8:.1f}%)',
            avg_cycles_per_bit=f'{sum(cycs)/64.0:.0f}' if cycs else 'N/A'
        ))

    # Cumulative unions (Unanimous / strict veto) + Majority Vote (ties abstain)
    union_specs = [
        ('Union_1..1_Runs', (1,), 'unanimous'),
        ('Union_1..2_Runs', (1, 2), 'unanimous'),
        ('Union_1..3_Runs', (1, 2, 3), 'unanimous'),
        ('Union_1..4_Runs', (1, 2, 3, 4), 'unanimous'),
        ('Union_R1_R2_R4 (3-Inf)', (1, 2, 4), 'unanimous'),
        ('MajorityVote_1..3_Runs', (1, 2, 3), 'majority'),
        ('MajorityVote_1..4_Runs', (1, 2, 3, 4), 'majority'),
        ('MajorityVote_R1_R2_R4 (3-Inf)', (1, 2, 4), 'majority'),
    ]
    for mode_name, run_ids, rule in union_specs:
        val_cnt = 0; cor_cnt = 0; conf_cnt = 0; exact_cnt = 0
        for g, lab in GROUPS:
            seq = []
            for p in range(1, 9):
                preds = [pos_map[(ri, conf, g, p)]['final_prediction'] for ri in run_ids if (ri, conf, g, p) in pos_map]
                c0 = sum(1 for x in preds if x == '0')
                c1 = sum(1 for x in preds if x == '1')
                if rule == 'unanimous':
                    if c0 > 0 and c1 == 0:
                        u = '0'; val_cnt += 1
                    elif c1 > 0 and c0 == 0:
                        u = '1'; val_cnt += 1
                    elif c0 > 0 and c1 > 0:
                        u = '?'; conf_cnt += 1
                    else:
                        u = '?'
                else:  # majority vote (strictly > wins; tie abstains as '?')
                    if c0 > c1:
                        u = '0'; val_cnt += 1
                    elif c1 > c0:
                        u = '1'; val_cnt += 1
                    elif c0 > 0 and c0 == c1:
                        u = '?'; conf_cnt += 1
                    else:
                        u = '?'
                if u in ('0', '1') and u == lab[p - 1]:
                    cor_cnt += 1
                seq.append(u)
                if mode_name == 'Union_1..4_Runs':
                    union_rows.append(dict(
                        configuration=conf, group=g, position=p, public_label=lab[p - 1],
                        r1=preds[0] if len(preds) > 0 else 'N/A',
                        r2=preds[1] if len(preds) > 1 else 'N/A',
                        r3=preds[2] if len(preds) > 2 else 'N/A',
                        r4=preds[3] if len(preds) > 3 else 'N/A',
                        unanimous_1_4=u,
                        majority_1_4=('0' if c0 > c1 else ('1' if c1 > c0 else '?')),
                        votes_0_vs_1=f'{c0}:{c1}',
                        unanimous_correct=(u == lab[p - 1]),
                        majority_correct=(('0' if c0 > c1 else ('1' if c1 > c0 else '?')) == lab[p - 1]),
                    ))
            if ''.join(seq) == lab:
                exact_cnt += 1
        summary.append(dict(
            mode=mode_name,
            configuration=conf,
            valid_coverage=f'{val_cnt}/64 ({100*val_cnt/64:.1f}%)',
            valid_accuracy=f'{cor_cnt}/{val_cnt} ({100*cor_cnt/val_cnt:.1f}%)' if val_cnt else 'N/A',
            conservative_accuracy=f'{cor_cnt}/64 ({100*cor_cnt/64:.1f}%)',
            raw_classified_accuracy='N/A',
            conflicts=conf_cnt,
            exact_8bit_groups=f'{exact_cnt}/8 ({100*exact_cnt/8:.1f}%)',
            avg_cycles_per_bit='N/A'
        ))

write_csv('summary_p7_multistart.csv', summary)
write_csv('union_results_p7_multistart.csv', union_rows)

# Per-group sequence table
per_group = []
for g, lab in GROUPS:
    row = dict(group=g, true_8bit=lab)
    for conf, tag in (('ctx_shared_native', 'nat'), ('ctx_shared_aux_off', 'aux')):
        for ri in (1, 2, 3, 4):
            row[f'{tag}_r{ri}'] = ''.join(pos_map[(ri, conf, g, p)]['final_prediction'] if (ri, conf, g, p) in pos_map and pos_map[(ri, conf, g, p)]['final_prediction'] in ('0', '1') else '?' for p in range(1, 9))
        for uname, rids, rule in (('u4', (1, 2, 3, 4), 'unanimous'), ('mv4', (1, 2, 3, 4), 'majority'), ('mv124', (1, 2, 4), 'majority')):
            s = []
            for p in range(1, 9):
                preds = [pos_map[(ri, conf, g, p)]['final_prediction'] for ri in rids if (ri, conf, g, p) in pos_map]
                c0 = sum(1 for x in preds if x == '0'); c1 = sum(1 for x in preds if x == '1')
                if rule == 'unanimous':
                    s.append('0' if (c0 > 0 and c1 == 0) else ('1' if (c1 > 0 and c0 == 0) else '?'))
                else:
                    s.append('0' if c0 > c1 else ('1' if c1 > c0 else '?'))
            row[f'{tag}_{uname}'] = ''.join(s)
    per_group.append(row)

# Distinct starting-state check (G0 representative)
g0_starts = [r for r in start_states if r['group'] == 'G0']

md = [
    '# Phase 7 同核跨地址空间 `2Pat 3W ([256, 512])` 独立多起始状态（4-Start）并集聚合报告', '',
    '- **Run 1 (`run1_baseline_0p`)**：直接复用只读 `cross_asid_2pat_3w` 原版结果（0 页背景偏移）。',
    '- **Run 2 (`run2_shift256p`)**：独立进程启动，进入 Victim 前在 ASID 0 执行 `256` 页纯中性 `reverse10` 背景访存。',
    '- **Run 3 (`run3_shift640p`)**：独立进程启动，进入 Victim 前在 ASID 0 执行 `640` 页纯中性 `reverse10` 背景访存。',
    '- **Run 4 (`run4_shift832p`)**：独立进程启动，进入 Victim 前在 ASID 0 执行 `832` 页纯中性 `reverse10` 背景访存。', '',
    '## 1. 单次（`Run 1 / 2 / 3 / 4`）与累计保守并集（`Union 1..1 / 1..2 / 1..3 / 1..4` & `R1+R2+R4`）核心总表', '',
    md_table(summary), '',
    '## 2. 起始状态多样性验证（以 `G0` P1 S2 入口为例）', '',
    md_table(g0_starts), '',
    '## 3. 8 组逐组单次与并集预测序列对照表', '',
    md_table(per_group), '',
    '## 4. 完整性与跨进程隔离核验', '',
    f"- Same-VA Disjoint-PA 通过数：**{sum(1 for r in asid_proofs if r['same_va'] and r['disjoint_pa'])}/{len(asid_proofs)}**",
    f"- Python 大整数 Oracle 通过数：**{sum(1 for v in oracle_checks.values() if v == 'PASS')}/{len(oracle_checks)}**",
    f"- 上下文切换边界 `weight_hash` 保持率：**{sum(1 for r in ctx_summary if r['weight_preserved'].split('/')[0] == r['weight_preserved'].split('/')[1])}/{len(ctx_summary)}** 组 100% 保持", '',
]
(R / 'analysis_p7_multistart.md').write_text('\n'.join(md), encoding='utf-8')
print('ANALYSIS_DONE', len(positions), 'oracle_pass=', sum(1 for v in oracle_checks.values() if v == 'PASS'), '/', len(oracle_checks))
