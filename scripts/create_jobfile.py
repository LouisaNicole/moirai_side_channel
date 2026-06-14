#!/usr/bin/env python3

import argparse
import os
import shlex


def parse_trace_file(filename):
    trace_info = []
    record = None

    with open(filename, "r", encoding="utf-8") as handle:
        for raw_line in handle:
            line = raw_line.strip()
            if not line or line.startswith("#"):
                continue

            if "=" not in line:
                raise ValueError(f"Invalid trace line: {raw_line.rstrip()}")

            key, value = line.split("=", 1)
            key = key.strip()
            value = value.strip()

            if key == "NAME":
                if record is not None:
                    trace_info.append(record)
                record = {}

            if record is None:
                record = {}

            record[key] = value

    if record is not None:
        trace_info.append(record)

    return trace_info


def parse_exp_file(filename):
    exp_configs = {}
    experiments = []

    with open(filename, "r", encoding="utf-8") as handle:
        for raw_line in handle:
            line = raw_line.strip()
            if not line or line.startswith("#"):
                continue

            tokens = line.split()
            if len(tokens) >= 3 and tokens[1] == "=":
                exp_configs[tokens[0]] = " ".join(tokens[2:])
                continue

            exp_name = tokens[0]
            args = []
            for token in tokens[1:]:
                if token.startswith("$"):
                    config_key = token.replace("$", "").replace("(", "").replace(")", "")
                    if config_key not in exp_configs:
                        raise ValueError(f"{config_key} is not defined before exp {exp_name}")
                    args.append(exp_configs[config_key])
                else:
                    args.append(token)

            experiments.append({"NAME": exp_name, "KNOBS": " ".join(args)})

    return experiments


def apply_replacements(command, hermes_home, exp_name, trace_name, ncores):
    command = command.replace("$(MOIRAI_HOME)", hermes_home)
    command = command.replace("$(EXP)", exp_name)
    command = command.replace("$(TRACE)", trace_name)
    command = command.replace("$(NCORES)", str(ncores))
    return command


def build_local_command(executable, exp_knobs, trace_knobs, trace_input, trace_name, exp_name):
    command_parts = [
        executable,
        exp_knobs,
        trace_knobs,
        f"-traces {trace_input}",
        f"> {trace_name}_{exp_name}.out 2>&1",
    ]
    return " ".join(part for part in command_parts if part)


def build_slurm_command(hermes_home, executable, exp_knobs, trace_knobs, trace_input, trace_name, exp_name,
                        ncores, partition, hostname, include_list, exclude_list, extra):
    slurm_command = f"sbatch -p {partition} --mincpus=1"

    if include_list is not None:
        include_nodes = f"{hostname}[{include_list}]"
        slurm_command += f" --nodelist={include_nodes}"

    if exclude_list is not None:
        exclude_nodes = f"{hostname}[{exclude_list}]"
        slurm_command += f" --exclude={exclude_nodes}"

    if extra is not None:
        slurm_command += f" {extra}"

    slurm_command += f" -c {ncores} -J {trace_name}_{exp_name} -o {trace_name}_{exp_name}.out -e {trace_name}_{exp_name}.err"
    return f'{slurm_command} {hermes_home}/wrapper.sh {executable} "{exp_knobs} {trace_knobs} -traces {trace_input}"'


def parse_args():
    parser = argparse.ArgumentParser(usage="%(prog)s --exe <executable> --exp <exp file> --tlist <trace list>")
    parser.add_argument("--tlist", required=True)
    parser.add_argument("--exp", required=True)
    parser.add_argument("--exe", required=True)
    parser.add_argument("--ncores", default="1")
    parser.add_argument("--local", default="0")
    parser.add_argument("--num_parallel", default="8")
    parser.add_argument("--core_start", default="0")
    parser.add_argument("--partition", default="slurm_part")
    parser.add_argument("--hostname", default="kratos")
    parser.add_argument("--exclude")
    parser.add_argument("--include")
    parser.add_argument("--extra")
    return parser.parse_args()


