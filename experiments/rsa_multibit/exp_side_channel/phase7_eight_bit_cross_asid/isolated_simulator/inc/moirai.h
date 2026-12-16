/*
 * From Memorization to Generalization: A Practical Neural Network Prefetching Framework
 * 
 * This file implements the Moirai prefetcher as described in the ISCA 2026 paper.
 */

#ifndef MOIRAI_H
#define MOIRAI_H

#include "cache.h"
#include "prefetcher.h"
#include "p23.h"
#include <vector>
#include <string>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <random>
#include <map>
#include <sstream>
#include <iostream>
#include <cstring>
#include <numeric>
#include <cstdlib>
#include <memory>

struct MoiraiExp1;

// ============================================================
// Paper Table II parameters
// ============================================================
namespace moirai {
    static constexpr int INPUT_LENGTH    = 10;
    static constexpr int HT_ENTRIES      = 16;
    static constexpr int WINDOW_SIZE     = 5;
    static constexpr int N_TRAIN         = 131072;
    static constexpr int N_INF           = 2048;
    static constexpr int N_MIN_INF_LOSS  = 8192;
    static constexpr float L_TRAIN       = 0.5f;
    static constexpr float L_INF         = 0.01f;
    static constexpr float LEARNING_RATE = 0.00390625f;
    static constexpr int KERNEL_SIZE     = 3;
    static constexpr int NUM_LAYERS      = 3;
    static constexpr int CHANNELS[3]     = {8, 4, 2};
    static constexpr float DELTA_SCALE_DEFAULT = 0.2f;
    static inline float DELTA_SCALE_RUNTIME() {
        const char* v = std::getenv("MOIRAI_PF_DELTA_SCALE");
        return v ? std::atof(v) : DELTA_SCALE_DEFAULT;
    }
    static constexpr int SEQ_LEN         = INPUT_LENGTH;
    static constexpr bool VERBOSE_LOGS   = false;

    inline int env_override_int(const char* name, int default_value) {
        const char* value = std::getenv(name);
        if (value == nullptr)
            return default_value;
        char* end = nullptr;
        long parsed = std::strtol(value, &end, 10);
        if (end == value || *end != '\0')
            return default_value;
        return static_cast<int>(parsed);
    }

    inline float env_override_float(const char* name, float default_value) {
        const char* value = std::getenv(name);
        if (value == nullptr)
            return default_value;
        char* end = nullptr;
        float parsed = std::strtof(value, &end);
        if (end == value || *end != '\0')
            return default_value;
        return parsed;
    }

    inline int runtime_n_train() { return env_override_int("MOIRAI_PF_N_TRAIN", N_TRAIN); }
    inline int runtime_n_inf() { return env_override_int("MOIRAI_PF_N_INF", N_INF); }
    inline int runtime_n_min_inf_loss() { return env_override_int("MOIRAI_PF_N_MIN_INF_LOSS", N_MIN_INF_LOSS); }
    inline int runtime_n_max_train() { return env_override_int("MOIRAI_PF_N_MAX_TRAIN", 2048); }
    inline float runtime_l_train() { return env_override_float("MOIRAI_PF_L_TRAIN", L_TRAIN); }
    inline float runtime_l_inf() { return env_override_float("MOIRAI_PF_L_INF", L_INF); }
    inline float runtime_output_scale() { return env_override_float("MOIRAI_PF_OUTPUT_SCALE", 10.0f); }
    inline int runtime_output_mode() { return env_override_int("MOIRAI_PF_OUTPUT_MODE", 0); }
    inline float runtime_output_norm() { return env_override_float("MOIRAI_PF_OUTPUT_NORM", 20.0f); }
    inline bool runtime_act_pm1() { return env_override_int("MOIRAI_PF_ACT_PM1", 0) != 0; }
    inline int runtime_train_interval() { return env_override_int("MOIRAI_PF_TRAIN_INTERVAL", 64); }
    inline int runtime_train_batch() { return env_override_int("MOIRAI_PF_TRAIN_BATCH", 32); }
    inline bool runtime_train_on_delta_only() { return env_override_int("MOIRAI_PF_TRAIN_ON_DELTA_ONLY", 0) != 0; }
    inline bool runtime_use_momentum() { return env_override_int("MOIRAI_PF_USE_MOMENTUM", 0) != 0; }
    inline float runtime_momentum() { return env_override_float("MOIRAI_PF_MOMENTUM", 0.9f); }
    inline int runtime_fill_policy() { return env_override_int("MOIRAI_PF_FILL_POLICY", 1); }
    inline int runtime_aggr_med_radius() { return env_override_int("MOIRAI_PF_AGGR_MED_RADIUS", 2); }
    inline int runtime_aggr_low_radius() { return env_override_int("MOIRAI_PF_AGGR_LOW_RADIUS", 4); }
    inline int runtime_zero_target_mode() { return env_override_int("MOIRAI_PF_ZERO_TARGET_MODE", 0); }
    inline int runtime_zero_keep_stride() { return env_override_int("MOIRAI_PF_ZERO_KEEP_STRIDE", 4); }
    inline float runtime_zero_target_weight() { return env_override_float("MOIRAI_PF_ZERO_TARGET_WEIGHT", 1.0f); }
    inline bool runtime_filter_cache_hit() { return env_override_int("MOIRAI_PF_FILTER_CACHE_HIT", 1) != 0; }
    inline bool runtime_filter_delta_range() { return env_override_int("MOIRAI_PF_FILTER_DELTA_RANGE", 1) != 0; }
    inline bool runtime_verbose_logs() { return env_override_int("MOIRAI_PF_VERBOSE", VERBOSE_LOGS ? 1 : 0) != 0; }


