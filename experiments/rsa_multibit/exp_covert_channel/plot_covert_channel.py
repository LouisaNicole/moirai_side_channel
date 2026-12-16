"""
论文级可修改绘图脚本：Phase 7 同核跨地址空间隐蔽信道 (Covert Channel, M* = 12, 512-bit x 3-Seed)
读取:
  - results/covert_summary.csv
  - results/covert_multiseed_summary.csv
输出 (默认同时保存 PNG 与 PDF):
  - plots/fig1_covert_ablation.{png,pdf}     : 4 配置 (Native/Aux-Off/CaPNet-Off/Both-Off) 经验互信息速率与 BER 柱状图
  - plots/fig2_covert_noise_curve.{png,pdf}  : 3-Seed (1,536 bit/档) 后台干扰率 (0%..40%) 下的 BER 与经验互信息速率误差棒曲线
"""

from pathlib import Path
import csv
import numpy as np
import matplotlib.pyplot as plt

# ==============================================================================
# 1. 可自定义绘图样式配置区 (后续修改字体/颜色/尺寸只需改这里)
# ==============================================================================
CFG = {
    "dpi": 300,
    "font_family": "DejaVu Sans",
    "font_size": 11,
    "title_size": 12,
    "label_size": 11,
    "legend_size": 9.2,
    "save_formats": ("png", "pdf"),
    "ablation_order": [
        ("noise0_native",     "Native\n(CaPNet+Aux)", "#1f77b4"),
        ("noise0_aux_off",    "Aux-Off\n(CaPNet-only)", "#2ca02c"),
        ("noise0_capnet_off", "CaPNet-Off\n(Aux-only)", "#ff7f0e"),
        ("noise0_both_off",   "Both-Off\n(No Prefetch)", "#7f7f7f"),
    ],
}

plt.rcParams.update({
    "font.family": CFG["font_family"],
    "font.size": CFG["font_size"],
    "axes.titlesize": CFG["title_size"],
    "axes.labelsize": CFG["label_size"],
    "legend.fontsize": CFG["legend_size"],
    "axes.grid": True,
    "grid.alpha": 0.3,
    "grid.linestyle": "--",
})

ROOT = Path(__file__).resolve().parent
SUMMARY_CSV = ROOT / "results" / "covert_summary.csv"
MULTISEED_CSV = ROOT / "results" / "covert_multiseed_summary.csv"
OUT_DIR = ROOT / "plots"
OUT_DIR.mkdir(exist_ok=True)


def load_csv(path: Path):
    with path.open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def save_fig(fig, stem: str):
    for ext in CFG["save_formats"]:
        out = OUT_DIR / f"{stem}.{ext}"
        fig.savefig(out, dpi=CFG["dpi"], bbox_inches="tight")
        print(f"Saved: {out}")


def plot_fig1_ablation(smap):
    """Fig 1: 无噪声 2x2 消融 (Empirical Mutual Information Rate & BER)"""
    labels, caps_burst, caps_sust, bers, colors = [], [], [], [], []
    for rid, lbl, col in CFG["ablation_order"]:
        if rid not in smap:
            continue
        r = smap[rid]
        labels.append(lbl)
        caps_burst.append(float(r["burst_mi_rate_kbps"]))
        caps_sust.append(float(r["sustained_mi_rate_kbps"]))
        bers.append(float(r["ber_pct"]))
        colors.append(col)

    x = np.arange(len(labels))
    w = 0.35
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.2, 4.1))

    b1 = ax1.bar(x - w / 2, caps_burst, width=w, color="#1f77b4", label="Burst Empirical MI Rate (@4 GHz)")
    b2 = ax1.bar(x + w / 2, caps_sust,  width=w, color="#aec7e8", edgecolor="#1f77b4", label="Sustained Empirical MI Rate (incl. Recheck)")
    for bars in (b1, b2):
        for bar in bars:
            h = bar.get_height()
            ax1.text(bar.get_x() + bar.get_width() / 2, h + max(caps_burst + [10]) * 0.02,
                     f"{h:.0f}", ha="center", va="bottom", fontsize=8.5)
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels)
    ax1.set_ylim(0, max(caps_burst + [100]) * 1.18)
    ax1.set_ylabel("Empirical Mutual Info Rate (kbps @ 4 GHz)")
    ax1.set_title("(a) Covert Channel Empirical MI Rate (512-bit, 2x2 Ablation)")
    ax1.legend(frameon=True)

    b3 = ax2.bar(x, bers, width=0.52, color=colors)
    for bar in b3:
        h = bar.get_height()
        ax2.text(bar.get_x() + bar.get_width() / 2, h + 1.5, f"{h:.1f}%", ha="center", va="bottom", fontsize=9)
    ax2.axhline(50.0, color="#d62728", linestyle="--", linewidth=1.2, label="Random Guess (50% BER)")
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels)
    ax2.set_ylim(0, 62)
    ax2.set_ylabel("Bit Error Rate (%)")
    ax2.set_title("(b) Bit Error Rate (BER) under Zero Noise")
    ax2.legend(loc="upper left", frameon=True)

    fig.tight_layout()
    save_fig(fig, "fig1_covert_ablation")
    plt.close(fig)