def emit_local_scheduler(commands, num_parallel, core_start):
    print(f"MAX_PARALLEL={num_parallel}")
    print("")
    print("pids=()")
    print("assigned_cores=()")
    print("launched_tasks=0")
    print("skipped_tasks=0")
    print("commands=(")
    for command in commands:
        print(f"    {shlex.quote(command)}")
    print(")")
    print("")
    # Python helper: find the least-loaded core, excluding our own assigned cores
    print("find_idle_core() {")
    print("    local excluded=\"$1\"")
    print("    python3 -c \"")
    print("import os, subprocess")
    print("excluded = set(int(x) for x in '${excluded}'.split() if x)")
    print("result = subprocess.run(['ps', '-eo', 'psr='], capture_output=True, text=True)")
    print("ncpu = os.cpu_count()")
    print("counts = [0] * ncpu")
    print("for line in result.stdout.strip().split(chr(10)):")
    print("    line = line.strip()")
    print("    if line.isdigit():")
    print("        c = int(line)")
    print("        if c < ncpu: counts[c] += 1")
    print("candidates = [c for c in range(ncpu) if c not in excluded]")
    print("if not candidates: candidates = list(range(ncpu))")
    print("print(min(candidates, key=lambda c: counts[c]))")
    print("\"")
    print("}")
    print("")
    print("reap_finished_tasks() {")
    print("    local new_pids=()")
    print("    local new_cores=()")
    print("    for idx in \"${!pids[@]}\"; do")
    print("        if kill -0 \"${pids[$idx]}\" 2>/dev/null; then")
    print("            new_pids+=(\"${pids[$idx]}\")")
    print("            new_cores+=(\"${assigned_cores[$idx]}\")")
    print("        fi")
    print("    done")
    print("    pids=(\"${new_pids[@]}\")")
    print("    assigned_cores=(\"${new_cores[@]}\")")
    print("}")
    print("")
    print("launch_task() {")
    print("    local cmd=$1")
    print("    local outfile=\"\"")
    print("")
    print("    # Commands are generated with \"> <output> 2>&1\"; skip rerun when output already exists and is non-empty.")
    print("    if [[ \"$cmd\" == *\" > \"* ]]; then")
    print("        local redirect_tail=\"${cmd##* > }\"")
    print("        outfile=\"${redirect_tail%% *}\"")
    print("    fi")
    print("")
    print("    if [ -n \"$outfile\" ] && [ -s \"$outfile\" ]; then")
    print("        echo \"[$(date '+%Y-%m-%d %H:%M:%S')] [skip] output exists: ${outfile}\"")
    print("        skipped_tasks=$((skipped_tasks + 1))")
    print("        return")
    print("    fi")
    print("    local excluded=\"${assigned_cores[*]}\"")
    print("    local core")
    print("    core=$(find_idle_core \"$excluded\")")
    print("    echo \"[$(date '+%Y-%m-%d %H:%M:%S')] [core ${core}] starting: ${cmd}\"")
    print("    taskset -c \"${core}\" bash -lc \"${cmd}\" &")
    print("    pids+=($!)")
    print("    assigned_cores+=(\"${core}\")")
    print("    launched_tasks=$((launched_tasks + 1))")
    print("}")
    print("")
    print("for cmd in \"${commands[@]}\"; do")
    print("    while [ \"${#pids[@]}\" -ge \"${MAX_PARALLEL}\" ]; do")
    print("        sleep 1")
    print("        reap_finished_tasks")
    print("    done")
    print("    launch_task \"${cmd}\"")
    print("done")
    print("")
    print("echo \"All ${#commands[@]} tasks launched, waiting for completion...\"")
    print("while [ \"${#pids[@]}\" -gt 0 ]; do")
    print("    sleep 50")
    print("    reap_finished_tasks")
    print("    echo \"[$(date '+%Y-%m-%d %H:%M:%S')] ${#pids[@]} tasks still running\"")
    print("done")
    print("")
    print("echo \"All tasks completed.\"")
    print("echo \"Summary: launched=${launched_tasks}, skipped=${skipped_tasks}, total=${#commands[@]}\"")


def main():
    args = parse_args()

    hermes_home = os.environ.get("MOIRAI_HOME")
    if hermes_home is None:
        raise SystemExit("$MOIRAI_HOME env variable is not defined.\nHave you sourced setvars.sh?")

    try:
        ncores = int(args.ncores)
    except ValueError as error:
        raise SystemExit("have to supply -ncores") from error

    if ncores == 0:
        raise SystemExit("have to supply -ncores")

    try:
        local_mode = int(args.local)
    except ValueError as error:
        raise SystemExit("--local must be 0 or 1") from error

    try:
        num_parallel = int(args.num_parallel)
    except ValueError as error:
        raise SystemExit("--num_parallel must be a positive integer") from error

    if num_parallel <= 0:
        raise SystemExit("--num_parallel must be a positive integer")

    try:
        core_start = int(args.core_start)
    except ValueError as error:
        raise SystemExit("--core_start must be a non-negative integer") from error

    if core_start < 0:
        raise SystemExit("--core_start must be a non-negative integer")

    trace_info = parse_trace_file(args.tlist)
    exp_info = parse_exp_file(args.exp)

    if local_mode == 0:
        print("#!/bin/bash -l")
        print("#")
        print("#")
    else:
        print("#!/bin/bash")
        print("#")
        print("#")

    print("#")
    print("# Traces:")
    for trace in trace_info:
        print(f'#    {trace["NAME"]}')
    print("#")

    print("#")
    print("# Experiments:")
    for exp in exp_info:
        print(f'#    {exp["NAME"]}: {exp["KNOBS"]}')
    print("#")
    print("#")
    print("#")
    print("#")

    local_commands = []
    for trace in trace_info:
        for exp in exp_info:
            exp_name = exp["NAME"]
            exp_knobs = exp["KNOBS"]
            trace_name = trace["NAME"]
            trace_input = trace["TRACE"]
            trace_knobs = trace.get("KNOBS", "")

            if local_mode:
                command = build_local_command(
                    args.exe,
                    exp_knobs,
                    trace_knobs,
                    trace_input,
                    trace_name,
                    exp_name,
                )
            else:
                command = build_slurm_command(
                    hermes_home,
                    args.exe,
                    exp_knobs,
                    trace_knobs,
                    trace_input,
                    trace_name,
                    exp_name,
                    ncores,
                    args.partition,
                    args.hostname,
                    args.include,
                    args.exclude,
                    args.extra,
                )

            command = apply_replacements(command, hermes_home, exp_name, trace_name, ncores)
            if local_mode:
                local_commands.append(command)
            else:
                print(command)

    if local_mode:
        print(f"# Local scheduler keeps up to {num_parallel} tasks running in parallel")
        print(f"# Cores are dynamically assigned based on system load at launch time")
        emit_local_scheduler(local_commands, num_parallel, core_start)


if __name__ == "__main__":
    try:
        main()
    except ValueError as error:
        raise SystemExit(str(error))