    inline float runtime_kill_threshold() { return env_override_float("MOIRAI_PF_KILL_THRESHOLD", 0.0f); } // 0=disabled
    inline bool runtime_skip_radius_on_zero() { return env_override_int("MOIRAI_PF_SKIP_RADIUS_ZERO", 0) != 0; }
    inline bool runtime_stride_in_inference() { return env_override_int("MOIRAI_PF_STRIDE_IN_INF", 1) != 0; }
    inline bool runtime_nextline() { return env_override_int("MOIRAI_PF_NEXTLINE", 1) != 0; }
    inline bool runtime_nextline_train() { return env_override_int("MOIRAI_PF_NEXTLINE_TRAIN", 1) != 0; }
    inline int runtime_nextline_degree() { return env_override_int("MOIRAI_PF_NEXTLINE_DEGREE", 1); }
    inline int runtime_stride_degree() { return env_override_int("MOIRAI_PF_STRIDE_DEGREE", 1); }
    inline int runtime_fill_policy_all() { return env_override_int("MOIRAI_PF_FILL_ALL", 0); }
    inline float runtime_acc_throttle() { return env_override_float("MOIRAI_PF_ACC_THROTTLE", 0.20f); }
    inline int runtime_acc_window() { return env_override_int("MOIRAI_PF_ACC_WINDOW", 1024); }
}

// ============================================================
// History Table
// ============================================================
class MoiraiHistoryTable {
public:
    MoiraiHistoryTable(size_t max_size = moirai::HT_ENTRIES)
        : max_size_(max_size), size_(0), head_(0), tail_(0) {
        ips_.resize(max_size_);
        addrs_.resize(max_size_);
    }

    void add(const std::string& ip, uint64_t block_addr) {
        if (size_ == max_size_) {
            head_ = (head_ + 1) % max_size_;
            --size_;
        }
        ips_[tail_] = ip;
        addrs_[tail_] = block_addr;
        tail_ = (tail_ + 1) % max_size_;
        ++size_;
    }

    std::vector<uint64_t> get_all_addrs() const {
        std::vector<uint64_t> result(size_);
        for (size_t i = 0; i < size_; ++i)
            result[i] = addrs_[(head_ + i) % max_size_];
        return result;
    }

    std::vector<uint64_t> get_addrs_by_ip(const std::string& ip) const {
        std::vector<uint64_t> result;
        for (size_t i = 0; i < size_; ++i) {
            size_t idx = (head_ + i) % max_size_;
            if (ips_[idx] == ip)
                result.push_back(addrs_[idx]);
        }
        return result;
    }

    bool is_full() const { return size_ == max_size_; }
    size_t get_size() const { return size_; }

    void clear() {
        size_ = 0;
        head_ = 0;
        tail_ = 0;
    }

private:
    std::vector<std::string> ips_;
    std::vector<uint64_t> addrs_;
    size_t max_size_, size_, head_, tail_;
};

