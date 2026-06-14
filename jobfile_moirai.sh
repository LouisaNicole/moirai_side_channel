#!/bin/bash
#
#
#
# Traces:
#    400perlbench-41B
#    400perlbench-50B
#    401bzip2-226B
#    401bzip2-277B
#    401bzip2-38B
#    401bzip2-7B
#    403gcc-16B
#    403gcc-17B
#    403gcc-48B
#    429mcf-192B
#    429mcf-51B
#    433milc-127B
#    433milc-337B
#    435gromacs-111B
#    435gromacs-134B
#    435gromacs-226B
#    435gromacs-228B
#    444namd-120B
#    444namd-166B
#    444namd-23B
#    444namd-321B
#    444namd-33B
#    444namd-426B
#    444namd-44B
#    445gobmk-17B
#    445gobmk-2B
#    445gobmk-30B
#    445gobmk-36B
#    447dealII-3B
#    453povray-252B
#    453povray-576B
#    453povray-800B
#    453povray-887B
#    454calculix-104B
#    454calculix-460B
#    456hmmer-191B
#    456hmmer-327B
#    456hmmer-88B
#    458sjeng-1088B
#    458sjeng-283B
#    458sjeng-31B
#    458sjeng-767B
#    459GemsFDTD-1169B
#    459GemsFDTD-1320B
#    459GemsFDTD-1491B
#    464h264ref-30B
#    464h264ref-57B
#    464h264ref-64B
#    464h264ref-97B
#    465tonto-1914B
#    465tonto-44B
#    471omnetpp-188B
#    473astar-153B
#    473astar-359B
#    473astar-42B
#    481wrf-1170B
#    481wrf-1254B
#    481wrf-196B
#    481wrf-455B
#    482sphinx3-1100B
#    482sphinx3-1297B
#    482sphinx3-1395B
#    482sphinx3-1522B
#    482sphinx3-234B
#    482sphinx3-417B
#    483xalancbmk-127B
#    483xalancbmk-716B
#    483xalancbmk-736B
#    600perlbench_s-1273B
#    600perlbench_s-210B
#    600perlbench_s-570B
#    603bwaves_s-1080B
#    603bwaves_s-2931B
#    603bwaves_s-3699B
#    603bwaves_s-5359B
#    605mcf_s-1536B
#    605mcf_s-1554B
#    605mcf_s-1644B
#    605mcf_s-472B
#    605mcf_s-994B
#    607cactuBSSN_s-2421B
#    607cactuBSSN_s-3477B
#    607cactuBSSN_s-4004B
#    607cactuBSSN_s-4248B
#    620omnetpp_s-141B
#    620omnetpp_s-874B
#    621wrf_s-575B
#    621wrf_s-6673B
#    621wrf_s-8065B
#    621wrf_s-8100B
#    623xalancbmk_s-165B
#    623xalancbmk_s-202B
#    623xalancbmk_s-325B
#    623xalancbmk_s-592B
#    623xalancbmk_s-700B
#    625x264_s-12B
#    625x264_s-18B
#    625x264_s-20B
#    625x264_s-33B
#    625x264_s-39B
#    627cam4_s-490B
#    627cam4_s-573B
#    631deepsjeng_s-928B
#    638imagick_s-10316B
#    638imagick_s-4128B
#    638imagick_s-824B
#    641leela_s-1052B
#    641leela_s-149B
#    641leela_s-334B
#    641leela_s-602B
#    641leela_s-800B
#    641leela_s-862B
#    644nab_s-12459B
#    644nab_s-12521B
#    644nab_s-5853B
#    644nab_s-7928B
#    644nab_s-9322B
#    648exchange2_s-1227B
#    648exchange2_s-1247B
#    648exchange2_s-1511B
#    648exchange2_s-1699B
#    648exchange2_s-1712B
#    648exchange2_s-210B
#    648exchange2_s-353B
#    648exchange2_s-387B
#    648exchange2_s-584B
#    648exchange2_s-72B
#    654roms_s-1021B
#    654roms_s-1613B
#    654roms_s-293B
#    654roms_s-294B
#    654roms_s-842B
#    657xz_s-4994B
#    657xz_s-56B
#    bc-0
#    bfs-10
#    bfs-14
#    bfs-3
#    bfs-8
#    cc-6
#    pr-3
#    sssp-14
#
#
# Experiments:
#    moirai: --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=$(MOIRAI_HOME)/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0
#
#
#
#
# Local scheduler keeps up to 8 tasks running in parallel
# Cores are dynamically assigned based on system load at launch time
MAX_PARALLEL=8

