"""
论文级可修改绘图脚本：Access Granularity Sensitivity and Non-Monotonic Behavior
(Phase 7 Same-Core Cross-ASID, Tested Load Counts L in {0,1,2,4,6,8,12,16,20,24,32,48,64})

遵循严谨可视化原则:
  1. 保留全部原始离散测点与非单调反弹，不做任何单调拟合或平滑；
  2. 连线仅作视觉辅助 (visual guide)，不暗示未测点取值；
  3. 仅绘制严格满足 locked=1 & stable=1 的有效样本 (CaPNet-Off 基线为全样本)，图例标注有效样本量范围；
  4. 背景仅以描述性区间标注 Baseline / Non-Monotonic Transition / Observed Saturation，不标为理论边界。

读取:
  - results/granularity_summary.csv
  - results/granularity_trials.csv
输出 (PNG + PDF):
  - plots/fig1_granularity_miss_rate.{png,pdf}
  - plots/fig2_granularity_latency.{png,pdf}
  - plots/fig3_latency_distribution.{png,pdf}
"""

from pathlib import Path
import csv
import numpy as np
import matplotlib.pyplot as plt

# ==============================================================================
# 1. 可自定义绘图样式配置区 (后续修改字体/颜色/尺寸/区间标注只需改这里)
# ==============================================================================
CFG = {
    "dpi": 300,
    "font_family": "DejaVu Sans",
    "font_size": 10.5,
    "title_size": 11.5,
    "label_size": 10.5,
    "legend_size": 8.8,
    "guide_line_width": 1.4,     # 视觉辅助连线宽度
    "guide_line_alpha": 0.65,    # 视觉辅助连线透明度
    "marker_size": 6.2,
    "threshold_cycles": 70,      # 在线判定阈值 (cycles)
    "cdf_compare_load": 24,      # Fig 3 对比所用的已测高负载点 (可改为 12 / 16 / 24)
    "save_formats": ("png", "pdf"),
    "styles": {
        "ctx_shared_native":     {"label": "Moirai Native (CaPNet+Aux)", "color": "#1f77b4", "marker": "o", "ls": "-"},
        "ctx_shared_aux_off":    {"label": "Moirai CaPNet-only (Aux Off)", "color": "#d62728", "marker": "s", "ls": "--"},
        "ctx_shared_capnet_off": {"label": "Baseline (CaPNet Off)",        "color": "#7f7f7f", "marker": "^", "ls": ":"},
    },
    "mode_titles": {
        "cross_page": "(a) Cross-Page Victim Loads",
        "same_page":  "(b) Same-Page Victim Loads",
    },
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
SUMMARY_CSV = ROOT / "results" / "granularity_summary.csv"
TRIALS_CSV = ROOT / "results" / "granularity_trials.csv"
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


def add_descriptive_regions(ax, text_y: float):
    """添加三个描述性实验观察区间（仅描述已测点行为，不代表理论边界）"""
    ax.axvspan(0.5, 7.0, color="#fff2cc", alpha=0.38, zorder=0)
    ax.axvspan(7.0, 66.0, color="#eaf4ea", alpha=0.30, zorder=0)
    ax.text(0.8, text_y, "Transition\n(1<=L<=6)", ha="left", va="center",
            fontsize=8.0, color="#8a6d3b", style="italic")
    ax.text(36.5, text_y, "Observed Saturation Region (Tested L >= 8)", ha="center", va="center",
            fontsize=8.4, color="#2e6b2e", style="italic")


def format_n_range(sub):
    ns = [int(r["n_valid"]) for r in sub]
    nt = int(sub[0]["n_total"])
    lo, hi = min(ns), max(ns)
    return f"n={lo}/{nt}" if lo == hi else f"n={lo}-{hi}/{nt}"


def plot_fig1_miss_rate(summary_rows):
    """Fig 1: Access Granularity Sensitivity (Valid-Sample S7 Miss Rate vs Tested Load Count)"""
    fig, axes = plt.subplots(1, 2, figsize=(11.6, 4.4), sharey=True)
    for ax, mode in zip(axes, ("cross_page", "same_page")):
        add_descriptive_regions(ax, 114.0)
        for conf, st in CFG["styles"].items():
            sub = sorted(
                [r for r in summary_rows if r["mode"] == mode and r["configuration"] == conf and int(r["n_valid"]) > 0],
                key=lambda r: int(r["load_count"]),
            )
            if not sub:
                continue
            xs = [int(r["load_count"]) for r in sub]
            ys = [float(r["miss_rate_pct"]) for r in sub]
            lbl = f"{st['label']} ({format_n_range(sub)})"
            ax.plot(
                xs, ys,
                color=st["color"], linestyle=st["ls"],
                linewidth=CFG["guide_line_width"], alpha=CFG["guide_line_alpha"], zorder=2,
            )
            ax.scatter(
                xs, ys,
                label=lbl, color=st["color"], marker=st["marker"],
                s=CFG["marker_size"] ** 2, zorder=3,
            )
        ax.set_title(CFG["mode_titles"][mode])
        ax.set_xlabel("Tested Victim Load Count ($L$, lines are visual guides only)")
        ax.set_xlim(-2, 66)
        ax.set_ylim(-5, 126)
        ax.set_yticks([0, 20, 40, 60, 80, 100])
        ax.set_xticks([0, 4, 8, 12, 16, 20, 24, 32, 48, 64])
        ax.legend(loc="lower right", frameon=True, framealpha=0.92)
    axes[0].set_ylabel("Valid-Sample S7 Miss Rate (%)")
    fig.suptitle("Access Granularity Sensitivity and Non-Monotonic Behavior (Cross-ASID)", y=1.02, fontsize=12.5)
    fig.tight_layout()
    save_fig(fig, "fig1_granularity_miss_rate")
    plt.close(fig)


def plot_fig2_latency(summary_rows):
    """Fig 2: S7 Probe Latency (Median & IQR across Valid Samples)"""
    fig, axes = plt.subplots(1, 2, figsize=(11.6, 4.4), sharey=True)
    for ax, mode in zip(axes, ("cross_page", "same_page")):
        add_descriptive_regions(ax, 258.0)
        for conf, st in CFG["styles"].items():
            sub = sorted(
                [r for r in summary_rows if r["mode"] == mode and r["configuration"] == conf and int(r["n_valid"]) > 0],
                key=lambda r: int(r["load_count"]),
            )
            if not sub:
                continue
            xs = [int(r["load_count"]) for r in sub]
            med = [float(r["median_lat"]) for r in sub]
            p25 = [float(r["p25_lat"]) for r in sub]
            p75 = [float(r["p75_lat"]) for r in sub]
            lbl = f"{st['label']} ({format_n_range(sub)})"
            ax.plot(
                xs, med,
                color=st["color"], linestyle=st["ls"],
                linewidth=CFG["guide_line_width"], alpha=CFG["guide_line_alpha"], zorder=2,
            )
            ax.scatter(
                xs, med,
                label=lbl, color=st["color"], marker=st["marker"],
                s=CFG["marker_size"] ** 2, zorder=3,
            )
            ax.fill_between(xs, p25, p75, color=st["color"], alpha=0.12, zorder=1)
        ax.axhline(CFG["threshold_cycles"], color="#ff7f0e", linestyle="--", linewidth=1.3,
                   label=f"Online Decision Threshold ({CFG['threshold_cycles']} cyc)")
        ax.set_title(CFG["mode_titles"][mode])
        ax.set_xlabel("Tested Victim Load Count ($L$, lines are visual guides only)")
        ax.set_xlim(-2, 66)
        ax.set_ylim(0, 285)
        ax.set_yticks([0, 50, 100, 150, 200, 250])
        ax.set_xticks([0, 4, 8, 12, 16, 20, 24, 32, 48, 64])
        ax.legend(loc="lower right", frameon=True, framealpha=0.92)
    axes[0].set_ylabel("Valid-Sample S7 Probe Latency (Cycles, Median & IQR)")
    fig.suptitle("Empirical Probe Latency Response vs. Tested Victim Load Count", y=1.02, fontsize=12.5)
    fig.tight_layout()
    save_fig(fig, "fig2_granularity_latency")
    plt.close(fig)


def plot_fig3_distribution(trial_rows):
    """Fig 3: Empirical Latency CDF at Baseline (L=0) vs Observed Saturation Point (L=24)"""
    L_hi = CFG["cdf_compare_load"]
    fig, axes = plt.subplots(1, 2, figsize=(10.8, 4.1))
    for ax, conf, title in zip(
        axes,
        ("ctx_shared_native", "ctx_shared_aux_off"),
        ("(a) Moirai Native (Cross-Page, Valid Samples)", "(b) Moirai CaPNet-only (Cross-Page, Valid Samples)"),
    ):
        l0 = sorted(
            int(r["s7_latency"]) for r in trial_rows
            if r["mode"] == "cross_page" and r["configuration"] == conf
            and int(r["load_count"]) == 0 and int(r["locked"]) == 1 and int(r["stable"]) == 1
        )
        l1 = sorted(
            int(r["s7_latency"]) for r in trial_rows
            if r["mode"] == "cross_page" and r["configuration"] == conf
            and int(r["load_count"]) == L_hi and int(r["locked"]) == 1 and int(r["stable"]) == 1
        )
        if l0:
            ax.step(l0, np.linspace(0, 1, len(l0), endpoint=True), where="post",
                    color="#1f77b4", linewidth=2.2, label=f"Baseline ($L=0$, valid n={len(l0)}/16)")
        if l1:
            ax.step(l1, np.linspace(0, 1, len(l1), endpoint=True), where="post",
                    color="#d62728", linewidth=2.2, linestyle="--", label=f"Observed Saturation ($L={L_hi}$, valid n={len(l1)}/16)")
        ax.axvline(CFG["threshold_cycles"], color="#ff7f0e", linestyle=":", linewidth=1.6,
                   label=f"Online Decision Threshold ({CFG['threshold_cycles']} cyc)")
        ax.set_title(title)
        ax.set_xlabel("S7 Probe Latency (Cycles)")
        ax.set_ylabel("Empirical CDF")
        ax.set_ylim(-0.05, 1.05)
        ax.legend(loc="lower right", frameon=True)
    fig.suptitle("Empirical S7 Probe Latency Separation: Baseline vs. Observed Saturation", y=1.02, fontsize=12)
    fig.tight_layout()
    save_fig(fig, "fig3_latency_distribution")
    plt.close(fig)


def main():
    summary_rows = load_csv(SUMMARY_CSV)
    trial_rows = load_csv(TRIALS_CSV)
    plot_fig1_miss_rate(summary_rows)
    plot_fig2_latency(summary_rows)
    plot_fig3_distribution(trial_rows)
    print("All figures generated successfully.")


if __name__ == "__main__":
    main()
