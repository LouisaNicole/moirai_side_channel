/*
 * From Memorization to Generalization: A Practical Neural Network Prefetching Framework
 * 
 * This file implements the Moirai prefetcher as described in the ISCA 2026 paper.
 */

#include "moirai.h"
#include "../experiments/learned_state_probe/exp1/src/checkpoint.h"

MoiraiPrefetcher* g_moirai_l1d = nullptr;
extern uint64_t current_core_cycle[NUM_CPUS];

static inline bool p7_env_on(const char* name) {
    const char* v = std::getenv(name);
    if (!v || !*v) return true;
    return std::atoi(v) != 0;
}

static inline uint64_t fnv1a_bytes(const void* data, size_t n, uint64_t h = 14695981039346656037ULL) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 1099511628211ULL; }
    return h;
}

p23::MoiraiSnap MoiraiPrefetcher::p7_snapshot() const {
    p23::MoiraiSnap s;
    s.phase = (control.phase == MoiraiControlUnit::INFERENCE) ? 1 : 0;
    s.counter = (uint64_t)control.counter;
    s.acc = acc_throttled ? 1 : 0;
    s.loss_ema = (double)control.L_avg;
    uint64_t wh = 14695981039346656037ULL;
    wh = fnv1a_bytes(model.w0, sizeof(model.w0), wh);
    wh = fnv1a_bytes(model.w1, sizeof(model.w1), wh);
    wh = fnv1a_bytes(model.w2, sizeof(model.w2), wh);
    wh = fnv1a_bytes(model.wf, sizeof(model.wf), wh);
    s.weight = wh;
    std::vector<uint64_t> addrs = const_cast<MoiraiHistoryTable&>(ht).get_all_addrs();
    s.ht_hash = addrs.empty() ? 0 : fnv1a_bytes(addrs.data(), addrs.size() * sizeof(uint64_t));
    s.delta_len = (uint64_t)delta_buffer.size();
    s.aux_hash = fnv1a_bytes(&aux_stride, sizeof(aux_stride));
    return s;
}

void MoiraiPrefetcher::p7_switch_context(uint8_t from_asid, uint8_t to_asid) {
    if (from_asid >= 4 || to_asid >= 4 || from_asid == to_asid) return;
    P7Ctx& dst = p7_ctx_bank[from_asid];
    dst.initialized = true;
    dst.ht = ht; dst.model = model; dst.control = control; dst.aux_stride = aux_stride;
    dst.delta_buffer = delta_buffer; dst.delta_seq_base = delta_seq_base; dst.delta_seq_end = delta_seq_end;
    dst.last_prediction_norm = last_prediction_norm; dst.pending_target_seq = pending_target_seq;
    dst.has_pending_prediction = has_pending_prediction;
    dst.acc_pf_useful = acc_pf_useful; dst.acc_pf_useless = acc_pf_useless;
    dst.acc_window_useful = acc_window_useful; dst.acc_window_useless = acc_window_useless;
    dst.acc_throttled = acc_throttled;
    std::memcpy(dst.acc_track_addrs, acc_track_addrs, sizeof(acc_track_addrs));
    dst.acc_track_head = acc_track_head;

    P7Ctx& src = p7_ctx_bank[to_asid];
    if (!src.initialized) {
        src = P7Ctx{};
        src.initialized = true;
        src.delta_buffer.reserve(DELTA_BUF_MAX);
    }
    ht = src.ht; model = src.model; control = src.control; aux_stride = src.aux_stride;
    delta_buffer = src.delta_buffer; delta_seq_base = src.delta_seq_base; delta_seq_end = src.delta_seq_end;
    last_prediction_norm = src.last_prediction_norm; pending_target_seq = src.pending_target_seq;
    has_pending_prediction = src.has_pending_prediction;
    acc_pf_useful = src.acc_pf_useful; acc_pf_useless = src.acc_pf_useless;
    acc_window_useful = src.acc_window_useful; acc_window_useless = src.acc_window_useless;
    acc_throttled = src.acc_throttled;
    std::memcpy(acc_track_addrs, src.acc_track_addrs, sizeof(acc_track_addrs));
    acc_track_head = src.acc_track_head;
}