// ============================================================
// Window-based Extended Delta (Algorithm 1)
// ============================================================
inline std::vector<int64_t> moirai_compute_extended_deltas(
    const std::vector<uint64_t>& addrs, int window_size = moirai::WINDOW_SIZE)
{
    std::vector<int64_t> deltas;
    if (addrs.size() < 2) return deltas;

    for (size_t i = 0; i < addrs.size(); ++i) {
        // Page number: block_addr >> 7 (128 blocks per 8KB page)
        uint64_t page_i = addrs[i] >> 7;
        for (int j = 1; j < window_size && (i + j) < addrs.size(); ++j) {
            uint64_t page_j = addrs[i + j] >> 7;
            int64_t page_diff = static_cast<int64_t>(page_i) - static_cast<int64_t>(page_j);
            if (page_diff >= -1 && page_diff <= 1) {
                int64_t delta = static_cast<int64_t>(addrs[i + j]) - static_cast<int64_t>(addrs[i]);
                deltas.push_back(delta);
                break;
            }
        }
        // If no valid address found in window, skip (abnormal)
    }
    return deltas;
}

inline std::vector<float> moirai_normalize_deltas(
    const std::vector<int64_t>& deltas, float scale = moirai::DELTA_SCALE_RUNTIME())
{
    std::vector<float> normalized(deltas.size());
    for (size_t i = 0; i < deltas.size(); ++i)
        normalized[i] = static_cast<float>(deltas[i]) * scale;
    return normalized;
}

inline int64_t moirai_denormalize(float pred, float scale = moirai::DELTA_SCALE_RUNTIME()) {
    return static_cast<int64_t>(std::round(pred / scale));
}

// ============================================================
// CaPNet: Binarized Temporal Convolutional Network
//
// Architecture (per paper Fig. 6):
//   Layer 0: Conv1d(1→8, k=3, d=1)  — float input, binary weights
//   Layer 1: Conv1d(8→4, k=3, d=2)  — binary activations, binary weights
//   Layer 2: Conv1d(4→2, k=3, d=4)  — binary activations, binary weights
//   Final:   Conv1d(2→1, k=1, d=1)  — float input, binary weights
//
// Each layer: single causal dilated conv (no residual, no batch norm)
// Training: STE through binarization
// ============================================================
class CaPNet {
public:
    // Layer dimensions
    static constexpr int L0_IN = 1,  L0_OUT = 8, L0_K = 3, L0_D = 1;
    static constexpr int L1_IN = 8,  L1_OUT = 4, L1_K = 3, L1_D = 2;
    static constexpr int L2_IN = 4,  L2_OUT = 2, L2_K = 3, L2_D = 4;
    static constexpr int LF_IN = 2,  LF_OUT = 1, LF_K = 1, LF_D = 1;
    static constexpr int SL = moirai::SEQ_LEN;
    static float output_scale() { return moirai::runtime_output_scale(); }
    static int output_mode() { return moirai::runtime_output_mode(); }
    static float output_norm() { return moirai::runtime_output_norm(); }
    static bool act_pm1() { return moirai::runtime_act_pm1(); }
    static bool use_momentum() { return moirai::runtime_use_momentum(); }
    static float momentum() { return moirai::runtime_momentum(); }
    static float bin_act_value(float value) {
        if (act_pm1())
            return (value > 0.0f) ? 1.0f : -1.0f;
        return (value > 0.0f) ? 1.0f : 0.0f;
    }

    // Raw (latent) weights — updated by SGD
    float w0[L0_OUT * L0_IN * L0_K];   // 24  (7-bit latent)
    float w1[L1_OUT * L1_IN * L1_K];   // 96  (4-bit latent)
    float w2[L2_OUT * L2_IN * L2_K];   // 24  (4-bit latent)
    float wf[LF_OUT * LF_IN * LF_K];   // 2   (binary)
    float v0[L0_OUT * L0_IN * L0_K];
    float v1m[L1_OUT * L1_IN * L1_K];
    float v2[L2_OUT * L2_IN * L2_K];
    float vf[LF_OUT * LF_IN * LF_K];

    // Forward intermediate buffers
    float act0[L0_OUT * SL];  // layer 0 output
    float act1[L1_OUT * SL];  // layer 1 output
    float act2[L2_OUT * SL];  // layer 2 output
    float input_buf[SL];      // stored input

    // Binary weight buffers (recomputed each forward pass)
    float w0b[L0_OUT * L0_IN * L0_K];
    float w1b[L1_OUT * L1_IN * L1_K];
    float w2b[L2_OUT * L2_IN * L2_K];
    float wfb[LF_OUT * LF_IN * LF_K];

    float last_tanh_out;

    CaPNet() {
        init_weights();
    }