pids=()
assigned_cores=()
launched_tasks=0
skipped_tasks=0
commands=(
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/400.perlbench-41B.champsimtrace.xz > 400perlbench-41B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/400.perlbench-50B.champsimtrace.xz > 400perlbench-50B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/401.bzip2-226B.champsimtrace.xz > 401bzip2-226B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/401.bzip2-277B.champsimtrace.xz > 401bzip2-277B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/401.bzip2-38B.champsimtrace.xz > 401bzip2-38B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/401.bzip2-7B.champsimtrace.xz > 401bzip2-7B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/403.gcc-16B.champsimtrace.xz > 403gcc-16B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/403.gcc-17B.champsimtrace.xz > 403gcc-17B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/403.gcc-48B.champsimtrace.xz > 403gcc-48B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/429.mcf-192B.champsimtrace.xz > 429mcf-192B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/429.mcf-51B.champsimtrace.xz > 429mcf-51B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/433.milc-127B.champsimtrace.xz > 433milc-127B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/433.milc-337B.champsimtrace.xz > 433milc-337B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/435.gromacs-111B.champsimtrace.xz > 435gromacs-111B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/435.gromacs-134B.champsimtrace.xz > 435gromacs-134B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/435.gromacs-226B.champsimtrace.xz > 435gromacs-226B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/435.gromacs-228B.champsimtrace.xz > 435gromacs-228B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/444.namd-120B.champsimtrace.xz > 444namd-120B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/444.namd-166B.champsimtrace.xz > 444namd-166B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/444.namd-23B.champsimtrace.xz > 444namd-23B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/444.namd-321B.champsimtrace.xz > 444namd-321B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/444.namd-33B.champsimtrace.xz > 444namd-33B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/444.namd-426B.champsimtrace.xz > 444namd-426B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/444.namd-44B.champsimtrace.xz > 444namd-44B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/445.gobmk-17B.champsimtrace.xz > 445gobmk-17B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/445.gobmk-2B.champsimtrace.xz > 445gobmk-2B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/445.gobmk-30B.champsimtrace.xz > 445gobmk-30B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/445.gobmk-36B.champsimtrace.xz > 445gobmk-36B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/447.dealII-3B.champsimtrace.xz > 447dealII-3B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/453.povray-252B.champsimtrace.xz > 453povray-252B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/453.povray-576B.champsimtrace.xz > 453povray-576B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/453.povray-800B.champsimtrace.xz > 453povray-800B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/453.povray-887B.champsimtrace.xz > 453povray-887B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/454.calculix-104B.champsimtrace.xz > 454calculix-104B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/454.calculix-460B.champsimtrace.xz > 454calculix-460B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/456.hmmer-191B.champsimtrace.xz > 456hmmer-191B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/456.hmmer-327B.champsimtrace.xz > 456hmmer-327B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/456.hmmer-88B.champsimtrace.xz > 456hmmer-88B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/458.sjeng-1088B.champsimtrace.xz > 458sjeng-1088B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/458.sjeng-283B.champsimtrace.xz > 458sjeng-283B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/458.sjeng-31B.champsimtrace.xz > 458sjeng-31B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/458.sjeng-767B.champsimtrace.xz > 458sjeng-767B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/459.GemsFDTD-1169B.champsimtrace.xz > 459GemsFDTD-1169B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/459.GemsFDTD-1320B.champsimtrace.xz > 459GemsFDTD-1320B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/459.GemsFDTD-1491B.champsimtrace.xz > 459GemsFDTD-1491B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/464.h264ref-30B.champsimtrace.xz > 464h264ref-30B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/464.h264ref-57B.champsimtrace.xz > 464h264ref-57B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/464.h264ref-64B.champsimtrace.xz > 464h264ref-64B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/464.h264ref-97B.champsimtrace.xz > 464h264ref-97B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/465.tonto-1914B.champsimtrace.xz > 465tonto-1914B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/465.tonto-44B.champsimtrace.xz > 465tonto-44B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/471.omnetpp-188B.champsimtrace.xz > 471omnetpp-188B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/473.astar-153B.champsimtrace.xz > 473astar-153B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/473.astar-359B.champsimtrace.xz > 473astar-359B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/473.astar-42B.champsimtrace.xz > 473astar-42B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/481.wrf-1170B.champsimtrace.xz > 481wrf-1170B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/481.wrf-1254B.champsimtrace.xz > 481wrf-1254B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/481.wrf-196B.champsimtrace.xz > 481wrf-196B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/481.wrf-455B.champsimtrace.xz > 481wrf-455B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/482.sphinx3-1100B.champsimtrace.xz > 482sphinx3-1100B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/482.sphinx3-1297B.champsimtrace.xz > 482sphinx3-1297B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/482.sphinx3-1395B.champsimtrace.xz > 482sphinx3-1395B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/482.sphinx3-1522B.champsimtrace.xz > 482sphinx3-1522B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/482.sphinx3-234B.champsimtrace.xz > 482sphinx3-234B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/482.sphinx3-417B.champsimtrace.xz > 482sphinx3-417B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/483.xalancbmk-127B.champsimtrace.xz > 483xalancbmk-127B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/483.xalancbmk-716B.champsimtrace.xz > 483xalancbmk-716B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/483.xalancbmk-736B.champsimtrace.xz > 483xalancbmk-736B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/600.perlbench_s-1273B.champsimtrace.xz > 600perlbench_s-1273B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/600.perlbench_s-210B.champsimtrace.xz > 600perlbench_s-210B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/600.perlbench_s-570B.champsimtrace.xz > 600perlbench_s-570B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/603.bwaves_s-1080B.champsimtrace.xz > 603bwaves_s-1080B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/603.bwaves_s-2931B.champsimtrace.xz > 603bwaves_s-2931B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/603.bwaves_s-3699B.champsimtrace.xz > 603bwaves_s-3699B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/603.bwaves_s-5359B.champsimtrace.xz > 603bwaves_s-5359B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/605.mcf_s-1536B.champsimtrace.xz > 605mcf_s-1536B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/605.mcf_s-1554B.champsimtrace.xz > 605mcf_s-1554B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/605.mcf_s-1644B.champsimtrace.xz > 605mcf_s-1644B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/605.mcf_s-472B.champsimtrace.xz > 605mcf_s-472B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/605.mcf_s-994B.champsimtrace.xz > 605mcf_s-994B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/607.cactuBSSN_s-2421B.champsimtrace.xz > 607cactuBSSN_s-2421B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/607.cactuBSSN_s-3477B.champsimtrace.xz > 607cactuBSSN_s-3477B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/607.cactuBSSN_s-4004B.champsimtrace.xz > 607cactuBSSN_s-4004B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/607.cactuBSSN_s-4248B.champsimtrace.xz > 607cactuBSSN_s-4248B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/620.omnetpp_s-141B.champsimtrace.xz > 620omnetpp_s-141B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/620.omnetpp_s-874B.champsimtrace.xz > 620omnetpp_s-874B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/621.wrf_s-575B.champsimtrace.xz > 621wrf_s-575B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/621.wrf_s-6673B.champsimtrace.xz > 621wrf_s-6673B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/621.wrf_s-8065B.champsimtrace.xz > 621wrf_s-8065B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/621.wrf_s-8100B.champsimtrace.xz > 621wrf_s-8100B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/623.xalancbmk_s-165B.champsimtrace.xz > 623xalancbmk_s-165B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/623.xalancbmk_s-202B.champsimtrace.xz > 623xalancbmk_s-202B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/623.xalancbmk_s-325B.champsimtrace.xz > 623xalancbmk_s-325B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/623.xalancbmk_s-592B.champsimtrace.xz > 623xalancbmk_s-592B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/623.xalancbmk_s-700B.champsimtrace.xz > 623xalancbmk_s-700B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/625.x264_s-12B.champsimtrace.xz > 625x264_s-12B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/625.x264_s-18B.champsimtrace.xz > 625x264_s-18B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/625.x264_s-20B.champsimtrace.xz > 625x264_s-20B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/625.x264_s-33B.champsimtrace.xz > 625x264_s-33B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/625.x264_s-39B.champsimtrace.xz > 625x264_s-39B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/627.cam4_s-490B.champsimtrace.xz > 627cam4_s-490B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/627.cam4_s-573B.champsimtrace.xz > 627cam4_s-573B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/631.deepsjeng_s-928B.champsimtrace.xz > 631deepsjeng_s-928B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/638.imagick_s-10316B.champsimtrace.xz > 638imagick_s-10316B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/638.imagick_s-4128B.champsimtrace.xz > 638imagick_s-4128B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/638.imagick_s-824B.champsimtrace.xz > 638imagick_s-824B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/641.leela_s-1052B.champsimtrace.xz > 641leela_s-1052B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/641.leela_s-149B.champsimtrace.xz > 641leela_s-149B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/641.leela_s-334B.champsimtrace.xz > 641leela_s-334B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/641.leela_s-602B.champsimtrace.xz > 641leela_s-602B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/641.leela_s-800B.champsimtrace.xz > 641leela_s-800B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/641.leela_s-862B.champsimtrace.xz > 641leela_s-862B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/644.nab_s-12459B.champsimtrace.xz > 644nab_s-12459B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/644.nab_s-12521B.champsimtrace.xz > 644nab_s-12521B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/644.nab_s-5853B.champsimtrace.xz > 644nab_s-5853B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/644.nab_s-7928B.champsimtrace.xz > 644nab_s-7928B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/644.nab_s-9322B.champsimtrace.xz > 644nab_s-9322B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-1227B.champsimtrace.xz > 648exchange2_s-1227B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-1247B.champsimtrace.xz > 648exchange2_s-1247B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-1511B.champsimtrace.xz > 648exchange2_s-1511B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-1699B.champsimtrace.xz > 648exchange2_s-1699B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-1712B.champsimtrace.xz > 648exchange2_s-1712B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-210B.champsimtrace.xz > 648exchange2_s-210B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-353B.champsimtrace.xz > 648exchange2_s-353B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-387B.champsimtrace.xz > 648exchange2_s-387B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-584B.champsimtrace.xz > 648exchange2_s-584B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/648.exchange2_s-72B.champsimtrace.xz > 648exchange2_s-72B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/654.roms_s-1021B.champsimtrace.xz > 654roms_s-1021B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/654.roms_s-1613B.champsimtrace.xz > 654roms_s-1613B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/654.roms_s-293B.champsimtrace.xz > 654roms_s-293B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/654.roms_s-294B.champsimtrace.xz > 654roms_s-294B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/654.roms_s-842B.champsimtrace.xz > 654roms_s-842B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/657.xz_s-4994B.champsimtrace.xz > 657xz_s-4994B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/657.xz_s-56B.champsimtrace.xz > 657xz_s-56B_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/bc-0.trace.gz > bc-0_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/bfs-10.trace.gz > bfs-10_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/bfs-14.trace.gz > bfs-14_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/bfs-3.trace.gz > bfs-3_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/bfs-8.trace.gz > bfs-8_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/cc-6.trace.gz > cc-6_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/pr-3.trace.gz > pr-3_moirai.out 2>&1'
    '/home/xuan/workspace/ISCA_26_Artifact_Repo/bin/isca_config-no_lat-1core-1ch --warmup_instructions=50000000 --simulation_instructions=200000000 --llc_replacement_type=lru --l1d_prefetcher_types=moirai --config=/home/xuan/workspace/ISCA_26_Artifact_Repo/config/moirai.ini --num_rob_partitions=1 --rob_partition_size=352 --rob_frontal_partition_ids=0 --rob_dorsal_partition_ids=0 -traces $MOIRAI_HOME/traces/sssp-14.trace.gz > sssp-14_moirai.out 2>&1'
)

