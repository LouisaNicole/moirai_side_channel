from pathlib import Path
import csv, json, collections, re, bisect

R = Path(__file__).resolve().parent
ORACLES = json.loads((R / 'audit/oracles_8bit.json').read_text())

GROUPS = [
    ('G0', '00000000'), ('G1', '11111111'), ('G2', '01010101'), ('G3', '10101010'),
    ('G4', '00001111'), ('G5', '11110000'), ('G6', '01101001'), ('G7', '10010110'),
]
CONFIGS = ('native', 'aux_off', 'capnet_off', 'both_off')
GRID_FWD = {27, 30, 33, 36, 39}
GRID_REV = {24, 27, 30, 33, 36}
PAT_NAMES = {0: 'P0_FWD', 1: 'P1_REV', 2: 'P2_ALT_FWD', 3: 'P3_ALT_REV'}
PAT_SHORT = {'P0_FWD': '0', 'P1_REV': '1', 'P2_ALT_FWD': '2', 'P3_ALT_REV': '3', 'NONE': '-'}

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

sym = {a[-1]: int(a[0], 16) for line in (R / 'build/shared_prefix.nm.txt').read_text().splitlines() if len(a := line.split()) >= 3}
kp = {sym[f'chase_load_{i:02}']: i for i in range(12)}

positions = []
cal_rows = []
oracle_checks = {}
cycles_by_conf = collections.defaultdict(list)