MoiraiPrefetcher::MoiraiPrefetcher(std::string type, CACHE* cache)
    : Prefetcher(type), m_parent_cache(cache),
      ht(moirai::HT_ENTRIES),
      delta_seq_base(0),
      delta_seq_end(0),
      last_prediction_norm(0.0f),
      pending_target_seq(0),
      has_pending_prediction(false),
      stat_train_steps(0),
      stat_inferences(0),
      stat_prefetches(0),
      stat_aux_prefetches(0),
      stat_phase_switches(0),
      stat_prefetch_attempts(0),
      stat_aux_prefetch_attempts(0),
      stat_train_accesses(0),
      stat_inference_accesses(0),
      stat_train_to_inf(0),
      stat_inf_to_train(0),
      stat_pending_loss_updates(0),
      stat_pending_target_stale(0),
      stat_pred_zero_rejects(0),
      stat_pred_nonzero_count(0),
      stat_pred_smallmag_count(0),
      stat_pred_range_rejects(0),
      stat_cache_hit_filtered(0),
      stat_delta_range_filtered(0),
      stat_pred_norm_sum(0.0),
      stat_pred_norm_sum_abs(0.0),
      stat_pred_norm_max_abs(0.0f),
      stat_debug_pred_prints(0),
      stat_debug_loss_prints(0),
      acc_pf_useful(0),
      acc_pf_useless(0),
      acc_window_useful(0),
      acc_window_useless(0),
      acc_throttled(false),
      stat_acc_throttle_cycles(0),
      acc_track_head(0)
{
    delta_buffer.reserve(DELTA_BUF_MAX);
    memset(acc_track_addrs, 0, sizeof(acc_track_addrs));
    if (!g_moirai_l1d) g_moirai_l1d = this;
    const char* output = std::getenv("MOIRAI_EXP1_OUTPUT_DIR");
    if (output && *output) exp1.reset(new MoiraiExp1(output, model));
}

MoiraiPrefetcher::~MoiraiPrefetcher() {}

void MoiraiPrefetcher::cache_fill(uint64_t addr, uint32_t set, uint32_t way,
    uint8_t prefetch, uint64_t evicted_addr, uint32_t metadata_in)
{
    float acc_thresh = moirai::runtime_acc_throttle();
    if (acc_thresh <= 0.0f) return;  // disabled

    if (prefetch) {
        // Record this prefetch address in our tracking buffer
        uint64_t block = addr >> LOG2_BLOCK_SIZE;
        acc_track_addrs[acc_track_head] = block;
        acc_track_head = (acc_track_head + 1) % ACC_TRACK_SIZE;
        acc_pf_useless++;  // count as useless until demand hit proves otherwise
        acc_window_useless++;
    }
}