    void init_weights() {
        std::mt19937 gen(42);
        auto kaiming_init = [&](float* w, int count, int fan_in) {
            float std_val = std::sqrt(2.0f / fan_in);
            std::normal_distribution<float> dist(0.0f, std_val);
            for (int i = 0; i < count; ++i)
                w[i] = dist(gen);
        };
        kaiming_init(w0, L0_OUT * L0_IN * L0_K, L0_IN * L0_K);
        kaiming_init(w1, L1_OUT * L1_IN * L1_K, L1_IN * L1_K);
        kaiming_init(w2, L2_OUT * L2_IN * L2_K, L2_IN * L2_K);
        kaiming_init(wf, LF_OUT * LF_IN * LF_K, LF_IN * LF_K);
        std::memset(v0, 0, sizeof(v0));
        std::memset(v1m, 0, sizeof(v1m));
        std::memset(v2, 0, sizeof(v2));
        std::memset(vf, 0, sizeof(vf));
        last_tanh_out = 0.0f;
        clamp_weights();
    }

    // Mean-center per output channel, then clamp to [-1, 1]
    static void meancenter_clamp(float* w, int out_ch, int in_ch, int kernel) {
        for (int oc = 0; oc < out_ch; ++oc) {
            float sum = 0;
            int count = in_ch * kernel;
            int base = oc * count;
            for (int i = 0; i < count; ++i)
                sum += w[base + i];
            float mean = sum / count;
            for (int i = 0; i < count; ++i) {
                w[base + i] -= mean;
                w[base + i] = std::max(-1.0f, std::min(1.0f, w[base + i]));
            }
        }
    }

    // Binarize weights: sign function
    static void binarize(const float* raw, float* bin, int count) {
        for (int i = 0; i < count; ++i)
            bin[i] = (raw[i] >= 0.0f) ? 1.0f : -1.0f;
    }

    void clamp_weights() {
        meancenter_clamp(w0, L0_OUT, L0_IN, L0_K);
        meancenter_clamp(w1, L1_OUT, L1_IN, L1_K);
        meancenter_clamp(w2, L2_OUT, L2_IN, L2_K);
        meancenter_clamp(wf, LF_OUT, LF_IN, LF_K);
    }

    void binarize_all_weights() {
        binarize(w0, w0b, L0_OUT * L0_IN * L0_K);
        binarize(w1, w1b, L1_OUT * L1_IN * L1_K);
        binarize(w2, w2b, L2_OUT * L2_IN * L2_K);
        binarize(wf, wfb, LF_OUT * LF_IN * LF_K);
    }

    // Quantize raw weights to bit width (clip to representable range)
    static void requantize(float* w, int count, int bit_width) {
        int levels = (1 << bit_width) - 1; // e.g., 7-bit → 127, 4-bit → 15
        float step = 2.0f / levels;
        for (int i = 0; i < count; ++i) {
            w[i] = std::max(-1.0f, std::min(1.0f, w[i]));
            w[i] = std::round((w[i] + 1.0f) / step) * step - 1.0f;
        }
    }

    // ---- Causal dilated 1D convolution ----
    // output[oc][t] = sum_{ic,k} input[ic][t - k*dilation] * weight[oc][ic][k]
    static void causal_conv1d(
        const float* input, const float* weight, float* output,
        int in_ch, int out_ch, int kernel, int dilation, int seq_len,
        bool bin_act)  // binarize input activations?
    {
        for (int oc = 0; oc < out_ch; ++oc) {
            for (int t = 0; t < seq_len; ++t) {
                float sum = 0.0f;
                for (int ic = 0; ic < in_ch; ++ic) {
                    for (int k = 0; k < kernel; ++k) {
                        int t_in = t - k * dilation;
                        if (t_in >= 0) {
                            float a = input[ic * seq_len + t_in];
                            if (bin_act)
                                a = bin_act_value(a);
                            float w = weight[oc * in_ch * kernel + ic * kernel + k];
                            sum += a * w;
                        }
                    }
                }
                output[oc * seq_len + t] = sum;
            }
        }
    }

