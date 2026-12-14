from pathlib import Path
import csv, json, collections, re, bisect

R = Path(__file__).resolve().parent
ORACLES = json.loads((R / 'audit/oracles_8bit.json').read_text())

GROUPS = [
    ('G0', '00000000'), ('G1', '11111111'), ('G2', '01010101'), ('G3', '10101010'),
    ('G4', '00001111'), ('G5', '11110000'), ('G6', '01101001'), ('G7', '10010110'),
]
GRID_FWD = {27, 30, 33, 36, 39}
GRID_REV = {24, 27, 30, 33, 36}
PAT_NAMES = {0: 'P0_FWD', 1: 'P1_REV', 2: 'P2_ALT_FWD', 3: 'P3_ALT_REV'}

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
oracle_checks = {}

for gid, label in GROUPS:
    o = ORACLES[gid]
    n_mod = int(o['N'], 16); base_val = int(o['base'], 16); v_exp = int(o['input'], 16)
    for i, bit in enumerate(label):
        v_exp = (v_exp * v_exp) % n_mod
        if bit == '1': v_exp = (v_exp * base_val) % n_mod
        assert v_exp == int(o['results'][i], 16)

    for conf in ('native', 'aux_off'):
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

        pin_log = (t / 'pin.log').read_text(errors='replace')
        end_cp = next((x for x in reversed(cp) if x['kind'] == '13'), cp[-1] if cp else None)
        total_cycles = int(end_cp['cycle']) if end_cp else 0
        m_fail = re.search(r'failed=(\d+)', pin_log)
        m_sq = re.search(r'square_completed=(\d+)', pin_log)
        m_mul = re.search(r'multiply_completed=(\d+)', pin_log)
        all_sig_ok = bool(m_fail and m_fail.group(1) == '0' and m_sq and int(m_sq.group(1)) == 24 and m_mul and int(m_mul.group(1)) == 3 * label.count('1'))
        for s_idx in (1, 2, 3):
            m_res = re.search(rf'sig{s_idx}_result=([0-9a-f]+)', pin_log)
            ok = all_sig_ok and bool(m_res and int(m_res.group(1), 16) == int(o['results'][7], 16))
            oracle_checks[f'{gid}_{conf}_sig{s_idx}'] = 'PASS' if ok else 'FAIL'

        attempts = {}
        for gpos in range(1, 25):
            for ep in range(1, 9):
                st = next((x for x in cp if x['kind'] == '3' and int(x['position']) == gpos and int(x['epoch']) == ep), None)
                en = next((x for x in cp if x['kind'] == '42' and int(x['position']) == gpos and int(x['epoch']) == ep), None)
                ll = sorted([x for x in lat if int(x['position']) == gpos and int(x['epoch']) == ep and x['closing_kind'] in ('4', '5', '6')], key=lambda x: int(x['instr_id']))
                parts = {k: {int(x['closing_tag']): x for x in ll if x['closing_kind'] == k and (k != '5' or int(x['closing_tag']) < 64)} for k in ('4', '5', '6')}
                recheck = {int(x['closing_tag']) - 64: x for x in ll if x['closing_kind'] == '5' and int(x['closing_tag']) >= 64}
                h0 = {b for b, x in parts['5'].items() if int(x['latency_cycles']) < 70}
                pat_id = (ep - 1) % 4
                pat_name = PAT_NAMES[pat_id]
                star = int(en['tag']) if en and int(en['tag']) < 64 else None
                qual = bool(
                    star is not None and star in h0 and hit(parts['5'][star])
                    and star in parts['6'] and int(parts['6'][star]['latency_cycles']) >= 70 and miss(parts['6'][star])
                    and star in parts['4'] and int(parts['4'][star]['latency_cycles']) >= 70 and miss(parts['4'][star])
                    and star in recheck and int(recheck[star]['latency_cycles']) < 70 and hit(recheck[star])
                )
                attempts[gpos, ep] = dict(st=st, en=en, star=star, qual=qual, pat_name=pat_name)

        for sig in (1, 2, 3):
            for pos in range(1, 9):
                gpos = (sig - 1) * 8 + pos
                truth = label[pos - 1]
                en = next((x for x in cp if x['kind'] == '11' and x['tag'] == '1' and int(x['position']) == gpos), None)
                formal = next((x for x in cp if x['kind'] == '7' and x['tag'] == '0' and int(x['position']) == gpos), None)
                ep = int(formal['epoch']) if formal else None
                a = attempts[gpos, ep] if ep else None
                star = a['star'] if a else None
                sel_pat = a['pat_name'] if (a and star is not None) else 'NONE'
                st = a['st'] if (a and star is not None) else None
                cc = interval(st, en) if (en and st) else []
                ss = sorted([x for x in lat if int(x['position']) == gpos and x['closing_kind'] == '11'], key=lambda x: int(x['instr_id']))
                s7_rec = ss[0] if ss else None
                value = int(s7_rec['latency_cycles']) if s7_rec else None
                state = stable(st, en, cc) if star is not None else False
                qual = bool(a and a['qual'])
                rawpred = 'NOT_EXECUTED' if not en else ('?' if value is None else ('0' if value < 70 else '1'))
                s7_ok = False if not s7_rec else (hit(s7_rec) if rawpred == '0' else miss(s7_rec))
                valid = bool(en and star is not None and state and qual and s7_ok and value is not None)
                final = rawpred if valid else ('?' if en else 'NOT_EXECUTED')

                positions.append(dict(
                    group=gid, public_sequence=label, configuration=conf,
                    sig=sig, position=pos, global_pos=gpos, public_label=truth,
                    run_status=run['status'], total_cycles=total_cycles,
                    selected_window=(ep - 1) // 4 + 1 if star is not None else 'NONE',
                    selected_pattern=sel_pat,
                    b_star=star if star is not None else 'NONE',
                    selected_attempt_stable=state,
                    calib_3l_qual=qual, s7_3l_ok=s7_ok,
                    S7_latency=value if value is not None else 'NONE',
                    raw_prediction=rawpred, final_prediction=final,
                    correct=(final == truth)
                ))

