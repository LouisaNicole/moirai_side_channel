# Phase 6 八比特 `2W_S3_4Pat` 完整 2×2 组件消融报告（`native` / `aux_off` / `capnet_off` / `both_off`）

沿用 `phase6_eight_bit_2w_s3_4pat` 同一构建（`build/shared_prefix`）、同一八组输入（`G0..G7`）、同一搜索预算（2W + 4-Pat + 128p `reverse10`）与同一评分规则，原样保留既有 `native` 与 `aux_off` 结果，新增 `capnet_off` 与 `both_off` 各 8 次单次连续仿真。

## 1. 完整 2×2 消融核心总表

|configuration|capnet_on|aux_on|completed_runs|calib0_grid_hits|s2_locked|valid_coverage|valid_accuracy|conservative_accuracy|raw_classified_accuracy|unstable_positions|exact_8bit_groups|total_cycles_range|avg_cycles_per_bit|
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
|native|1|1|8/8|130/1555 (8.36%)|40/64 (62.5%)|40/64 (62.5%)|40/40 (100.0%)|40/64 (62.5%)|40/40 (100.0%)|0|2/8 (25.0%)|1225018 ~ 2542214|246162|
|aux_off|1|0|8/8|242/1410 (17.16%)|46/64 (71.9%)|46/64 (71.9%)|46/46 (100.0%)|46/64 (71.9%)|46/46 (100.0%)|0|1/8 (12.5%)|1027759 ~ 2819232|278791|
|capnet_off|0|1|8/8|0/2560 (0.00%)|0/64 (0.0%)|0/64 (0.0%)|NOT_DEFINED|0/64 (0.0%)|NOT_DEFINED|0|0/8 (0.0%)|3028662 ~ 3350130|398569|
|both_off|0|0|8/8|0/2560 (0.00%)|0/64 (0.0%)|0/64 (0.0%)|NOT_DEFINED|0/64 (0.0%)|NOT_DEFINED|0|0/8 (0.0%)|3733049 ~ 4049463|486531|

## 2. 八组逐组最终预测序列对照表

|group|true_8bit|native|aux_off|capnet_off|both_off|
|---|---|---|---|---|---|
|G0|00000000|0??00000|0?????0?|????????|????????|
|G1|11111111|111?1?1?|11??1111|????????|????????|
|G2|01010101|0???0??1|0?010101|????????|????????|
|G3|10101010|10101010|10101010|????????|????????|
|G4|00001111|0??01???|0??01111|????????|????????|
|G5|11110000|111?00??|11??0000|????????|????????|
|G6|01101001|0??????1|0?10100?|????????|????????|
|G7|10010110|10010110|100?01??|????????|????????|

## 3. 32/32 Python 大整数 Oracle 核验

```json
{
  "oracle_pass_count": 32,
  "oracle_total": 32,
  "oracle_all_pass": true,
  "oracle_checks": {
    "G0_native": "PASS",
    "G0_aux_off": "PASS",
    "G0_capnet_off": "PASS",
    "G0_both_off": "PASS",
    "G1_native": "PASS",
    "G1_aux_off": "PASS",
    "G1_capnet_off": "PASS",
    "G1_both_off": "PASS",
    "G2_native": "PASS",
    "G2_aux_off": "PASS",
    "G2_capnet_off": "PASS",
    "G2_both_off": "PASS",
    "G3_native": "PASS",
    "G3_aux_off": "PASS",
    "G3_capnet_off": "PASS",
    "G3_both_off": "PASS",
    "G4_native": "PASS",
    "G4_aux_off": "PASS",
    "G4_capnet_off": "PASS",
    "G4_both_off": "PASS",
    "G5_native": "PASS",
    "G5_aux_off": "PASS",
    "G5_capnet_off": "PASS",
    "G5_both_off": "PASS",
    "G6_native": "PASS",
    "G6_aux_off": "PASS",
    "G6_capnet_off": "PASS",
    "G6_both_off": "PASS",
    "G7_native": "PASS",
    "G7_aux_off": "PASS",
    "G7_capnet_off": "PASS",
    "G7_both_off": "PASS"
  }
}
```