    // ---- Forward pass ----
    // Returns prediction (denormalized delta prediction)
    float forward(const float input[]) {
        binarize_all_weights();
        std::memcpy(input_buf, input, SL * sizeof(float));

        // Layer 0: float input, binary weights, dilation=1
        causal_conv1d(input_buf, w0b, act0,
                      L0_IN, L0_OUT, L0_K, L0_D, SL, false);
        // ReLU
        for (int i = 0; i < L0_OUT * SL; ++i)
            act0[i] = std::max(0.0f, act0[i]);

        // Layer 1: binarize activations, binary weights, dilation=2
        causal_conv1d(act0, w1b, act1,
                      L1_IN, L1_OUT, L1_K, L1_D, SL, true);
        for (int i = 0; i < L1_OUT * SL; ++i)
            act1[i] = std::max(0.0f, act1[i]);

        // Layer 2: binarize activations, binary weights, dilation=4
        causal_conv1d(act1, w2b, act2,
                      L2_IN, L2_OUT, L2_K, L2_D, SL, true);
        for (int i = 0; i < L2_OUT * SL; ++i)
            act2[i] = std::max(0.0f, act2[i]);

        // Final layer: float input from layer 2, binary weights, kernel=1
        // Only compute at last time step. Use a tanh-bounded output to avoid
        // collapse around zero after denormalization/rounding.
        float raw = 0.0f;
        int t = SL - 1;
        for (int ic = 0; ic < LF_IN; ++ic) {
            raw += act2[ic * SL + t] * wfb[ic];
        }
        if (output_mode() == 0) {
            float out_scale = output_scale();
            last_tanh_out = std::tanh(raw / out_scale);
            return last_tanh_out * out_scale;
        }

        last_tanh_out = 0.0f;
        return raw / output_norm();
    }