for gid, label in GROUPS:
    o = ORACLES[gid]
    n_mod = int(o['N'], 16); base_val = int(o['base'], 16); v_exp = int(o['input'], 16)
    for i, bit in enumerate(label):
        v_exp = (v_exp * v_exp) % n_mod
        if bit == '1': v_exp = (v_exp * base_val) % n_mod
        assert v_exp == int(o['results'][i], 16)

    for conf in CONFIGS:
        t = R / 'raw' / gid / conf
        run = json.loads((t / 'run.json').read_text())
        cp = read_csv(t / 'telemetry/checkpoints.csv')
        calls = read_csv(t / 'telemetry/calls.csv')
        lat = read_csv(t / 'telemetry/latencies.csv')

        q = collections.defaultdict(collections.deque)
        for x in calls: q[x['seq'], x['cycle']].append(x)
        cb = []; edc = None
        for x in read_csv(t / 'telemetry/details.csv'):
            p = x['payload'].split(';')
            if x['event'] == 'state_before': edc = None
            elif x['event'] == 'edc': edc = p
            elif x['event'] == 'state_after':
                if not q[x['seq'], x['cycle']]: continue
                c = q[x['seq'], x['cycle']].popleft()
                pc = int(edc[0]) if edc else 0
                cb.append(dict(
                    seq=int(c['seq']), cycle=int(c['cycle']),
                    flush_kernel_ordinal=kp.get(pc, 'NOT_APPLICABLE'),
                    phase_before=c['phase_before'], phase_after=c['phase_after'],
                    weight_before=c['weight_before'], weight_after=c['weight_after'],
                    throttle=(c['acc_before'] == '1' or c['acc_after'] == '1')
                ))
        cb_seqs = [x['seq'] for x in cb]

        def interval(st, en):
            if not st: return []
            lo = int(st['seq'])
            hi = int(en['seq']) if en else (cb_seqs[-1] if cb_seqs else lo)
            return cb[bisect.bisect_right(cb_seqs, lo):bisect.bisect_right(cb_seqs, hi)]

        def frozen(st, en, z):
            return bool(st and en and st['weight'] == en['weight'] and all(x['weight_before'] == x['weight_after'] == st['weight'] for x in z))

        def stable(st, en, z):
            return bool(st and en and st['phase'] == en['phase'] == '1' and st['acc'] == en['acc'] == '0' and frozen(st, en, z) and all(x['phase_before'] == x['phase_after'] == '1' and not x['throttle'] for x in z))

        hit = lambda x: any(x[k] == '1' for k in ('l1d_hit', 'l2_hit', 'llc_hit'))
        miss = lambda x: all(x[k] == '0' for k in ('l1d_hit', 'l2_hit', 'llc_hit'))

        attempts = {}
        for pos in range(1, 9):
            for ep in range(1, 9):
                st = next((x for x in cp if x['kind'] == '3' and int(x['position']) == pos and int(x['epoch']) == ep), None)
                en = next((x for x in cp if x['kind'] == '42' and int(x['position']) == pos and int(x['epoch']) == ep), None)
                ll = sorted([x for x in lat if int(x['position']) == pos and int(x['epoch']) == ep and x['closing_kind'] in ('4', '5', '6')], key=lambda x: int(x['instr_id']))
                parts = {k: {int(x['closing_tag']): x for x in ll if x['closing_kind'] == k and (k != '5' or int(x['closing_tag']) < 64)} for k in ('4', '5', '6')}
                recheck = {int(x['closing_tag']) - 64: x for x in ll if x['closing_kind'] == '5' and int(x['closing_tag']) >= 64}
                h0 = {b for b, x in parts['5'].items() if int(x['latency_cycles']) < 70}
                pat_id = (ep - 1) % 4
                pat_name = PAT_NAMES[pat_id]
                grid_set = GRID_REV if (pat_id & 1) else GRID_FWD
                star = int(en['tag']) if en and int(en['tag']) < 64 else None
                qual = bool(
                    star is not None and star in h0 and hit(parts['5'][star])
                    and star in parts['6'] and int(parts['6'][star]['latency_cycles']) >= 70 and miss(parts['6'][star])
                    and star in parts['4'] and int(parts['4'][star]['latency_cycles']) >= 70 and miss(parts['4'][star])
                    and star in recheck and int(recheck[star]['latency_cycles']) < 70 and hit(recheck[star])
                )
                rc_blk = next(iter(recheck), None)
                rc_lat = int(recheck[rc_blk]['latency_cycles']) if rc_blk is not None else None
                rc_res = 'PASS' if (rc_blk is not None and rc_lat < 70) else 'REJECTED' if rc_blk is not None else 'NOT_EXECUTED'
                astat = 'LOCKED' if star is not None else ('RECHECK_REJECTED' if rc_res == 'REJECTED' else ('H0_EMPTY' if (en and not h0) else ('H0_EXHAUSTED' if en else ('INCOMPLETE' if st else 'NOT_EXECUTED'))))
                attempts[pos, ep] = dict(st=st, en=en, star=star, qual=qual, astat=astat, pat_name=pat_name)
                for x in ll:
                    is_rc = (x['closing_kind'] == '5' and int(x['closing_tag']) >= 64)
                    cal_name = 'Calib-0-Recheck' if is_rc else {'5': 'Calib-0', '6': 'Calib-1', '4': 'Calib-S4'}[x['closing_kind']]
                    blk = int(x['closing_tag']) - 64 if is_rc else int(x['closing_tag'])
                    cal_rows.append(dict(
                        group=gid, public_sequence=label, configuration=conf, position=pos,
                        window=(ep - 1) // 4 + 1, pattern=pat_name, epoch=ep,
                        calibration=cal_name, block=blk, is_grid_block=(blk in grid_set),
                        latency=x['latency_cycles'], latency_hit=int(x['latency_cycles']) < 70,
                        actual_hit=hit(x), three_level_miss=miss(x),
                        L1D=x['l1d_hit'], L2C=x['l2_hit'], LLC=x['llc_hit']
                    ))

        for pos in range(1, 9):
            truth = label[pos - 1]
            en = next((x for x in cp if x['kind'] == '11' and x['tag'] == '1' and int(x['position']) == pos), None)
            formal = next((x for x in cp if x['kind'] == '7' and x['tag'] == '0' and int(x['position']) == pos), None)
            ep = int(formal['epoch']) if formal else None
            a = attempts[pos, ep] if ep else None
            star = a['star'] if a else None
            sel_pat = a['pat_name'] if (a and star is not None) else 'NONE'
            st = a['st'] if (a and star is not None) else None
            cc = interval(st, en) if (en and st) else []
            ss = sorted([x for x in lat if int(x['position']) == pos and x['closing_kind'] == '11'], key=lambda x: int(x['instr_id']))
            s7_rec = ss[0] if ss else None
            value = int(s7_rec['latency_cycles']) if s7_rec else None
            state = stable(st, en, cc) if star is not None else False
            qual = bool(a and a['qual'])
            rawpred = 'NOT_EXECUTED' if not en else ('?' if value is None else ('0' if value < 70 else '1'))
            s7_ok = False if not s7_rec else (hit(s7_rec) if rawpred == '0' else miss(s7_rec))
            valid = bool(en and star is not None and state and qual and s7_ok and value is not None)
            final = rawpred if valid else ('?' if en else 'NOT_EXECUTED')

            if not en:
                fcat = 'RUN_INCOMPLETE_SIMULATOR_CYCLE_GUARD'
                reason = run['error'] or 'S7_NOT_EXECUTED'
            elif star is None:
                fcat = 'WEIGHT_STATE_NOT_SEPARABLE_UNDER_CURRENT_CALIBRATION'
                reason = 'NO_CANDIDATE_AFTER_TWO_WINDOWS'
            else:
                parts_r = []
                if not state: parts_r.append('SELECTED_ATTEMPT_NOT_STABLE')
                if not (qual and s7_ok): parts_r.append('POSTHOC_3L_MISS_FAILED')
                fcat = ';'.join(parts_r) if parts_r else 'NONE'
                reason = fcat

            n_att = sum(attempts[pos, e]['astat'] != 'NOT_EXECUTED' for e in range(1, 9))
            positions.append(dict(
                group=gid, public_sequence=label, configuration=conf, position=pos, public_label=truth,
                run_status=run['status'], execution_status='S7_COMPLETE' if en else 'NOT_EXECUTED',
                S2_attempts=n_att,
                selected_window=(ep - 1) // 4 + 1 if star is not None else 'NONE',
                selected_pattern=sel_pat,
                b_star=star if star is not None else 'NONE',
                S2_phase=st['phase'] if st else 'NOT_APPLICABLE',
                S7_phase=en['phase'] if en else 'NOT_EXECUTED',
                selected_attempt_stable=state if star is not None else 'NOT_APPLICABLE',
                posthoc_3l_eligibility=(qual and s7_ok) if star is not None else 'NOT_APPLICABLE',
                S7_latency=value if value is not None else 'NOT_MEASURED',
                raw_prediction=rawpred, final_prediction=final,
                measurement_valid=valid if en else False,
                failure_category=fcat, invalid_reason=reason
            ))

        oracle_ok = 'NOT_COMPLETE'
        if run['status'] == 'EXECUTION_COMPLETE':
            txt = (t / 'pin.log').read_text()
            found = re.findall(r' result=([0-9a-f]+)', txt)
            oracle_ok = 'PASS' if (found and int(found[-1], 16) == v_exp and cp and cp[-1]['kind'] == '99' and cp[-1]['tag'] == '0' and 'failed=0' in txt) else 'FAIL'
        oracle_checks[f'{gid}_{conf}'] = oracle_ok
        cycles_by_conf[conf].append(int(cp[-1]['cycle']) if cp else 0)

