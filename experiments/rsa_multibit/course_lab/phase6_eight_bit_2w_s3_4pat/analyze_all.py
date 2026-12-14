from contextlib import nullcontext
from io import StringIO
from pathlib import Path
from zipfile import ZipFile
import csv, json, collections, re, bisect

R = Path(__file__).resolve().parent
L = R.parent
BASE8 = L / 'phase6_eight_bit'
S3_2W = L / 'phase6_eight_bit_2w_s3'
ORACLES = json.loads((R / 'audit/oracles_8bit.json').read_text())

GROUPS = [
    ('G0', '00000000'), ('G1', '11111111'), ('G2', '01010101'), ('G3', '10101010'),
    ('G4', '00001111'), ('G5', '11110000'), ('G6', '01101001'), ('G7', '10010110'),
]
GRID_FWD = {27, 30, 33, 36, 39}
GRID_REV = {24, 27, 30, 33, 36}
PAT_NAMES = {0: 'P0_FWD', 1: 'P1_REV', 2: 'P2_ALT_FWD', 3: 'P3_ALT_REV'}
PAT_SHORT = {'P0_FWD': '0', 'P1_REV': '1', 'P2_ALT_FWD': '2', 'P3_ALT_REV': '3', 'NONE': '-'}

def read_csv(p):
    if not p.exists(): return []
    with p.open(newline='', encoding='utf-8') as f: return list(csv.DictReader(f))

def read_historical_text(path, archive):
    if path.is_file():
        return path.read_text(encoding='utf-8')
    if archive is not None:
        member = path.relative_to(L).as_posix()
        try:
            return archive.read(member).decode('utf-8')
        except KeyError:
            pass
    raise FileNotFoundError(f'Historical data unavailable for {path}')

def get_cycles(root, conf, archive):
    cycles = []
    for group, _ in GROUPS:
        path = root / 'raw' / group / conf / 'telemetry/checkpoints.csv'
        try:
            checkpoints = list(csv.DictReader(StringIO(read_historical_text(path, archive))))
        except FileNotFoundError:
            break
        if not checkpoints:
            break
        cycles.append(int(checkpoints[-1]['cycle']))
    if len(cycles) == len(GROUPS):
        return cycles
    if root != BASE8:
        raise FileNotFoundError(f'Incomplete historical checkpoints for {root.name}/{conf}')

    report_path = root / 'analysis_8bit.md'
    lines = read_historical_text(report_path, archive).splitlines()
    cycle_column = f'{conf}_cycles'
    for i, line in enumerate(lines):
        if not line.startswith('|group|true_sequence|'):
            continue
        columns = line.strip('|').split('|')
        if cycle_column not in columns:
            continue
        rows = []
        for row in lines[i + 2:]:
            if not row.startswith('|'):
                break
            rows.append(dict(zip(columns, row.strip('|').split('|'), strict=True)))
        if [(row['group'], row['true_sequence']) for row in rows] != GROUPS:
            raise ValueError(f'Unexpected group rows in {report_path}')
        return [int(row[cycle_column]) for row in rows]
    raise ValueError(f'No {cycle_column} table in {report_path}')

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

def why_transition(x):
    c = int(x['counter_before_check']); v = float(x['loss_before_check'])
    if x['phase_before'] == '0':
        return 'TRAIN_TIMEOUT' if c > 2048 and v >= 0.01 else 'CONVERGENCE_AND_TRAIN_TIMEOUT' if c > 2048 else 'NOT_VERIFIED'
    return 'LOSS_DEGRADED' if c > 8192 and v > 0.5 else 'INFERENCE_TIMEOUT' if c > 131072 else 'NOT_VERIFIED'

archive_path = L / 'phase2-5_back.zip'
with (ZipFile(archive_path) if archive_path.is_file() else nullcontext()) as archive:
    base_pos = list(csv.DictReader(StringIO(read_historical_text(BASE8 / 'results/position_results_8bit.csv', archive))))
    s3_pos = list(csv.DictReader(StringIO(read_historical_text(S3_2W / 'results/position_results_8bit_2w_s3.csv', archive))))
    historical_cycles = {
        (root, conf): get_cycles(root, conf, archive)
        for root in (BASE8, S3_2W)
        for conf in ('native', 'aux_off')
    }