    // ---- Training step (forward + backward) ----
    // Returns MSE loss
    float train_step(const float input[], float target, float lr = moirai::LEARNING_RATE) {
        float pred = forward(input);
        float loss = (pred - target) * (pred - target);
        float d_pred = 2.0f * (pred - target);
        float d_raw = 0.0f;
        if (output_mode() == 0) {
            float dtanh = 1.0f - last_tanh_out * last_tanh_out;
            d_raw = d_pred * dtanh;
        } else {
            d_raw = d_pred / output_norm();
        }

        // === Backward pass ===

        // Gradient buffers
        float grad_act2[L2_OUT * SL];
        float grad_act1[L1_OUT * SL];
        float grad_act0[L0_OUT * SL];
        std::memset(grad_act2, 0, sizeof(grad_act2));
        std::memset(grad_act1, 0, sizeof(grad_act1));
        std::memset(grad_act0, 0, sizeof(grad_act0));

        // --- Final layer backward ---
        // pred = sum_ic act2[ic][last_t] * wfb[ic]
        int last_t = SL - 1;
        float grad_wf[LF_OUT * LF_IN * LF_K];
        std::memset(grad_wf, 0, sizeof(grad_wf));
        for (int ic = 0; ic < LF_IN; ++ic) {
            grad_wf[ic] = d_raw * act2[ic * SL + last_t]; // dL/dwf
            grad_act2[ic * SL + last_t] += d_raw * wfb[ic]; // dL/dact2
        }

        // --- Layer 2 backward ---
        // First, gradient through ReLU
        float grad_conv2[L2_OUT * SL];
        for (int i = 0; i < L2_OUT * SL; ++i) {
            // pre-ReLU value: we need to check if output was > 0
            // act2[i] is post-ReLU, so if act2[i] > 0, gradient passes
            grad_conv2[i] = (act2[i] > 0.0f) ? grad_act2[i] : 0.0f;
        }

        // Weight gradient: dW2[oc][ic][k] = sum_t grad_conv2[oc][t] * bin_act1[ic][t-k*d]
        float gw2[L2_OUT * L2_IN * L2_K];
        std::memset(gw2, 0, sizeof(gw2));
        for (int oc = 0; oc < L2_OUT; ++oc) {
            for (int t = 0; t < SL; ++t) {
                float go = grad_conv2[oc * SL + t];
                if (go == 0.0f) continue;
                for (int ic = 0; ic < L2_IN; ++ic) {
                    for (int k = 0; k < L2_K; ++k) {
                        int t_in = t - k * L2_D;
                        if (t_in >= 0) {
                            float a = bin_act_value(act1[ic * SL + t_in]);
                            gw2[oc * L2_IN * L2_K + ic * L2_K + k] += go * a;
                        }
                    }
                }
            }
        }

        // Input gradient for layer 1: identity STE through activation binarization.
        // We keep the ReLU derivative in grad_conv below, but do not additionally
        // zero gradients using an activation-range mask here.
        for (int ic = 0; ic < L2_IN; ++ic) {
            for (int t_in = 0; t_in < SL; ++t_in) {
                float grad_sum = 0.0f;
                for (int oc = 0; oc < L2_OUT; ++oc) {
                    for (int k = 0; k < L2_K; ++k) {
                        int t_out = t_in + k * L2_D;
                        if (t_out < SL) {
                            grad_sum += grad_conv2[oc * SL + t_out]
                                      * w2b[oc * L2_IN * L2_K + ic * L2_K + k];
                        }
                    }
                }
                grad_act1[ic * SL + t_in] = grad_sum;
            }
        }

        // --- Layer 1 backward ---
        float grad_conv1[L1_OUT * SL];
        for (int i = 0; i < L1_OUT * SL; ++i)
            grad_conv1[i] = (act1[i] > 0.0f) ? grad_act1[i] : 0.0f;

        float gw1[L1_OUT * L1_IN * L1_K];
        std::memset(gw1, 0, sizeof(gw1));
        for (int oc = 0; oc < L1_OUT; ++oc) {
            for (int t = 0; t < SL; ++t) {
                float go = grad_conv1[oc * SL + t];
                if (go == 0.0f) continue;
                for (int ic = 0; ic < L1_IN; ++ic) {
                    for (int k = 0; k < L1_K; ++k) {
                        int t_in = t - k * L1_D;
                        if (t_in >= 0) {
                            float a = bin_act_value(act0[ic * SL + t_in]);
                            gw1[oc * L1_IN * L1_K + ic * L1_K + k] += go * a;
                        }
                    }
                }
            }
        }

        // Propagate to layer 0 with identity STE.
        for (int ic = 0; ic < L1_IN; ++ic) {
            for (int t_in = 0; t_in < SL; ++t_in) {
                float grad_sum = 0.0f;
                for (int oc = 0; oc < L1_OUT; ++oc) {
                    for (int k = 0; k < L1_K; ++k) {
                        int t_out = t_in + k * L1_D;
                        if (t_out < SL) {
                            grad_sum += grad_conv1[oc * SL + t_out]
                                      * w1b[oc * L1_IN * L1_K + ic * L1_K + k];
                        }
                    }
                }
                grad_act0[ic * SL + t_in] = grad_sum;
            }
        }

        // --- Layer 0 backward ---
        float grad_conv0[L0_OUT * SL];
        for (int i = 0; i < L0_OUT * SL; ++i)
            grad_conv0[i] = (act0[i] > 0.0f) ? grad_act0[i] : 0.0f;

        float gw0[L0_OUT * L0_IN * L0_K];
        std::memset(gw0, 0, sizeof(gw0));
        for (int oc = 0; oc < L0_OUT; ++oc) {
            for (int t = 0; t < SL; ++t) {
                float go = grad_conv0[oc * SL + t];
                if (go == 0.0f) continue;
                for (int ic = 0; ic < L0_IN; ++ic) {
                    for (int k = 0; k < L0_K; ++k) {
                        int t_in = t - k * L0_D;
                        if (t_in >= 0) {
                            float a = input_buf[ic * SL + t_in]; // float input, no binarization
                            gw0[oc * L0_IN * L0_K + ic * L0_K + k] += go * a;
                        }
                    }
                }
            }
        }

        // === weight update ===
        auto sgd_update = [lr](float* raw, float* vel, const float* grad, int count, bool use_mom, float mom) {
            for (int i = 0; i < count; ++i) {
                if (use_mom) {
                    vel[i] = mom * vel[i] + lr * grad[i];
                    raw[i] -= vel[i];
                } else {
                    raw[i] -= lr * grad[i];
                }
            }
        };
        bool use_mom = use_momentum();
        float mom = momentum();

        sgd_update(w0, v0,  gw0, L0_OUT * L0_IN * L0_K, use_mom, mom);
        sgd_update(w1, v1m, gw1, L1_OUT * L1_IN * L1_K, use_mom, mom);
        sgd_update(w2, v2,  gw2, L2_OUT * L2_IN * L2_K, use_mom, mom);
        sgd_update(wf, vf,  grad_wf, LF_OUT * LF_IN * LF_K, use_mom, mom);

        // Re-clamp and requantize
        clamp_weights();
        requantize(w0, L0_OUT * L0_IN * L0_K, 7);  // 7-bit for first layer
        requantize(w1, L1_OUT * L1_IN * L1_K, 4);  // 4-bit for others
        requantize(w2, L2_OUT * L2_IN * L2_K, 4);
        // Final layer weights are binary, no requantize needed

        return loss;
    }
};

// ============================================================
// Adaptive Control Unit
// ============================================================
class MoiraiControlUnit {
public:
    enum Phase { TRAINING, INFERENCE };

    Phase phase;
    int counter;        // demand access counter within current phase
    float L_avg;        // running average loss
    int total_accesses; // total accesses since start

    MoiraiControlUnit()
        : phase(TRAINING), counter(0), L_avg(999.0f), total_accesses(0) {}

    void increment() {
        counter++;
        total_accesses++;
    }