write_csv('position_results_4pat_3sig.csv', positions)

def aggregate_union(preds):
    vals = [p for p in preds if p in ('0', '1')]
    if not vals:
        return '?', False
    if len(set(vals)) == 1:
        return vals[0], False
    return '?', True

union_rows = []
summary_rows = []

for conf in ('native', 'aux_off'):
    for s in (1, 2, 3):
        sub = [r for r in positions if r['configuration'] == conf and r['sig'] == s]
        valid = [r for r in sub if r['final_prediction'] in ('0', '1')]
        corr = sum(1 for r in valid if r['correct'])
        raw_cls = [r for r in sub if r['raw_prediction'] in ('0', '1')]
        raw_corr = sum(1 for r in raw_cls if r['raw_prediction'] == r['public_label'])
        unst = sum(1 for r in raw_cls if not r['selected_attempt_stable'])
        exact_g = sum(1 for gid, label in GROUPS if ''.join(r['final_prediction'] for r in sub if r['group'] == gid) == label)
        summary_rows.append(dict(
            mode=f'Single_Sig_{s}', configuration=conf,
            valid_coverage=f'{len(valid)}/64 ({100*len(valid)/64:.1f}%)',
            valid_accuracy=f'{corr}/{len(valid)} ({100*corr/len(valid):.1f}%)' if valid else 'N/A',
            conservative_accuracy=f'{corr}/64 ({100*corr/64:.1f}%)',
            raw_classified_accuracy=f'{raw_corr}/{len(raw_cls)} ({100*raw_corr/len(raw_cls):.1f}%)' if raw_cls else 'N/A',
            unstable_or_conflicts=unst,
            exact_8bit_groups=f'{exact_g}/8 ({100*exact_g/8:.1f}%)'
        ))

    for k in (1, 2, 3):
        u_valid = 0; u_corr = 0; u_conf = 0; u_exact = 0
        for gid, label in GROUPS:
            seq_u = []
            for pos in range(1, 9):
                preds = [r['final_prediction'] for r in positions if r['configuration'] == conf and r['group'] == gid and r['position'] == pos and r['sig'] <= k]
                up, conflict = aggregate_union(preds)
                if conflict: u_conf += 1
                if up in ('0', '1'):
                    u_valid += 1
                    if up == label[pos - 1]: u_corr += 1
                seq_u.append(up)
                if k == 3:
                    union_rows.append(dict(
                        group=gid, public_sequence=label, configuration=conf, position=pos, public_label=label[pos-1],
                        sig1=preds[0], sig2=preds[1], sig3=preds[2],
                        union_1_2=aggregate_union(preds[:2])[0],
                        union_1_3=up, conflict_1_3=conflict, correct_1_3=(up == label[pos-1])
                    ))
            if ''.join(seq_u) == label: u_exact += 1
        summary_rows.append(dict(
            mode=f'Union_1..{k}_Sig', configuration=conf,
            valid_coverage=f'{u_valid}/64 ({100*u_valid/64:.1f}%)',
            valid_accuracy=f'{u_corr}/{u_valid} ({100*u_corr/u_valid:.1f}%)' if u_valid else 'N/A',
            conservative_accuracy=f'{u_corr}/64 ({100*u_corr/64:.1f}%)',
            raw_classified_accuracy='N/A',
            unstable_or_conflicts=u_conf,
            exact_8bit_groups=f'{u_exact}/8 ({100*u_exact/8:.1f}%)'
        ))

