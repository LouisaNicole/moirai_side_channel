"""
论文级可修改绘图脚本：Phase 7 同核跨地址空间 8-bit RSA 侧信道攻击结果
读取 (全部只读引用，不修改任何原始数据):
  - cross_asid_2pat_3w/results/summary_phase7_2x2_ablation.csv
  - cross_asid_2pat_3w_multistart/results/summary_p7_multistart.csv
输出 (PNG + PDF):
  - plots/fig1_rsa_2x2_ablation.{png,pdf}          : Phase 7 完整 2x2 消融对比 (区分有效判定率/总体正确率/期望准确率基线)
  - plots/fig2_rsa_multistart_aggregation.{png,pdf}: 单次 vs 4-Start 一致并集 vs 4-Start 多数投票对比
"""

from pathlib import Path
import csv
import re
import numpy as np
import matplotlib.pyplot as plt

# ==============================================================================
# 1. 可自定义绘图样式配置区 (后续修改字体/颜色/尺寸只需改这里)
# ==============================================================================
CFG = {
    "dpi": 300,
    "font_family": "DejaVu Sans",
    "font_size": 10.5,
    "title_size": 11.5,
    "label_size": 10.5,
    "legend_size": 8.8,
    "save_formats": ("png", "pdf"),
}

plt.rcParams.update({
    "font.family": CFG["font_family"],
    "font.size": CFG["font_size"],
    "axes.titlesize": CFG["title_size"],
    "axes.labelsize": CFG["label_size"],
    "legend.fontsize": CFG["legend_size"],
    "axes.grid": True,
    "grid.alpha": 0.28,
    "grid.linestyle": "--",
})

ROOT = Path(__file__).resolve().parent
ABLATION_CSV = ROOT / "cross_asid_2pat_3w" / "results" / "summary_phase7_2x2_ablation.csv"
MULTI_CSV = ROOT / "cross_asid_2pat_3w_multistart" / "results" / "summary_p7_multistart.csv"
OUT_DIR = ROOT / "plots"
OUT_DIR.mkdir(exist_ok=True)


def load_csv(path: Path):
    with path.open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def parse_frac_pct(text: str):
    """Parse strings like '39/64 (60.9%)' -> (39, 64, 60.9); returns (0, 0, np.nan) for N/A."""
    m = re.search(r"(\d+)/(\d+)\s*\(([\d.]+)%\)", text)
    if not m:
        return 0, 0, np.nan
    return int(m.group(1)), int(m.group(2)), float(m.group(3))


def save_fig(fig, stem: str):
    for ext in CFG["save_formats"]:
        out = OUT_DIR / f"{stem}.{ext}"
        fig.savefig(out, dpi=CFG["dpi"], bbox_inches="tight")
        print(f"Saved: {out}")


def plot_fig1_ablation(rows):
    """Fig 1: Phase 7 Cross-ASID 8-bit RSA 2x2 Ablation"""
    rmap = {r["configuration"]: r for r in rows}
    specs = [
        ("ctx_shared_native",     "Native\n(CaPNet+Aux)"),
        ("ctx_shared_aux_off",    "Aux-Off\n(CaPNet-only)"),
        ("ctx_shared_capnet_off", "CaPNet-Off\n(Aux-only)"),
        ("ctx_shared_both_off",   "Both-Off\n(No Prefetch)"),
    ]
    labels, covs, overalls, expecteds, cond_txts = [], [], [], [], []
    for key, lbl in specs:
        r = rmap[key]
        v_num, v_den, v_pct = parse_frac_pct(r["valid_decision_rate"])
        c_num, c_den, c_pct = parse_frac_pct(r["overall_accuracy"])
        _, _, cond_pct = parse_frac_pct(r["valid_sample_accuracy"])
        undecided = v_den - v_num
        exp_pct = 100.0 * (c_num + 0.5 * undecided) / v_den if v_den else 50.0
        labels.append(lbl)
        covs.append(v_pct)
        overalls.append(c_pct)
        expecteds.append(exp_pct)
        cond_txts.append("Cond: N/A" if np.isnan(cond_pct) else f"Cond: {cond_pct:.0f}%")

    x = np.arange(len(labels))
    w = 0.25
    fig, ax = plt.subplots(figsize=(8.6, 4.4))

    b1 = ax.bar(x - w, covs, width=w, color="#1f77b4", label="Valid Decision Rate (Coverage)")
    b2 = ax.bar(x, overalls, width=w, color="#2ca02c", label="Overall Accuracy (Undecided = Error)")
    b3 = ax.bar(x + w, expecteds, width=w, color="#ffbb78", edgecolor="#ff7f0e",
                hatch="//", label="Expected Acc. w/ Random Guess (Baseline)")

    for bars in (b1, b2, b3):
        for bar in bars:
            h = bar.get_height()
            ax.text(bar.get_x() + bar.get_width() / 2, h + 1.5, f"{h:.1f}%",
                    ha="center", va="bottom", fontsize=8.0)

    # Annotate Conditional Accuracy cleanly at top
    for xi, txt in zip(x, cond_txts):
        ax.text(xi, 106.0, txt, ha="center", va="center", fontsize=8.3,
                color="#333333", bbox=dict(boxstyle="round,pad=0.22", facecolor="#f5f5f5", edgecolor="#cccccc"))

    ax.axhline(50.0, color="#d62728", linestyle="--", linewidth=1.2, alpha=0.85, label="Random Guess Baseline (50%)")
    ax.set_xticks(x)
    ax.set_xticklabels(labels)
    ax.set_ylim(0, 118)
    ax.set_yticks([0, 20, 40, 60, 80, 100])
    ax.set_ylabel("Percentage (%)")
    ax.set_title("Cross-ASID 8-bit RSA Side-Channel: 2x2 Prefetcher Ablation (Single Run, 64 Bits/Config)")
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.16), ncol=2, frameon=True)
    fig.tight_layout()
    save_fig(fig, "fig1_rsa_2x2_ablation")
    plt.close(fig)