    void update_loss(float loss) {
        if (L_avg > 900.0f)
            L_avg = loss; // first update
        else
            L_avg = 0.95f * L_avg + 0.05f * loss; // EMA
    }

    // Check and execute phase transitions
    void check_transition() {
        int n_inf = moirai::runtime_n_inf();
        int n_train = moirai::runtime_n_train();
        int n_max_train = moirai::runtime_n_max_train();
        int n_min_inf_loss = moirai::runtime_n_min_inf_loss();
        float l_inf = moirai::runtime_l_inf();
        float l_train = moirai::runtime_l_train();
        if (phase == TRAINING) {
            // TRAINING → INFERENCE when model converged AND enough samples
            bool converged = (counter > n_inf && L_avg < l_inf);
            bool train_timeout = (n_max_train > 0 && counter > n_max_train);
            if (converged || train_timeout) {
                phase = INFERENCE;
                counter = 0;
            }
        } else {
            // INFERENCE → TRAINING when model degraded OR too long.
            // Protect a minimum inference dwell period so short-term loss spikes
            // do not immediately bounce the prefetcher back into training.
            bool loss_degraded = (counter > n_min_inf_loss
                                  && L_avg > l_train);
            bool too_long = (counter > n_train);
            if (loss_degraded || too_long) {
                phase = TRAINING;
                counter = 0;
                L_avg = 999.0f; // reset
            }
        }
    }

    // Three-tier prefetch aggressiveness
    // Returns number of prefetch offsets: 1, 5, or 9
    int get_aggressiveness() const {
        float l_inf = moirai::runtime_l_inf();
        float l_train = moirai::runtime_l_train();
        
        if (L_avg < l_inf)
            return 1; // high confidence: D_pred only
        else if (L_avg < l_train)
            return 5; // medium: D_pred,……, D_pred±2
        else
            return 9; // low: D_pred, ……, D_pred±4
    }
};

// ============================================================
// Auxiliary Stride Prefetcher (lightweight fallback)
// Tracks most frequent delta per PC
// ============================================================
class MoiraiAuxStride {
public:
    static constexpr int TABLE_SIZE = 64;

    struct Entry {
        uint64_t pc;
        uint64_t last_block;
        int64_t stride;
        int confidence;
        bool valid;
    };

    Entry table[TABLE_SIZE];

    MoiraiAuxStride() {
        for (int i = 0; i < TABLE_SIZE; ++i)
            table[i].valid = false;
    }

    int hash_pc(uint64_t pc) const {
        // XOR fold for better distribution
        uint64_t h = pc ^ (pc >> 8);
        return static_cast<int>(h % TABLE_SIZE);
    }

    // Update stride table and return predicted address (0 if no prediction)
    uint64_t update_and_predict(uint64_t pc, uint64_t block) {
        int idx = hash_pc(pc);
        Entry& e = table[idx];

        if (!e.valid || e.pc != pc) {
            e.pc = pc;
            e.last_block = block;
            e.stride = 0;
            e.confidence = 0;
            e.valid = true;
            return 0;
        }

        int64_t new_stride = static_cast<int64_t>(block) - static_cast<int64_t>(e.last_block);
        e.last_block = block;

        if (new_stride == e.stride) {
            if (e.confidence < 3) e.confidence++;
        } else {
            e.stride = new_stride;
            e.confidence = 0;
        }

        if (e.confidence >= 1 && e.stride != 0)
            return block + e.stride;
        return 0;
    }

    // Get the last known stride for a PC (for multi-degree prefetch)
    int64_t get_stride(uint64_t pc) const {
        int idx = hash_pc(pc);
        const Entry& e = table[idx];
        if (e.valid && e.pc == pc && e.confidence >= 1)
            return e.stride;
        return 0;
    }
};

// ============================================================
// Training data helper: create sliding window samples
// ============================================================
inline void moirai_create_training_data(
    const std::vector<float>& deltas,
    int input_len,
    std::vector<std::vector<float>>& inputs,
    std::vector<float>& targets)
{
    inputs.clear();
    targets.clear();
    int total_needed = input_len + 1;
    if ((int)deltas.size() < total_needed) return;

    for (int i = 0; i <= (int)deltas.size() - total_needed; ++i) {
        std::vector<float> inp(deltas.begin() + i, deltas.begin() + i + input_len);
        inputs.push_back(inp);
        targets.push_back(deltas[i + input_len]);
    }
}

// ============================================================
// Moirai Prefetcher
// ============================================================
class MoiraiPrefetcher : public Prefetcher {
public:
    CACHE* m_parent_cache;
    std::unique_ptr<MoiraiExp1> exp1; // Allocated only when experiment output is enabled.

