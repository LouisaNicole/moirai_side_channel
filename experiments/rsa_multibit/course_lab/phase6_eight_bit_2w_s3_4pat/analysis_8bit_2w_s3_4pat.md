# Phase 6 八比特 `2W_S3_4Pat`（4 波形正交 S3 模板库）对比分析报告

## 1. 核心 A/B 对比总表（`Baseline_2W` vs `2W_S3(2-Pat)` vs `2W_S3_4Pat(4-Pat)`）

|variant|configuration|completed_runs|valid_coverage|valid_accuracy|conservative_accuracy|raw_classified_accuracy|unstable_positions|exact_8bit_groups|total_cycles_range|avg_cycles_per_bit|
|---|---|---|---|---|---|---|---|---|---|---|
|Baseline_2W(15-blk)|native|8/8|20/64 (31.2%)|19/20 (95.0%)|19/64 (29.7%)|20/21 (95.2%)|1|0/8 (0.0%)|2777101 ~ 3300154|376851|
|2W_S3(2-Pat)|native|8/8|34/64 (53.1%)|34/34 (100.0%)|34/64 (53.1%)|38/38 (100.0%)|4|0/8 (0.0%)|1542722 ~ 2363678|238582|
|2W_S3_4Pat(4-Pat)|native|8/8|40/64 (62.5%)|40/40 (100.0%)|40/64 (62.5%)|40/40 (100.0%)|0|2/8 (25.0%)|1225018 ~ 2542214|246162|
|Baseline_2W(15-blk)|aux_off|8/8|37/64 (57.8%)|36/37 (97.3%)|36/64 (56.2%)|36/37 (97.3%)|0|0/8 (0.0%)|2763921 ~ 3543995|392011|
|2W_S3(2-Pat)|aux_off|8/8|37/64 (57.8%)|37/37 (100.0%)|37/64 (57.8%)|37/37 (100.0%)|0|1/8 (12.5%)|1861430 ~ 2732969|270984|
|2W_S3_4Pat(4-Pat)|aux_off|8/8|46/64 (71.9%)|46/46 (100.0%)|46/64 (71.9%)|46/46 (100.0%)|0|1/8 (12.5%)|1027759 ~ 2819232|278791|

`avg_cycles_per_bit` 是八组总模拟周期除以 64 个计划位，包含未判定位。15-block 基线缺少完整原始检查点时，按历史报告 `phase6_eight_bit/analysis_8bit.md` 的八组逐组周期重算。

## 2. 4 组正交波形分波形贡献与准确率（`P0/P1/P2/P3`）

|configuration|pattern|attempts|all5_miss|total_locked|valid_locked|valid_accuracy|unstable|
|---|---|---|---|---|---|---|---|
|native|P0_FWD|104|69/104 (66.3%)|28|28|28/28 (100.0%)|0|
|native|P1_REV|76|63/76 (82.9%)|9|9|9/9 (100.0%)|0|
|native|P2_ALT_FWD|67|64/67 (95.5%)|3|3|3/3 (100.0%)|0|
|native|P3_ALT_REV|64|64/64 (100.0%)|0|0|NOT_DEFINED|0|
|aux_off|P0_FWD|99|45/99 (45.5%)|30|30|30/30 (100.0%)|0|
|aux_off|P1_REV|69|55/69 (79.7%)|8|8|8/8 (100.0%)|0|
|aux_off|P2_ALT_FWD|61|46/61 (75.4%)|8|8|8/8 (100.0%)|0|
|aux_off|P3_ALT_REV|53|51/53 (96.2%)|0|0|NOT_DEFINED|0|

## 3. 8 组逐组完整预测序列并排对照表（`0=P0_FWD, 1=P1_REV, 2=P2_ALT_FWD, 3=P3_ALT_REV, -=NONE`）

|group|true_8bit|nat_2w_s3|nat_4pat|nat_pat|nat_delta|aux_2w_s3|aux_4pat|aux_pat|aux_delta|
|---|---|---|---|---|---|---|---|---|---|
|G0|00000000|0?000?0?|0??00000|0--00110|1|0??00?0?|0?????0?|0-----0-|-2|
|G1|11111111|111??111|111?1?1?|000-0-1-|-1|111111??|11??1111|00--0000|0|
|G2|01010101|0???????|0???0??1|0---0--0|2|0?01????|0?010101|0-002211|4|
|G3|10101010|101??0?0|10101010|00022000|3|101??0??|10101010|00000110|4|
|G4|00001111|0?001111|0??01???|0--11---|-4|0??01???|0??01111|0--22211|3|
|G5|11110000|111?????|111?00??|000-00--|2|111???00|11??0000|00--0020|1|
|G6|01101001|0???????|0??????1|0------0|1|0?1???01|0?10100?|0-02200-|2|
|G7|10010110|100101??|10010110|00021111|2|10010110|100?01??|000-11--|-3|

## 4. Python 大整数 Oracle 与只读完整性核验

```json
{
  "oracle_checks": {
    "G0_native": "PASS",
    "G0_aux_off": "PASS",
    "G1_native": "PASS",
    "G1_aux_off": "PASS",
    "G2_native": "PASS",
    "G2_aux_off": "PASS",
    "G3_native": "PASS",
    "G3_aux_off": "PASS",
    "G4_native": "PASS",
    "G4_aux_off": "PASS",
    "G5_native": "PASS",
    "G5_aux_off": "PASS",
    "G6_native": "PASS",
    "G6_aux_off": "PASS",
    "G7_native": "PASS",
    "G7_aux_off": "PASS"
  },
  "readonly_protection": {
    "status": "PASS",
    "file_count": 45412,
    "symlink_count": 1,
    "symlinks_unchanged": true,
    "total_bytes": 4375274640,
    "root_availability_equal": true,
    "changed_or_removed_count": 0,
    "added_count": 0
  }
}
```