write_csv('position_results_8bit_2w_s3_4pat_ablation4.csv', positions)
write_csv('calibration_results_8bit_2w_s3_4pat_ablation4.csv', cal_rows)

summary_4way = []
for conf in CONFIGS:
    pp = [x for x in positions if x['configuration'] == conf]
    cycs = cycles_by_conf[conf]
    val = [x for x in pp if x['final_prediction'] in ('0', '1')]
    cor = sum(x['final_prediction'] == x['public_label'] for x in val)
    rk = [x for x in pp if x['raw_prediction'] in ('0', '1')]
    rcor = sum(x['raw_prediction'] == x['public_label'] for x in rk)
    locked = sum(x['b_star'] != 'NONE' for x in pp)
    unst = sum('SELECTED_ATTEMPT_NOT_STABLE' in x.get('failure_category', '') for x in pp)
    comp = sum(all(x['run_status'] == 'EXECUTION_COMPLETE' for x in pp if x['group'] == g) for g, _ in GROUPS)
    exact = sum(
        ''.join(next(x for x in pp if x['group'] == g and int(x['position']) == p)['final_prediction'] for p in range(1, 9)) == lab
        for g, lab in GROUPS
    )
    c0_grid = [r for r in cal_rows if r['configuration'] == conf and r['calibration'] == 'Calib-0' and r['is_grid_block']]
    c0_hits = sum(1 for r in c0_grid if r['latency_hit'])
    summary_4way.append(dict(
        configuration=conf,
        capnet_on=1 if conf in ('native', 'aux_off') else 0,
        aux_on=1 if conf in ('native', 'capnet_off') else 0,
        completed_runs=f'{comp}/8',
        calib0_grid_hits=f'{c0_hits}/{len(c0_grid)} ({100*c0_hits/len(c0_grid):.2f}%)' if c0_grid else '0/0',
        s2_locked=f'{locked}/64 ({100*locked/64:.1f}%)',
        valid_coverage=f'{len(val)}/64 ({100*len(val)/64:.1f}%)',
        valid_accuracy=f'{cor}/{len(val)} ({100*cor/len(val):.1f}%)' if val else 'NOT_DEFINED',
        conservative_accuracy=f'{cor}/64 ({100*cor/64:.1f}%)',
        raw_classified_accuracy=f'{rcor}/{len(rk)} ({100*rcor/len(rk):.1f}%)' if rk else 'NOT_DEFINED',
        unstable_positions=unst,
        exact_8bit_groups=f'{exact}/8 ({100*exact/8:.1f}%)',
        total_cycles_range=f'{min(cycs)} ~ {max(cycs)}',
        avg_cycles_per_bit=f'{sum(cycs)/64.0:.0f}'
    ))