sym = {a[-1]: int(a[0], 16) for line in (R / 'build/shared_prefix.nm.txt').read_text().splitlines() if len(a := line.split()) >= 3}
kp = {sym[f'chase_load_{i:02}']: i for i in range(12)}

positions = []
cal_rows = []
events = []
group_summary = []
oracle_checks = {}

for gid, label in GROUPS:
    o = ORACLES[gid]
    n_mod = int(o['N'], 16); base_val = int(o['base'], 16); v_exp = int(o['input'], 16)
    for i, bit in enumerate(label):
        v_exp = (v_exp * v_exp) % n_mod
        if bit == '1': v_exp = (v_exp * base_val) % n_mod
        assert v_exp == int(o['results'][i], 16)

    per_conf_seq = {}
    for conf in ('native', 'aux_off'):
        t = R / 'raw' / gid / conf
        run = json.loads((t / 'run.json').read_text())
        cp = read_csv(t / 'telemetry/checkpoints.csv')
        calls = read_csv(t / 'telemetry/calls.csv')
        lat = read_csv(t / 'telemetry/latencies.csv')
        tr = read_csv(t / 'telemetry/controller_transitions.csv')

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

        flushes_by_pos = collections.defaultdict(list)
        for st in [x for x in cp if x['kind'] == '40']:
            en = next((x for x in cp if x['kind'] == '41' and x['tag'] == st['tag'] and x['position'] == st['position']), None)
            cc = interval(st, en)
            kk = [x for x in cc if x['flush_kernel_ordinal'] != 'NOT_APPLICABLE']
            ev = dict(
                group=gid, public_sequence=label, configuration=conf, record_type='ACTUAL_MICROFLUSH',
                position=st['position'], epoch=0, flush_id=int(st['tag']) >> 8,
                start_seq=st['seq'], end_seq=en['seq'] if en else 'NOT_EXECUTED',
                start_cycle=st['cycle'], end_cycle=en['cycle'] if en else 'NOT_EXECUTED',
                cycles=int(en['cycle']) - int(st['cycle']) if en else 'NOT_VERIFIED',
                pages=128 if en else 'NOT_VERIFIED', actual_kernel_callbacks=len(kk), actual_all_callbacks=len(cc),
                phase_before=st['phase'], counter_before=st['counter'],
                phase_after=en['phase'] if en else 'NOT_EXECUTED', counter_after=en['counter'] if en else 'NOT_EXECUTED',
                weight_before=st['weight'], weight_after=en['weight'] if en else 'NOT_EXECUTED',
                weight_changed=(en is not None and st['weight'] != en['weight']),
                reason='ROUND1_EMPTY_FIXED128_NEUTRAL', status='COMPLETE' if en else 'INCOMPLETE'
            )
            events.append(ev)
            flushes_by_pos[int(st['position'])].append(ev)

        for x in tr:
            events.append(dict(
                group=gid, public_sequence=label, configuration=conf, record_type='ACTUAL_NATIVE_TRANSITION',
                position=x['position'], epoch=x['epoch'], flush_id='NOT_APPLICABLE',
                start_seq=x['seq'], end_seq=x['seq'], start_cycle=x['cycle'], end_cycle=x['cycle'],
                cycles='NOT_APPLICABLE', pages='NOT_APPLICABLE', actual_kernel_callbacks='NOT_APPLICABLE',
                actual_all_callbacks='NOT_APPLICABLE',
                phase_before=x['phase_before'], counter_before=x['counter_before_check'],
                phase_after=x['phase_after'], counter_after=x['counter_after'],
                weight_before=x['weight_before'], weight_after=x['weight_after'],
                weight_changed=(x['weight_before'] != x['weight_after']),
                reason=why_transition(x), status='OBSERVED'
            ))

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

            s2_entry_st = attempts[pos, 1]['st']
            n_att = sum(attempts[pos, e]['astat'] != 'NOT_EXECUTED' for e in range(1, 9))
            positions.append(dict(
                group=gid, public_sequence=label, configuration=conf, position=pos, public_label=truth,
                run_status=run['status'], execution_status='S7_COMPLETE' if en else 'NOT_EXECUTED',
                S2_attempts=n_att,
                entry_weight_hash=s2_entry_st['weight'] if s2_entry_st else 'NOT_EXECUTED',
                microflush_executed=len(flushes_by_pos[pos]) > 0,
                selected_window=(ep - 1) // 4 + 1 if star is not None else 'NONE',
                selected_pattern=sel_pat,
                b_star=star if star is not None else 'NONE',
                S2_phase=st['phase'] if st else 'NOT_APPLICABLE',
                S2_counter=st['counter'] if st else 'NOT_APPLICABLE',
                S2_weight=st['weight'] if st else 'NOT_APPLICABLE',
                S7_phase=en['phase'] if en else 'NOT_EXECUTED',
                S7_counter=en['counter'] if en else 'NOT_EXECUTED',
                S7_weight=en['weight'] if en else 'NOT_EXECUTED',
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
        per_conf_seq[conf] = dict(cycles=int(cp[-1]['cycle']) if cp else 0)

    group_summary.append(dict(group=gid, native_cycles=per_conf_seq['native']['cycles'], aux_off_cycles=per_conf_seq['aux_off']['cycles']))

write_csv('position_results_8bit_2w_s3_4pat.csv', positions)
write_csv('calibration_results_8bit_2w_s3_4pat.csv', cal_rows)
write_csv('flush_and_transitions_8bit_2w_s3_4pat.csv', events)

def summarize(rows, conf, tag_name, cycs):
    pp = [x for x in rows if x['configuration'] == conf]
    val = [x for x in pp if x['final_prediction'] in ('0', '1')]
    cor = sum(x['final_prediction'] == x['public_label'] for x in val)
    rk = [x for x in pp if x['raw_prediction'] in ('0', '1')]
    rcor = sum(x['raw_prediction'] == x['public_label'] for x in rk)
    unst = sum('SELECTED_ATTEMPT_NOT_STABLE' in x.get('failure_category', '') for x in pp)
    comp = sum(all(x['run_status'] == 'EXECUTION_COMPLETE' for x in pp if x['group'] == g) for g, _ in GROUPS)
    exact = sum(
        ''.join(next(x for x in pp if x['group'] == g and int(x['position']) == p)['final_prediction'] for p in range(1, 9)) == lab
        for g, lab in GROUPS
    )
    return dict(
        variant=tag_name, configuration=conf, completed_runs=f'{comp}/8',
        valid_coverage=f'{len(val)}/64 ({len(val)/64*100:.1f}%)',
        valid_accuracy=f'{cor}/{len(val)} ({cor/len(val)*100:.1f}%)' if val else 'NOT_DEFINED',
        conservative_accuracy=f'{cor}/64 ({cor/64*100:.1f}%)',
        raw_classified_accuracy=f'{rcor}/{len(rk)} ({rcor/len(rk)*100:.1f}%)' if rk else 'NOT_DEFINED',
        unstable_positions=unst,
        exact_8bit_groups=f'{exact}/8 ({exact/8*100:.1f}%)',
        total_cycles_range=f'{min(cycs)} ~ {max(cycs)}',
        avg_cycles_per_bit=f'{sum(cycs)/64.0:.0f}'
    )

ab_overall = []
for conf in ('native', 'aux_off'):
    ab_overall.append(summarize(base_pos, conf, 'Baseline_2W(15-blk)', historical_cycles[BASE8, conf]))
    ab_overall.append(summarize(s3_pos, conf, '2W_S3(2-Pat)', historical_cycles[S3_2W, conf]))
    ab_overall.append(summarize(positions, conf, '2W_S3_4Pat(4-Pat)', [g[f'{conf}_cycles'] for g in group_summary]))
write_csv('comparison_vs_2w_s3.csv', ab_overall)

pat_breakdown = []
for conf in ('native', 'aux_off'):
    pp = [x for x in positions if x['configuration'] == conf]
    for pn in ('P0_FWD', 'P1_REV', 'P2_ALT_FWD', 'P3_ALT_REV'):
        sub = [x for x in pp if x['selected_pattern'] == pn]
        val = [x for x in sub if x['final_prediction'] in ('0', '1')]
        cor = sum(x['final_prediction'] == x['public_label'] for x in val)
        csub = [r for r in cal_rows if r['configuration'] == conf and r['pattern'] == pn and r['calibration'] == 'Calib-0' and r['is_grid_block']]
        by_att = collections.defaultdict(list)
        for r in csub: by_att[(r['group'], r['position'], r['epoch'])].append(r)
        m5 = sum(1 for rs in by_att.values() if all(not r['latency_hit'] for r in rs))
        pat_breakdown.append(dict(
            configuration=conf, pattern=pn,
            attempts=len(by_att), all5_miss=f'{m5}/{len(by_att)} ({m5/len(by_att)*100:.1f}%)' if by_att else '0/0',
            total_locked=len(sub), valid_locked=len(val),
            valid_accuracy=f'{cor}/{len(val)} ({cor/len(val)*100:.1f}%)' if val else 'NOT_DEFINED',
            unstable=sum('SELECTED_ATTEMPT_NOT_STABLE' in x['failure_category'] for x in sub)
        ))

side_by_side = []
for gid, label in GROUPS:
    row = dict(group=gid, true_8bit=label)
    for conf, pfx in [('native', 'nat'), ('aux_off', 'aux')]:
        s3p = sorted([x for x in s3_pos if x['group'] == gid and x['configuration'] == conf], key=lambda x: int(x['position']))
        p4p = sorted([x for x in positions if x['group'] == gid and x['configuration'] == conf], key=lambda x: int(x['position']))
        row[f'{pfx}_2w_s3'] = ''.join(x['final_prediction'] if x['final_prediction'] in ('0', '1') else '?' for x in s3p)
        row[f'{pfx}_4pat'] = ''.join(x['final_prediction'] if x['final_prediction'] in ('0', '1') else '?' for x in p4p)
        row[f'{pfx}_pat'] = ''.join(PAT_SHORT[x['selected_pattern']] for x in p4p)
        c1 = sum(x['final_prediction'] == x['public_label'] for x in s3p)
        c2 = sum(x['final_prediction'] == x['public_label'] for x in p4p)
        row[f'{pfx}_delta'] = c2 - c1
    side_by_side.append(row)

protection = json.loads((R / 'audit/post_run_verification.json').read_text()) if (R / 'audit/post_run_verification.json').exists() else {'status': 'PENDING'}
prot_summary = {k: v for k, v in protection.items() if k not in ('changed_or_removed', 'added')}
prot_summary['changed_or_removed_count'] = len(protection.get('changed_or_removed', []))
prot_summary['added_count'] = len(protection.get('added', []))

md = [
    '# Phase 6 八比特 `2W_S3_4Pat`（4 波形正交 S3 模板库）对比分析报告', '',
    '## 1. 核心 A/B 对比总表（`Baseline_2W` vs `2W_S3(2-Pat)` vs `2W_S3_4Pat(4-Pat)`）', '',
    md_table(ab_overall), '',
    '`avg_cycles_per_bit` 是八组总模拟周期除以 64 个计划位，包含未判定位。15-block 基线缺少完整原始检查点时，按历史报告 `phase6_eight_bit/analysis_8bit.md` 的八组逐组周期重算。', '',
    '## 2. 4 组正交波形分波形贡献与准确率（`P0/P1/P2/P3`）', '',
    md_table(pat_breakdown), '',
    '## 3. 8 组逐组完整预测序列并排对照表（`0=P0_FWD, 1=P1_REV, 2=P2_ALT_FWD, 3=P3_ALT_REV, -=NONE`）', '',
    md_table(side_by_side), '',
    '## 4. Python 大整数 Oracle 与只读完整性核验', '',
    '```json',
    json.dumps({'oracle_checks': oracle_checks, 'readonly_protection': prot_summary}, indent=2),
    '```'
]
(R / 'analysis_8bit_2w_s3_4pat.md').write_text('\n'.join(md) + '\n', encoding='utf-8')
print(json.dumps({
    'ab_overall': ab_overall,
    'pat_breakdown': pat_breakdown,
    'oracle_all_pass': all(v == 'PASS' for v in oracle_checks.values()),
    'protection': prot_summary
}, indent=2, ensure_ascii=False))