def plot_fig2_noise_curve(ms_rows):
    """Fig 2: 3-Seed (1,536 bit/档) 后台干扰率 (0..40%) -> BER & Empirical MI Rate (Mean ± Std)"""
    rows = sorted(ms_rows, key=lambda r: int(r["noise_pct"]))
    xs = [int(r["noise_pct"]) for r in rows]
    ber_m = [float(r["ber_mean_pct"]) for r in rows]
    ber_s = [float(r["ber_std_pct"]) for r in rows]
    bmi_m = [float(r["burst_mi_mean_kbps"]) for r in rows]
    bmi_s = [float(r["burst_mi_std_kbps"]) for r in rows]
    smi_m = [float(r["sustained_mi_mean_kbps"]) for r in rows]
    smi_s = [float(r["sustained_mi_std_kbps"]) for r in rows]

    fig, ax1 = plt.subplots(figsize=(7.2, 4.4))
    l1 = ax1.errorbar(xs, ber_m, yerr=ber_s, color="#d62728", marker="o", linewidth=2.2,
                      markersize=6.5, capsize=4, label="BER Mean ± Std (%)")
    ax1.set_xlabel("Background Interference Event Probability (%)")
    ax1.set_ylabel("Bit Error Rate (%)", color="#d62728")
    ax1.tick_params(axis="y", labelcolor="#d62728")
    ax1.set_ylim(-2, max([m + s for m, s in zip(ber_m, ber_s)] + [35]) * 1.2)
    ax1.set_xticks(xs)

    ax2 = ax1.twinx()
    ax2.grid(False)
    l2 = ax2.errorbar(xs, bmi_m, yerr=bmi_s, color="#1f77b4", marker="s", linestyle="-",
                      linewidth=2.2, markersize=6.0, capsize=4, label="Burst Empirical MI Rate (kbps)")
    l3 = ax2.errorbar(xs, smi_m, yerr=smi_s, color="#2ca02c", marker="^", linestyle="--",
                      linewidth=2.0, markersize=6.0, capsize=4, label="Sustained Empirical MI Rate (kbps)")
    ax2.set_ylabel("Empirical Mutual Info Rate (kbps @ 4 GHz)", color="#1f77b4")
    ax2.tick_params(axis="y", labelcolor="#1f77b4")
    ax2.set_ylim(0, max([m + s for m, s in zip(bmi_m, bmi_s)] + [100]) * 1.2)

    handles = [l1, l2, l3]
    labels = [h.get_label() for h in handles]
    ax1.legend(handles, labels, loc="upper right", frameon=True)
    ax1.set_title("Cross-ASID Covert Channel Resilience (3 Seeds × 512 bits, Mean ± Std)")
    fig.tight_layout()
    save_fig(fig, "fig2_covert_noise_curve")
    plt.close(fig)


def main():
    smap = {r["run_id"]: r for r in load_csv(SUMMARY_CSV)}
    ms_rows = load_csv(MULTISEED_CSV)
    plot_fig1_ablation(smap)
    if ms_rows:
        plot_fig2_noise_curve(ms_rows)
    print("All covert channel figures generated successfully.")


if __name__ == "__main__":
    main()