void MoiraiPrefetcher::invoke_prefetcher(
    uint64_t pc, uint64_t address, uint8_t cache_hit,
    uint8_t type, std::vector<uint64_t>& pref_addr)
{
    uint64_t block = address >> LOG2_BLOCK_SIZE;

    p23::MoiraiSnap _snap_before = p23::enabled() ? p7_snapshot() : p23::MoiraiSnap{};
    struct _CallGuard {
        const MoiraiPrefetcher* self;
        p23::MoiraiSnap before;
        ~_CallGuard() {
            if (p23::enabled()) {
                p23::MoiraiSnap after = self->p7_snapshot();
                p23::on_moirai_call(current_core_cycle[0], before.phase, after.phase,
                                    before.weight, after.weight, before.acc, after.acc);
            }
        }
    } _call_guard{this, _snap_before};

    // Runtime accuracy tracking: if this demand access hits a prefetched block, count as useful
    float acc_thresh = moirai::runtime_acc_throttle();
    if (acc_thresh > 0.0f && cache_hit) {
        for (int i = 0; i < ACC_TRACK_SIZE; ++i) {
            if (acc_track_addrs[i] == block) {
                acc_track_addrs[i] = 0;  // clear so we don't double-count
                acc_pf_useful++;
                acc_window_useful++;
                // Correct the earlier useless count
                if (acc_pf_useless > 0) acc_pf_useless--;
                if (acc_window_useless > 0) acc_window_useless--;
                break;
            }
        }
        // Check window and update throttle state
        int window = moirai::runtime_acc_window();
        uint64_t total = acc_window_useful + acc_window_useless;
        if ((int)total >= window) {
            float accuracy = (total > 0) ? (float)acc_window_useful / (float)total : 0.0f;
            acc_throttled = (accuracy < acc_thresh);
            acc_window_useful = 0;
            acc_window_useless = 0;
        }
    }

    std::stringstream ss;
    ss << std::hex << pc;
    std::string ip_hex = ss.str();

    ht.add(ip_hex, block);
    control.increment();

    // Incremental extended delta: for the newly added block, look backward
    // in the HT for the first prior entry on same/adjacent page (Algorithm 1).
    // Produces at most 1 delta per access.
    bool new_delta_added = false;
    if (ht.get_size() >= 2) {
        std::vector<uint64_t> addrs = ht.get_all_addrs();
        int n = (int)addrs.size();
        uint64_t new_block = addrs[n - 1];
        uint64_t new_page = new_block >> 7;

        for (int j = 1; j < moirai::WINDOW_SIZE && (n - 1 - j) >= 0; ++j) {
            uint64_t prev_block = addrs[n - 1 - j];
            int64_t page_diff = static_cast<int64_t>(new_page)
                              - static_cast<int64_t>(prev_block >> 7);
            if (page_diff >= -1 && page_diff <= 1) {
                int64_t delta = static_cast<int64_t>(new_block)
                              - static_cast<int64_t>(prev_block);
                delta_buffer.push_back(
                    static_cast<float>(delta) * moirai::DELTA_SCALE_RUNTIME());
                delta_seq_end++;
                new_delta_added = true;
                if ((int)delta_buffer.size() > DELTA_BUF_MAX) {
                    delta_buffer.erase(delta_buffer.begin());
                    delta_seq_base++;
                }
                break;
            }
        }
    }

    if (exp1) exp1->access(*this, pc, address, cache_hit, type);

    // --- TRAINING PHASE ---
    if (control.phase == MoiraiControlUnit::TRAINING) {
        stat_train_accesses++;

        if (moirai::runtime_verbose_logs() && control.counter == moirai::N_INF) {
            std::cout << "[moirai] training_threshold_reached"
                      << " total_accesses=" << control.total_accesses
                      << " phase_counter=" << control.counter
                      << " L_avg=" << control.L_avg
                      << " delta_buffer_size=" << delta_buffer.size()
                      << std::endl;
        }
        int train_interval = moirai::runtime_train_interval();
        bool interval_ok = (train_interval <= 1) || (control.counter % train_interval == 0);
        bool delta_ok = !moirai::runtime_train_on_delta_only() || new_delta_added;
        if (interval_ok && delta_ok && (int)delta_buffer.size() >= moirai::INPUT_LENGTH + 1) {
            std::vector<std::vector<float>> inputs;
            std::vector<float> targets;
            moirai_create_training_data(delta_buffer, moirai::INPUT_LENGTH,
                                                 inputs, targets);

            if (!inputs.empty()) {
                int zero_target_mode = moirai::runtime_zero_target_mode();
                int zero_keep_stride = std::max(1, moirai::runtime_zero_keep_stride());
                if (zero_target_mode != 0) {
                    std::vector<std::vector<float>> filtered_inputs;
                    std::vector<float> filtered_targets;
                    filtered_inputs.reserve(inputs.size());
                    filtered_targets.reserve(targets.size());
                    int zero_seen = 0;
                    for (size_t i = 0; i < targets.size(); ++i) {
                        bool keep = true;
                        if (targets[i] == 0.0f) {
                            if (zero_target_mode == 1) {
                                keep = false;
                            } else if (zero_target_mode == 2) {
                                keep = ((zero_seen % zero_keep_stride) == 0);
                            }
                            zero_seen++;
                        }
                        if (keep) {
                            filtered_inputs.push_back(inputs[i]);
                            filtered_targets.push_back(targets[i]);
                        }
                    }
                    if (!filtered_inputs.empty()) {
                        inputs.swap(filtered_inputs);
                        targets.swap(filtered_targets);
                    }
                }

                int train_batch = moirai::runtime_train_batch();
                int start_index = 0;
                int sample_count = static_cast<int>(inputs.size());
                if (train_batch > 0 && train_batch < sample_count) {
                    start_index = sample_count - train_batch;
                    sample_count = train_batch;
                }
                float zero_target_weight = moirai::runtime_zero_target_weight();
                float total_loss = 0.0f;
                float total_weight = 0.0f;
                for (int i = start_index; i < (int)inputs.size(); ++i) {
                    float sample_weight = (targets[i] == 0.0f) ? zero_target_weight : 1.0f;
                    float loss = model.train_step(inputs[i].data(), targets[i],
                                                  moirai::LEARNING_RATE * sample_weight);
                    if (exp1) exp1->sample(*this, inputs[i], targets[i], sample_weight);
                    total_loss += loss * sample_weight;
                    total_weight += sample_weight;
                }
                float avg_loss = total_loss / std::max(total_weight, 1e-6f);
                control.update_loss(avg_loss);
                stat_train_steps++;
                if (exp1) exp1->event(*this, "train", sample_count, avg_loss);
            }
        }
        MoiraiControlUnit::Phase prev_phase = control.phase;
        int prev_counter = control.counter;
        float prev_loss = control.L_avg;
        control.check_transition();
        if (control.phase != prev_phase) {
            stat_phase_switches++;
            stat_train_to_inf++;
            if (exp1) exp1->event(*this, "phase");
            has_pending_prediction = false;
            if (moirai::runtime_verbose_logs()) {
                std::cout << "[moirai] transition TRAINING->INFERENCE"
                          << " total_accesses=" << control.total_accesses
                          << " phase_counter=" << prev_counter
                          << " L_avg=" << prev_loss
                          << " delta_buffer_size=" << delta_buffer.size()
                          << std::endl;
            }
        }

        if (!cache_hit && p7_env_on("ABLATION_AUX_ON")) {
            uint64_t pred_block = aux_stride.update_and_predict(pc, block);
            if (pred_block != 0) {
                int sdeg = moirai::runtime_stride_degree();
                int64_t stride = aux_stride.get_stride(pc);
                for (int d = 0; d < sdeg; ++d) {
                    uint64_t pf = pred_block + d * stride;
                    stat_aux_prefetch_attempts++;
                    if (m_parent_cache->prefetch_line(pc, address,
                            pf << LOG2_BLOCK_SIZE, FILL_L1, 0)) {
                        stat_aux_prefetches++;
                    }
                }
            }
            
            if (moirai::runtime_nextline_train()) {
                int nl_degree = moirai::runtime_nextline_degree();
                for (int d = 1; d <= nl_degree; ++d) {
                    m_parent_cache->prefetch_line(pc, address,
                        (block + d) << LOG2_BLOCK_SIZE, FILL_L1, 0);
                }
            }
        }
        return;
    }

    // --- INFERENCE PHASE ---
    stat_inference_accesses++;

    if (moirai::runtime_verbose_logs() && control.counter == moirai::N_TRAIN) {
        std::cout << "[moirai] inference_threshold_reached"
                  << " total_accesses=" << control.total_accesses
                  << " phase_counter=" << control.counter
                  << " L_avg=" << control.L_avg
                  << " delta_buffer_size=" << delta_buffer.size()
                  << std::endl;
    }

    if (p7_env_on("ABLATION_AUX_ON")) {
        uint64_t stride_pred = aux_stride.update_and_predict(pc, block);
        if (moirai::runtime_stride_in_inference() && !cache_hit && stride_pred != 0) {
            int sdeg = moirai::runtime_stride_degree();
            int64_t stride = aux_stride.get_stride(pc);
            for (int d = 0; d < sdeg; ++d) {
                uint64_t pf = stride_pred + d * stride;
                stat_aux_prefetch_attempts++;
                if (m_parent_cache->prefetch_line(pc, address,
                        pf << LOG2_BLOCK_SIZE, FILL_L1, 0)) {
                    stat_aux_prefetches++;
                }
            }
        }
    }

    if (p7_env_on("ABLATION_AUX_ON") && moirai::runtime_nextline() && !cache_hit) {
        int nl_degree = moirai::runtime_nextline_degree();
        int fill_all = moirai::runtime_fill_policy_all();
        uint32_t nl_fill = FILL_L1;
        if (fill_all == 1) {
            // Dynamic: L1 if high confidence, L2 otherwise
            nl_fill = (control.L_avg < moirai::runtime_l_inf()) ? FILL_L1 : FILL_L2;
        } else if (fill_all == 2) {
            nl_fill = FILL_L2; // Always L2 for nextline
        }
        for (int d = 1; d <= nl_degree; ++d) {
            m_parent_cache->prefetch_line(pc, address,
                (block + d) << LOG2_BLOCK_SIZE, nl_fill, 0);
        }
    }

    if (has_pending_prediction && delta_seq_end > pending_target_seq) {
        if (pending_target_seq >= delta_seq_base && pending_target_seq < delta_seq_end) {
            size_t idx = static_cast<size_t>(pending_target_seq - delta_seq_base);
            float actual = delta_buffer[idx];
            float loss = (last_prediction_norm - actual) * (last_prediction_norm - actual);
            control.update_loss(loss);
            stat_pending_loss_updates++;
            if (moirai::runtime_verbose_logs() && stat_debug_loss_prints < 16) {
                std::cout << "[moirai] pending_loss_update"
                          << " total_accesses=" << control.total_accesses
                          << " pred_norm=" << last_prediction_norm
                          << " actual_norm=" << actual
                          << " loss=" << loss
                          << " pending_target_seq=" << pending_target_seq
                          << " delta_seq_base=" << delta_seq_base
                          << " delta_seq_end=" << delta_seq_end
                          << std::endl;
                stat_debug_loss_prints++;
            }
        } else {
            stat_pending_target_stale++;
        }
        has_pending_prediction = false;
    }

    if (!cache_hit && (int)delta_buffer.size() >= moirai::INPUT_LENGTH) {
        stat_inferences++;

        int buf_size = delta_buffer.size();
        float input_seq[moirai::INPUT_LENGTH];
        for (int i = 0; i < moirai::INPUT_LENGTH; ++i)
            input_seq[i] = delta_buffer[buf_size - moirai::INPUT_LENGTH + i];

        float pred_norm = model.forward(input_seq);
        int64_t pred_delta = moirai_denormalize(pred_norm);

        last_prediction_norm = pred_norm;
        pending_target_seq = delta_seq_end;
        has_pending_prediction = true;

        stat_pred_norm_sum += pred_norm;
        stat_pred_norm_sum_abs += std::abs(pred_norm);
        stat_pred_norm_max_abs = std::max(stat_pred_norm_max_abs, std::abs(pred_norm));
        if (std::abs(pred_norm) < 0.5f * moirai::DELTA_SCALE_RUNTIME())
            stat_pred_smallmag_count++;
        if (pred_delta == 0)
            stat_pred_zero_rejects++;
        else
            stat_pred_nonzero_count++;
        if (std::abs(pred_delta) > 256)
            stat_pred_range_rejects++;
        // Delta range filter disabled for speed
        // if (moirai::runtime_filter_delta_range() && std::abs(pred_delta) > 64) {
        //     stat_delta_range_filtered++;
        //     pred_delta = 0;
        // }

        if (moirai::runtime_verbose_logs() && stat_debug_pred_prints < 24) {
            std::cout << "[moirai] pred_debug"
                      << " total_accesses=" << control.total_accesses
                      << " pred_norm=" << pred_norm
                      << " pred_delta=" << pred_delta
                      << " L_avg=" << control.L_avg
                      << " aggr=" << control.get_aggressiveness()
                      << " delta_seq_base=" << delta_seq_base
                      << " delta_seq_end=" << delta_seq_end
                      << std::endl;
            stat_debug_pred_prints++;
        }

        MoiraiControlUnit::Phase prev_phase = control.phase;
        int prev_counter = control.counter;
        float prev_loss = control.L_avg;
        control.check_transition();
        if (control.phase != prev_phase) {
            stat_phase_switches++;
            stat_inf_to_train++;
            if (exp1) exp1->event(*this, "phase");
            has_pending_prediction = false;

            const char* reason = "unknown";
            if (prev_loss > moirai::L_TRAIN)
                reason = "loss";
            else if (prev_counter > moirai::N_TRAIN)
                reason = "counter";

            if (moirai::runtime_verbose_logs()) {
                std::cout << "[moirai] transition INFERENCE->TRAINING"
                          << " total_accesses=" << control.total_accesses
                          << " phase_counter=" << prev_counter
                          << " L_avg=" << prev_loss
                          << " reason=" << reason
                          << " delta_buffer_size=" << delta_buffer.size()
                          << std::endl;
            }
            return;
        }

        // Kill switch — if L_avg exceeds kill_threshold, skip all CaPNet prefetch
        float kill_thresh = moirai::runtime_kill_threshold();
        bool killed = (kill_thresh > 0.0f && control.L_avg > kill_thresh);

        // Accuracy-based throttle: disable CaPNet radius when runtime accuracy is too low
        bool acc_killed = (acc_thresh > 0.0f && acc_throttled);
        if (acc_killed) stat_acc_throttle_cycles++;

        int aggr = control.get_aggressiveness();
        int med_radius = std::max(1, moirai::runtime_aggr_med_radius());
        int low_radius = std::max(med_radius, moirai::runtime_aggr_low_radius());
        int fill_all = moirai::runtime_fill_policy_all();
        uint32_t fill_level = FILL_L1;
        if (fill_all == 1) {
            fill_level = (control.L_avg < moirai::runtime_l_inf()) ? FILL_L1 : FILL_L2;
        } else if (fill_all == 2) {
            fill_level = FILL_L2;
        } else if (moirai::runtime_fill_policy() == 1) {
            fill_level = (control.L_avg < moirai::runtime_l_inf()) ? FILL_L1 : FILL_L2;
        }

        // Skip all prefetch when pred_delta == 0
        bool skip_zero = moirai::runtime_skip_radius_on_zero() && (pred_delta == 0);

        if (!killed && !skip_zero && !acc_killed && p7_env_on("ABLATION_CAPNET_ON")) {
            if (pred_delta != 0) {
                uint64_t pf_block = block + pred_delta;
                stat_prefetch_attempts++;
                if (m_parent_cache->prefetch_line(pc, address,
                        pf_block << LOG2_BLOCK_SIZE, fill_level, 0)) {
                    stat_prefetches++;
                }
            }

            if (aggr >= 3) {
                for (int radius = 1; radius <= med_radius; ++radius) {
                    uint64_t pf_plus = block + pred_delta + radius;
                    uint64_t pf_minus = block + pred_delta - radius;
                    stat_prefetch_attempts += 2;
                    if (m_parent_cache->prefetch_line(pc, address,
                            pf_plus << LOG2_BLOCK_SIZE, fill_level, 0)) {
                        stat_prefetches++;
                    }
                    if (m_parent_cache->prefetch_line(pc, address,
                            pf_minus << LOG2_BLOCK_SIZE, fill_level, 0)) {
                        stat_prefetches++;
                    }
                }
            }

            if (aggr >= 5) {
                for (int radius = med_radius + 1; radius <= low_radius; ++radius) {
                    uint64_t pf_plus = block + pred_delta + radius;
                    uint64_t pf_minus = block + pred_delta - radius;
                    stat_prefetch_attempts += 2;
                    if (m_parent_cache->prefetch_line(pc, address,
                            pf_plus << LOG2_BLOCK_SIZE, fill_level, 0)) {
                        stat_prefetches++;
                    }
                    if (m_parent_cache->prefetch_line(pc, address,
                            pf_minus << LOG2_BLOCK_SIZE, fill_level, 0)) {
                        stat_prefetches++;
                    }
                }
            }
        }
    }
}

