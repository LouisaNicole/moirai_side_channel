from pathlib import Path
import hashlib, json, sys, time, concurrent.futures, os

R = Path(__file__).resolve().parent
L = R.parent
TOP = L.parents[2]
roots = [
    L/'phase6_eight_bit_2w_s3',
    L/'phase6_eight_bit_2w_s3_3sig',
    L/'phase6_eight_bit_2w_s3_clflush',
    L/'phase6_eight_bit_2w_s3_3zone_clflush',
    L/'phase6_eight_bit_2w_s3_nonmono',
    L/'phase6_eight_bit',
    L/'phase6_two_bit',
    L/'phase6_one_bit',
    L/'phase6_ablation',
    L/'phase7',
    L/'phase7_s1_aos',
    L/'phase6_345window.zip',
]
roots += [TOP/n for n in ('inc','src','prefetcher','branch','replacement','libbf','config','tracer','cvp_tracer','bin')]

def sha(p):
    h = hashlib.sha256(); size = 0
    with p.open('rb') as f:
        while b := f.read(4*1024*1024):
            h.update(b); size += len(b)
    return h.hexdigest(), size

def snapshot():
    data = {}; links = {}; availability = {}; total = 0; start = time.monotonic()
    for root in roots:
        availability[str(root)] = root.exists()
        if not root.exists():
            continue
        if root.is_file():
            h, size = sha(root)
            data[str(root)] = h
            total += size
            print('HASHED_FILE', root, size, flush=True)
            continue
        files = []; stack = [root]
        while stack:
            directory = stack.pop()
            with os.scandir(directory) as scan:
                for e in scan:
                    if e.is_symlink():
                        target = os.readlink(e.path)
                        links[e.path] = dict(target=target, sha256=hashlib.sha256(target.encode()).hexdigest())
                    elif e.is_dir(follow_symlinks=False):
                        if Path(e.path) != R:
                            stack.append(Path(e.path))
                    elif e.is_file(follow_symlinks=False):
                        files.append(Path(e.path))
        files.sort()
        with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
            for i, (p, value) in enumerate(zip(files, pool.map(sha, files)), 1):
                h, size = value; data[str(p)] = h; total += size
                if i % 20000 == 0:
                    print('HASH_PROGRESS', root.name, i, '/', len(files), flush=True)
        print('HASHED', root, len(files), flush=True)
    return dict(roots=availability, files=data, symlinks=links, total_bytes=total, seconds=time.monotonic()-start)

a = R/'audit'; a.mkdir(exist_ok=True)
mode = sys.argv[1]
if mode == 'before':
    out = a/'pre_run_hashes.json'
    assert not out.exists(), 'Do not overwrite completed protection record'
    s = snapshot()
    out.write_text(json.dumps(s, indent=2))
    print('PROTECTION_BEFORE_COMPLETE', len(s['files']), s['total_bytes'], flush=True)
else:
    before = json.loads((a/'pre_run_hashes.json').read_text())
    after = snapshot()
    changed = [p for p, h in before['files'].items() if after['files'].get(p) != h]
    added = sorted(set(after['files']) - set(before['files']))
    result = dict(
        status='PASS' if not changed and not added and before['roots']==after['roots'] and before['symlinks']==after['symlinks'] else 'FAIL',
        file_count=len(after['files']),
        symlink_count=len(after['symlinks']),
        symlinks_unchanged=before['symlinks']==after['symlinks'],
        total_bytes=after['total_bytes'],
        changed_or_removed=changed,
        added=added,
        root_availability_equal=before['roots']==after['roots']
    )
    (a/'post_run_verification.json').write_text(json.dumps(result, indent=2))
    print(json.dumps(result), flush=True)
