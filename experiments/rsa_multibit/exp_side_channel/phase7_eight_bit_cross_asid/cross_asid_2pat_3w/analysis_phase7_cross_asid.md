# Phase 7 同核跨地址空间（Dual-ASID，共享 L1D Moirai）ChampSim 2×2 消融实测报告

## 1. 同核跨地址空间 2×2 消融核心总表（`ctx_shared_native / aux_off / capnet_off / both_off`）

|configuration|completed_runs|valid_coverage|valid_accuracy|conservative_accuracy|raw_classified_accuracy|pred_0_vs_1|exact_8bit_groups|avg_cycles_per_bit|
|---|---|---|---|---|---|---|---|---|
|ctx_shared_native|8/8|39/64 (60.9%)|39/39 (100.0%)|39/64 (60.9%)|40/40 (100.0%)|21 / 18|1/8 (12.5%)|445341|
|ctx_shared_aux_off|8/8|34/64 (53.1%)|34/34 (100.0%)|34/64 (53.1%)|40/40 (100.0%)|20 / 14|0/8 (0.0%)|487601|

## 2. 八组逐组最终预测序列对照表

|group|true_8bit|ctx_shared_native|ctx_shared_aux_off|
|---|---|---|---|
|G0|00000000|000000?0|0000?0?0|
|G1|11111111|11??1??1|1?????11|
|G2|01010101|01010101|01010?01|
|G3|10101010|101???1?|1?101???|
|G4|00001111|000011??|0000???1|
|G5|11110000|11??0???|1?????00|
|G6|01101001|011?????|011?????|
|G7|10010110|100????0|100?????|

## 3. 同虚拟地址不同物理页（Same-VA Disjoint-PA）验证

- 全部运行通过数：**16/16**

|group|configuration|same_va|va|pa_asid0|pa_asid1|disjoint_pa|
|---|---|---|---|---|---|---|
|G0|ctx_shared_native|True|500000c00000|28e837c60000|28e837c65000|True|
|G0|ctx_shared_aux_off|True|500000c00000|28e837c60000|28e837c65000|True|
|G1|ctx_shared_native|True|500000c00000|28e837c60000|28e837c65000|True|
|G1|ctx_shared_aux_off|True|500000c00000|28e837c60000|28e837c65000|True|
|G2|ctx_shared_native|True|500000c00000|28e837c60000|28e837c65000|True|
|G2|ctx_shared_aux_off|True|500000c00000|28e837c60000|28e837c65000|True|

## 4. 上下文切换边界 Moirai 状态保持/隔离核验（节选）

|group|configuration|switches|weight_preserved|ht_preserved|total_tlb_flushed|
|---|---|---|---|---|---|
|G0|ctx_shared_native|33|33/33|33/33|2350|
|G0|ctx_shared_aux_off|33|33/33|33/33|2331|
|G1|ctx_shared_native|33|33/33|33/33|3173|
|G1|ctx_shared_aux_off|33|33/33|33/33|4344|
|G2|ctx_shared_native|33|33/33|33/33|1530|
|G2|ctx_shared_aux_off|33|33/33|33/33|662|

## 5. Python 大整数 Oracle 核验

- Oracle 通过数：**16/16**