write_csv('union_results_4pat_3sig.csv', union_rows)
write_csv('summary_4pat_3sig.csv', summary_rows)

grp_rows = []
for gid, label in GROUPS:
    row = dict(group=gid, true_8bit=label)
    for conf, prefix in (('native', 'nat'), ('aux_off', 'aux')):
        for s in (1, 2, 3):
            row[f'{prefix}_s{s}'] = ''.join(r['final_prediction'] for r in positions if r['configuration'] == conf and r['group'] == gid and r['sig'] == s)
        row[f'{prefix}_u2'] = ''.join(r['union_1_2'] for r in union_rows if r['configuration'] == conf and r['group'] == gid)
        row[f'{prefix}_u3'] = ''.join(r['union_1_3'] for r in union_rows if r['configuration'] == conf and r['group'] == gid)
    grp_rows.append(row)

cyc_rows = []
for conf in ('native', 'aux_off'):
    cs = sorted({(r['group'], r['total_cycles']) for r in positions if r['configuration'] == conf})
    vals = [c for _, c in cs]
    cyc_rows.append(dict(
        configuration=conf,
        total_cycles_3sig_range=f'{min(vals)} ~ {max(vals)}',
        avg_cycles_per_8bit_sig=f'{sum(vals)//len(vals)//3}',
        avg_cycles_per_bit=f'{sum(vals)//len(vals)//24}'
    ))

prot = json.loads((R / 'audit/post_run_verification.json').read_text()) if (R / 'audit/post_run_verification.json').exists() else {'status': 'PENDING'}

md = [
    '# Phase 6 八比特 `4Pat (2F+2R) + 3-Sig` 连续多签名并集聚合报告',
    '',
    '## 1. 单次（`Sig 1 / Sig 2 / Sig 3`）与累计并集（`1-Sig / 2-Sig / 3-Sig`）核心汇总表',
    '',
    md_table(summary_rows),
    '',
    '## 2. 周期开销统计（单次连续 3 签名）',
    '',
    md_table(cyc_rows),
    '',
    '## 3. 8 组逐组单次与并集预测序列对照表',
    '',
    md_table(grp_rows),
    '',
    '## 4. 48/48 Python 大整数 Oracle 与只读完整性核验',
    '',
    '```json',
    json.dumps(dict(
        oracle_pass_count=sum(1 for v in oracle_checks.values() if v == 'PASS'),
        oracle_total=len(oracle_checks),
        oracle_all_pass=all(v == 'PASS' for v in oracle_checks.values()),
        readonly_protection={k: v for k, v in prot.items() if k not in ('changed_or_removed', 'added')} | {
            'changed_or_removed_count': len(prot.get('changed_or_removed', [])),
            'added_count': len(prot.get('added', []))
        }
    ), indent=2),
    '```',
]
(R / 'analysis_8bit_4pat_3sig.md').write_text('\n'.join(md), encoding='utf-8')
print(json.dumps(dict(
    summary=summary_rows,
    cycles=cyc_rows,
    oracle_pass=f"{sum(1 for v in oracle_checks.values() if v == 'PASS')}/{len(oracle_checks)}",
    protection_status=prot.get('status')
), indent=2))