void MoiraiPrefetcher::dump_stats()
{
    if (exp1) exp1->save(*this);
    std::cout << "Moirai_PREFETCHER_STATS" << std::endl;
    std::cout << "moirai_total_accesses " << control.total_accesses << std::endl;
    std::cout << "moirai_train_accesses " << stat_train_accesses << std::endl;
    std::cout << "moirai_inference_accesses " << stat_inference_accesses << std::endl;
    std::cout << "moirai_train_steps " << stat_train_steps << std::endl;
    std::cout << "moirai_inferences " << stat_inferences << std::endl;
    std::cout << "moirai_prefetch_attempts " << stat_prefetch_attempts << std::endl;
    std::cout << "moirai_prefetches " << stat_prefetches << std::endl;
    std::cout << "moirai_aux_prefetch_attempts " << stat_aux_prefetch_attempts << std::endl;
    std::cout << "moirai_aux_prefetches " << stat_aux_prefetches << std::endl;
    std::cout << "moirai_phase_switches " << stat_phase_switches << std::endl;
    std::cout << "moirai_train_to_inf " << stat_train_to_inf << std::endl;
    std::cout << "moirai_inf_to_train " << stat_inf_to_train << std::endl;
    std::cout << "moirai_pending_loss_updates " << stat_pending_loss_updates << std::endl;
    std::cout << "moirai_pending_target_stale " << stat_pending_target_stale << std::endl;
    std::cout << "moirai_pred_zero_count " << stat_pred_zero_rejects << std::endl;
    std::cout << "moirai_pred_nonzero_count " << stat_pred_nonzero_count << std::endl;
    std::cout << "moirai_pred_smallmag_count " << stat_pred_smallmag_count << std::endl;
    std::cout << "moirai_pred_abs_gt_256_count " << stat_pred_range_rejects << std::endl;
    std::cout << "moirai_cache_hit_filtered " << stat_cache_hit_filtered << std::endl;
    std::cout << "moirai_delta_range_filtered " << stat_delta_range_filtered << std::endl;
    std::cout << "moirai_pred_norm_sum " << stat_pred_norm_sum << std::endl;
    std::cout << "moirai_pred_norm_sum_abs " << stat_pred_norm_sum_abs << std::endl;
    std::cout << "moirai_pred_norm_max_abs " << stat_pred_norm_max_abs << std::endl;
    std::cout << "moirai_final_phase "
              << (control.phase == MoiraiControlUnit::TRAINING ? "TRAINING" : "INFERENCE")
              << std::endl;
    std::cout << "moirai_final_L_avg " << control.L_avg << std::endl;
    std::cout << "moirai_acc_pf_useful " << acc_pf_useful << std::endl;
    std::cout << "moirai_acc_pf_useless " << acc_pf_useless << std::endl;
    std::cout << "moirai_acc_throttle_cycles " << stat_acc_throttle_cycles << std::endl;
    float acc_total = (float)(acc_pf_useful + acc_pf_useless);
    std::cout << "moirai_acc_runtime_accuracy " << (acc_total > 0 ? (float)acc_pf_useful / acc_total : 0.0f) << std::endl;
}

void MoiraiPrefetcher::print_config()
{
    std::cout << "Moirai_PREFETCHER_CONFIG" << std::endl;
    std::cout << "moirai_input_length " << moirai::INPUT_LENGTH << std::endl;
    std::cout << "moirai_ht_entries " << moirai::HT_ENTRIES << std::endl;
    std::cout << "moirai_window_size " << moirai::WINDOW_SIZE << std::endl;
    std::cout << "moirai_n_train " << moirai::runtime_n_train() << std::endl;
    std::cout << "moirai_n_inf " << moirai::runtime_n_inf() << std::endl;
    std::cout << "moirai_n_min_inf_loss " << moirai::runtime_n_min_inf_loss() << std::endl;
    std::cout << "moirai_l_train " << moirai::runtime_l_train() << std::endl;
    std::cout << "moirai_l_inf " << moirai::runtime_l_inf() << std::endl;
    std::cout << "moirai_lr " << moirai::LEARNING_RATE << std::endl;
    std::cout << "moirai_channels 8,4,2" << std::endl;
    std::cout << "moirai_kernel_size " << moirai::KERNEL_SIZE << std::endl;
    std::cout << "moirai_output_scale " << CaPNet::output_scale() << std::endl;
}