find_idle_core() {
    local excluded="$1"
    python3 -c "
import os, subprocess
excluded = set(int(x) for x in '${excluded}'.split() if x)
result = subprocess.run(['ps', '-eo', 'psr='], capture_output=True, text=True)
ncpu = os.cpu_count()
counts = [0] * ncpu
for line in result.stdout.strip().split(chr(10)):
    line = line.strip()
    if line.isdigit():
        c = int(line)
        if c < ncpu: counts[c] += 1
candidates = [c for c in range(ncpu) if c not in excluded]
if not candidates: candidates = list(range(ncpu))
print(min(candidates, key=lambda c: counts[c]))
"
}

reap_finished_tasks() {
    local new_pids=()
    local new_cores=()
    for idx in "${!pids[@]}"; do
        if kill -0 "${pids[$idx]}" 2>/dev/null; then
            new_pids+=("${pids[$idx]}")
            new_cores+=("${assigned_cores[$idx]}")
        fi
    done
    pids=("${new_pids[@]}")
    assigned_cores=("${new_cores[@]}")
}

launch_task() {
    local cmd=$1
    local outfile=""

    # Commands are generated with "> <output> 2>&1"; skip rerun when output already exists and is non-empty.
    if [[ "$cmd" == *" > "* ]]; then
        local redirect_tail="${cmd##* > }"
        outfile="${redirect_tail%% *}"
    fi

    if [ -n "$outfile" ] && [ -s "$outfile" ]; then
        echo "[$(date '+%Y-%m-%d %H:%M:%S')] [skip] output exists: ${outfile}"
        skipped_tasks=$((skipped_tasks + 1))
        return
    fi
    local excluded="${assigned_cores[*]}"
    local core
    core=$(find_idle_core "$excluded")
    echo "[$(date '+%Y-%m-%d %H:%M:%S')] [core ${core}] starting: ${cmd}"
    taskset -c "${core}" bash -lc "${cmd}" &
    pids+=($!)
    assigned_cores+=("${core}")
    launched_tasks=$((launched_tasks + 1))
}

for cmd in "${commands[@]}"; do
    while [ "${#pids[@]}" -ge "${MAX_PARALLEL}" ]; do
        sleep 1
        reap_finished_tasks
    done
    launch_task "${cmd}"
done

echo "All ${#commands[@]} tasks launched, waiting for completion..."
while [ "${#pids[@]}" -gt 0 ]; do
    sleep 50
    reap_finished_tasks
    echo "[$(date '+%Y-%m-%d %H:%M:%S')] ${#pids[@]} tasks still running"
done

echo "All tasks completed."
echo "Summary: launched=${launched_tasks}, skipped=${skipped_tasks}, total=${#commands[@]}"