def plot_fig2_multistart(rows):
    """Fig 2: Single Run vs 4-Start Unanimous Union vs 4-Start Majority Vote"""
    rmap = {(r["configuration"], r["mode"]): r for r in rows}
    modes = [
        ("Single_Run_1 (run1_baseline_0p)", "Single Run\n(Baseline)"),
        ("Union_1..4_Runs",                 "4-Start\nUnanimous Union"),
        ("MajorityVote_1..4_Runs",          "4-Start\nMajority Vote"),
    ]

    fig, axes = plt.subplots(1, 2, figsize=(11.6, 4.5), sharey=True)
    for ax, (conf, title) in zip(
        axes,
        [
            ("ctx_shared_native",  "(a) Moirai Native (CaPNet + Aux)"),
            ("ctx_shared_aux_off", "(b) Moirai CaPNet-only (Aux Off)"),
        ],
    ):
        labels, covs, overalls, conds, exacts = [], [], [], [], []
        for mkey, mlbl in modes:
            r = rmap[(conf, mkey)]
            _, _, v_pct = parse_frac_pct(r["valid_coverage"])
            _, _, cond_pct = parse_frac_pct(r["valid_accuracy"])
            _, _, ov_pct = parse_frac_pct(r["conservative_accuracy"])
            _, _, ex_pct = parse_frac_pct(r["exact_8bit_groups"])
            labels.append(mlbl)
            covs.append(v_pct)
            overalls.append(ov_pct)
            conds.append(cond_pct)
            exacts.append(ex_pct)

        x = np.arange(len(labels))
        w = 0.20
        b1 = ax.bar(x - 1.5 * w, covs,     width=w, color="#1f77b4", label="Valid Decision Rate")
        b2 = ax.bar(x - 0.5 * w, conds,    width=w, color="#9467bd", label="Conditional Accuracy")
        b3 = ax.bar(x + 0.5 * w, overalls, width=w, color="#2ca02c", label="Overall Accuracy")
        b4 = ax.bar(x + 1.5 * w, exacts,   width=w, color="#ff7f0e", label="Exact 8-bit Group Match")

        for bars in (b1, b2, b3, b4):
            for bar in bars:
                h = bar.get_height()
                ax.text(bar.get_x() + bar.get_width() / 2, h + 1.5, f"{h:.1f}%",
                        ha="center", va="bottom", fontsize=7.6)

        ax.set_xticks(x)
        ax.set_xticklabels(labels)
        ax.set_ylim(0, 118)
        ax.set_yticks([0, 20, 40, 60, 80, 100])
        ax.set_title(title)

    axes[0].set_ylabel("Percentage (%)")
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper center", bbox_to_anchor=(0.5, 1.03), ncol=4, frameon=False)
    fig.suptitle("Cross-ASID 8-bit RSA Recovery: Single Run vs. 4-Start Multi-State Aggregation", y=1.10, fontsize=12)
    fig.tight_layout()
    save_fig(fig, "fig2_rsa_multistart_aggregation")
    plt.close(fig)


def main():
    plot_fig1_ablation(load_csv(ABLATION_CSV))
    plot_fig2_multistart(load_csv(MULTI_CSV))
    print("All RSA side-channel figures generated successfully.")


if __name__ == "__main__":
    main()