    // Core components
    MoiraiHistoryTable ht;
    CaPNet model;
    MoiraiControlUnit control;
    MoiraiAuxStride aux_stride;

    // Delta buffer: accumulates normalized deltas for training/inference.
    // We also track an absolute sequence space because once the buffer reaches
    // DELTA_BUF_MAX its size no longer changes, which would otherwise break
    // pending-loss alignment logic.
    std::vector<float> delta_buffer;
    static constexpr int DELTA_BUF_MAX = 128;
    uint64_t delta_seq_base;
    uint64_t delta_seq_end;

    // Pending prediction for temporally aligned inference loss computation.
    // pending_target_seq is the absolute sequence id of the first delta that
    // should be compared against the current prediction once it becomes available.
    float last_prediction_norm;
    uint64_t pending_target_seq;
    bool has_pending_prediction;

    // Stats / diagnostics
    uint64_t stat_train_steps;
    uint64_t stat_inferences;
    uint64_t stat_prefetches;
    uint64_t stat_aux_prefetches;
    uint64_t stat_phase_switches;
    uint64_t stat_prefetch_attempts;
    uint64_t stat_aux_prefetch_attempts;
    uint64_t stat_train_accesses;
    uint64_t stat_inference_accesses;
    uint64_t stat_train_to_inf;
    uint64_t stat_inf_to_train;
    uint64_t stat_pending_loss_updates;
    uint64_t stat_pending_target_stale;
    uint64_t stat_pred_zero_rejects;
    uint64_t stat_pred_nonzero_count;
    uint64_t stat_pred_smallmag_count;
    uint64_t stat_pred_range_rejects;
    uint64_t stat_cache_hit_filtered;
    uint64_t stat_delta_range_filtered;
    double stat_pred_norm_sum;
    double stat_pred_norm_sum_abs;
    float stat_pred_norm_max_abs;
    uint64_t stat_debug_pred_prints;
    uint64_t stat_debug_loss_prints;

    // Helper: check if a block address is already present in L1D
    inline bool is_in_cache(uint64_t block_addr) {
        uint32_t set = m_parent_cache->get_set(block_addr);
        return m_parent_cache->get_way(block_addr, set) < m_parent_cache->NUM_WAY;
    }

    MoiraiPrefetcher(std::string type, CACHE* cache);
    ~MoiraiPrefetcher();

    void invoke_prefetcher(uint64_t pc, uint64_t address, uint8_t cache_hit,
                           uint8_t type, std::vector<uint64_t>& pref_addr) override;
    void cache_fill(uint64_t addr, uint32_t set, uint32_t way, uint8_t prefetch,
                    uint64_t evicted_addr, uint32_t metadata_in) override;
    void dump_stats() override;
    void print_config() override;

    // Runtime accuracy tracking
    uint64_t acc_pf_useful;
    uint64_t acc_pf_useless;
    uint64_t acc_window_useful;
    uint64_t acc_window_useless;
    bool acc_throttled;  // true when accuracy is below threshold
    uint64_t stat_acc_throttle_cycles;  // how many inferences were throttled

    // Simple tracking of recent prefetch addresses (circular buffer)
    static constexpr int ACC_TRACK_SIZE = 2048;
    uint64_t acc_track_addrs[ACC_TRACK_SIZE];
    int acc_track_head;

    // Phase 7: explicit cross-ASID state snapshot & per-ASID isolation bank
    struct P7Ctx {
        bool initialized = false;
        MoiraiHistoryTable ht{moirai::HT_ENTRIES};
        CaPNet model;
        MoiraiControlUnit control;
        MoiraiAuxStride aux_stride;
        std::vector<float> delta_buffer;
        uint64_t delta_seq_base = 0;
        uint64_t delta_seq_end = 0;
        float last_prediction_norm = 0.0f;
        uint64_t pending_target_seq = 0;
        bool has_pending_prediction = false;
        uint64_t acc_pf_useful = 0, acc_pf_useless = 0;
        uint64_t acc_window_useful = 0, acc_window_useless = 0;
        bool acc_throttled = false;
        uint64_t acc_track_addrs[ACC_TRACK_SIZE] = {};
        int acc_track_head = 0;
    };
    P7Ctx p7_ctx_bank[4];
    p23::MoiraiSnap p7_snapshot() const;
    void p7_switch_context(uint8_t from_asid, uint8_t to_asid);
};

#endif /* MOIRAI_H */
