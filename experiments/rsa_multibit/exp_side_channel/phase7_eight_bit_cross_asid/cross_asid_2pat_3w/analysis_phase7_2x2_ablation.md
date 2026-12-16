# Phase 7 同核跨地址空间（`2Pat 3W [256, 512]`）完整 2×2 消融实测报告

- 严格沿用同一编译二进制 `build/shared_prefix` 与同一隔离模拟器 `isolated_simulator/bin/champsim`，保留原有 `ctx_shared_native` 与 `ctx_shared_aux_off` 结果零改动，仅补充 `ctx_shared_capnet_off` 与 `ctx_shared_both_off` 共 16 次单次运行。
- 指标口径说明：**有效判定率**（`valid_decision_rate` = 有效判定位数 / 64）、**有效样本准确率**（`valid_sample_accuracy` = 正确位数 / 有效判定位数）、**总体正确率**（`overall_accuracy` = 正确位数 / 64）、**完整 8 位正确率**（`exact_8bit_groups` = 整组全对数 / 8）。

## 1. 完整 2×2 消融核心总表（32 次独立运行）

|configuration|completed_runs|calib0_hits|valid_decision_rate|valid_sample_accuracy|overall_accuracy|raw_classified_accuracy|pred_0_vs_1|exact_8bit_groups|avg_cycles_per_bit|
|---|---|---|---|---|---|---|---|---|---|
|ctx_shared_native|8/8|129/1158|39/64 (60.9%)|39/39 (100.0%)|39/64 (60.9%)|40/40 (100.0%)|21 / 18|1/8 (12.5%)|445341|
|ctx_shared_aux_off|8/8|143/1177|34/64 (53.1%)|34/34 (100.0%)|34/64 (53.1%)|40/40 (100.0%)|20 / 14|0/8 (0.0%)|487601|
|ctx_shared_capnet_off|8/8|0/1920|0/64 (0.0%)|N/A (0/0)|0/64 (0.0%)|N/A (0/0)|0 / 0|0/8 (0.0%)|1198073|
|ctx_shared_both_off|8/8|0/1920|0/64 (0.0%)|N/A (0/0)|0/64 (0.0%)|N/A (0/0)|0 / 0|0/8 (0.0%)|1511377|

## 2. 八组逐组最终预测序列对照表

|group|true_8bit|ctx_shared_native|ctx_shared_aux_off|ctx_shared_capnet_off|ctx_shared_both_off|
|---|---|---|---|---|---|
|G0|00000000|000000?0|0000?0?0|????????|????????|
|G1|11111111|11??1??1|1?????11|????????|????????|
|G2|01010101|01010101|01010?01|????????|????????|
|G3|10101010|101???1?|1?101???|????????|????????|
|G4|00001111|000011??|0000???1|????????|????????|
|G5|11110000|11??0???|1?????00|????????|????????|
|G6|01101001|011?????|011?????|????????|????????|
|G7|10010110|100????0|100?????|????????|????????|

## 3. 完整性与跨进程隔离核验（32/32）

- Same-VA Disjoint-PA 通过数：**32/32**
- Python 大整数 Oracle 通过数：**32/32**
- 上下文切换边界 `weight_hash` 保持率：**32/32** 组 100% 保持