write_csv('ablation_4way_summary_4pat.csv', summary_4way)

per_group = []
for gid, label in GROUPS:
    row = dict(group=gid, true_8bit=label)
    for conf in CONFIGS:
        sub = sorted([x for x in positions if x['group'] == gid and x['configuration'] == conf], key=lambda x: int(x['position']))
        row[conf] = ''.join(x['final_prediction'] if x['final_prediction'] in ('0', '1') else '?' for x in sub)
    per_group.append(row)

md = [
    '# Phase 6 八比特 `2W_S3_4Pat` 完整 2×2 组件消融报告（`native` / `aux_off` / `capnet_off` / `both_off`）', '',
    '沿用 `phase6_eight_bit_2w_s3_4pat` 同一构建（`build/shared_prefix`）、同一八组输入（`G0..G7`）、同一搜索预算（2W + 4-Pat + 128p `reverse10`）与同一评分规则，原样保留既有 `native` 与 `aux_off` 结果，新增 `capnet_off` 与 `both_off` 各 8 次单次连续仿真。', '',
    '## 1. 完整 2×2 消融核心总表', '',
    md_table(summary_4way), '',
    '## 2. 八组逐组最终预测序列对照表', '',
    md_table(per_group), '',
    '## 3. 32/32 Python 大整数 Oracle 核验', '',
    '```json',
    json.dumps(dict(
        oracle_pass_count=sum(1 for v in oracle_checks.values() if v == 'PASS'),
        oracle_total=len(oracle_checks),
        oracle_all_pass=all(v == 'PASS' for v in oracle_checks.values()),
        oracle_checks=oracle_checks
    ), indent=2),
    '```'
]
(R / 'analysis_8bit_2w_s3_4pat_ablation4.md').write_text('\n'.join(md) + '\n', encoding='utf-8')
print(json.dumps(dict(
    summary_4way=summary_4way,
    oracle_pass=f"{sum(1 for v in oracle_checks.values() if v == 'PASS')}/{len(oracle_checks)}",
    oracle_all_pass=all(v == 'PASS' for v in oracle_checks.values())
), indent=2, ensure_ascii=False))
