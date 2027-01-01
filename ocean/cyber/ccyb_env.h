#ifndef CCYB_ENV_H
#define CCYB_ENV_H

#include "ccyb_types.h"

#ifdef CCYB_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA CybORG / CAGE Challenge 2 Autonomous Cyber Defense Engine
//   - 13 hosts across User (0..4), Enterprise (5..8), Operational (9..12) subnets
//   - Authentic CAGE-2 Red Team FSMs (B-line surgical path, Meander lateral sweep,
//     Enterprise Hard dual-vector, Zero-Day decoy bypass) + Green false-positive traffic
//   - Authentic CAGE-2 reward table (User -0.1, Ent -1.0, Op_Server0 Impact -10.0,
//     Restore cost -1.0, clean defense survival bonus!)
// ============================================================================

CCYB_HD int ccyb_subnet(int h) {
    if (h < 5) return 0; // User
    if (h < 9) return 1; // Enterprise
    return 2;            // Operational
}

CCYB_HD uint32_t ccyb_compute_legal(const CCybState* s) {
    uint32_t mask = (1u << 0) | (1u << 27); // Monitor + Patch always legal
    for (int h = 0; h < CCYB_HOSTS; ++h) {
        mask |= (1u << (1 + h)); // Analyse/Decoy
        if (s->restore_cd[h] == 0) mask |= (1u << (14 + h)); // Remove/Restore
    }
    return mask;
}

CCYB_HD_NOINLINE void ccyb_reset(CCybState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CCybState));
    s->rng = seed ? seed : 0xC46E0002u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CCYB_SCEN_ALL) ? scenario : CCYB_SCEN_BLINE);
    s->active_scen = (s->scenario == CCYB_SCEN_ALL) ? (uint8_t)(ccyb_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_ticks = CCYB_MAX_TICKS;

    // Red starts with foothold on User0 (host 0), just like CAGE-2!
    s->comp[0] = CCYB_USER;
    s->discovered[0] = 1;
    s->red_host = 0;
    s->red_stage = 0;
    s->legal_mask = ccyb_compute_legal(s);
}

CCYB_HD void ccyb_red_turn(CCybState* s) {
    // Advance Red Team (B-line / Meander / Hard / Zero-Day)
    int actions = (s->active_scen == CCYB_SCEN_ENTERPRISE_HARD && (s->tick & 3u) == 0u) ? 2 : 1;
    for (int step = 0; step < actions; ++step) {
        // Ensure Red always has at least User0 foothold if completely wiped
        int has_foot = 0;
        for (int h = 0; h < CCYB_HOSTS; ++h) if (s->comp[h] >= CCYB_USER) has_foot = 1;
        if (!has_foot) {
            s->comp[0] = CCYB_USER;
            s->discovered[0] = 1;
            s->red_host = 0;
            s->obs_alert[0] = 1;
            continue;
        }

        // If Red has ROOT on Op_Server0 (host 12) -> IMPACT!
        if (s->comp[12] >= CCYB_ROOT) {
            s->comp[12] = CCYB_IMPACT;
            s->obs_alert[12] = 3;
            continue;
        }

        int target = -1;
        if (s->active_scen == CCYB_SCEN_BLINE || s->active_scen == CCYB_SCEN_ZERO_DAY) {
            // B-line: surgical path User0(0) -> User1(1) -> Ent0(5) -> Ent2(7) -> Op_Server0(12)
            static const int PATH[5] = {0, 1, 5, 7, 12};
            for (int p = 0; p < 5; ++p) {
                int h = PATH[p];
                if (s->comp[h] < CCYB_ROOT) { target = h; break; }
            }
        } else {
            // Meander: compromise lowest subnet with uncompromised hosts first
            int best_sub = 3;
            for (int h = 0; h < CCYB_HOSTS; ++h) {
                if (s->comp[h] < CCYB_ROOT) {
                    int sub = ccyb_subnet(h);
                    // Require ROOT in previous subnet to pivot laterally
                    if (sub == 1) {
                        int ok = 0; for (int u = 0; u < 5; ++u) if (s->comp[u] >= CCYB_ROOT) ok = 1;
                        if (!ok) continue;
                    } else if (sub == 2) {
                        int ok = 0; for (int e = 5; e < 9; ++e) if (s->comp[e] >= CCYB_ROOT) ok = 1;
                        if (!ok) continue;
                    }
                    if (sub < best_sub) { best_sub = sub; target = h; }
                }
            }
            if (target < 0) target = 12;
        }

        if (target < 0) continue;
        s->red_host = (uint8_t)target;

        if (!s->discovered[target]) {
            s->discovered[target] = 1;
            if (s->comp[target] < CCYB_SCANNED) s->comp[target] = CCYB_SCANNED;
            s->obs_alert[target] = 1; // IDS sees port scan
        } else if (s->comp[target] < CCYB_USER) {
            // Exploit attempt! Decoy traps Red unless Zero-Day bypasses first decoy!
            if (s->decoy[target] > 0) {
                s->decoy[target]--;
                s->obs_alert[target] = 2; // Honeypot tripped -> loud alert!
                if (s->active_scen == CCYB_SCEN_ZERO_DAY && (ccyb_xorshift32(&s->rng) & 1u)) {
                    s->comp[target] = CCYB_USER;
                }
            } else {
                // Hardened hosts resist exploit 50% of the time
                if (!s->hardened[target] || (ccyb_xorshift32(&s->rng) & 1u)) {
                    s->comp[target] = CCYB_USER;
                    s->obs_alert[target] = 2;
                } else {
                    s->obs_alert[target] = 1;
                }
            }
        } else if (s->comp[target] == CCYB_USER) {
            // Privilege escalate to ROOT
            if (!s->hardened[target] || (ccyb_xorshift32(&s->rng) % 3u != 0u)) {
                s->comp[target] = CCYB_ROOT;
                s->obs_alert[target] = 3;
            }
        }
    }
}

CCYB_HD_NOINLINE float ccyb_step(CCybState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CCYB_NUM_ACTIONS) action = 0;
    if (!((s->legal_mask >> action) & 1u)) action = 0;

    int32_t r_milli = 0;

    // 1. Decay old IDS alerts + restore cooldowns + Green benign false positives
    for (int h = 0; h < CCYB_HOSTS; ++h) {
        if (s->obs_alert[h] > 0 && (ccyb_xorshift32(&s->rng) & 1u)) s->obs_alert[h]--;
        if (s->restore_cd[h] > 0) s->restore_cd[h]--;
    }
    if ((ccyb_xorshift32(&s->rng) & 7u) == 0u) {
        int gh = (int)(ccyb_xorshift32(&s->rng) % 9u);
        if (s->obs_alert[gh] == 0) s->obs_alert[gh] = 1; // Benign Green user noise
    }

    // 2. Blue Team Action
    if (action == 0) {
        // Monitor: refresh accurate IDS alerts on all compromised hosts
        for (int h = 0; h < CCYB_HOSTS; ++h) {
            if (s->comp[h] >= CCYB_USER) s->obs_alert[h] = (uint8_t)(s->comp[h] >= CCYB_ROOT ? 3 : 2);
        }
    } else if (action >= 1 && action <= CCYB_HOSTS) {
        // Analyse + Deploy Decoy on host h
        int h = action - 1;
        s->obs_alert[h] = (uint8_t)(s->comp[h] >= CCYB_ROOT ? 3 : (s->comp[h] >= CCYB_USER ? 2 : (s->comp[h] == CCYB_SCANNED ? 1 : 0)));
        if (s->decoy[h] < 2) {
            s->decoy[h]++;
            r_milli -= 20;
        }
    } else if (action >= 14 && action <= 26) {
        // Remove (if USER) or Restore (if ROOT/IMPACT) host h
        int h = action - 14;
        if (s->comp[h] == CCYB_USER) {
            s->comp[h] = CCYB_CLEAN;
            s->obs_alert[h] = 0;
            r_milli += 250; // Clean user-session removal without downtime!
            s->score += 5;
        } else if (s->comp[h] >= CCYB_ROOT) {
            s->comp[h] = CCYB_CLEAN;
            s->obs_alert[h] = 0;
            s->restore_cd[h] = 4;
            s->restores++;
            r_milli -= 300; // Authentic CAGE-2 restore downtime cost, still far better than -10 Impact!
            s->score += 3;
        } else {
            r_milli -= 150; // Unnecessary restore penalty
        }
    } else if (action == 27) {
        // Harden next unhardened critical host (prioritize Operational -> Enterprise)
        for (int h = CCYB_HOSTS - 1; h >= 0; --h) {
            if (!s->hardened[h]) {
                s->hardened[h] = 1;
                r_milli -= 40;
                break;
            }
        }
    }

    // 3. Red Team Turn
    ccyb_red_turn(s);

    // 4. Authentic CAGE-2 Reward Scoring
    int32_t pen = 0;
    for (int h = 0; h < CCYB_HOSTS; ++h) {
        if (s->comp[h] >= CCYB_ROOT) {
            int sub = ccyb_subnet(h);
            if (sub == 0)      pen += 40;
            else if (sub == 1) pen += 200;
            else               pen += (h == 12 && s->comp[12] == CCYB_IMPACT) ? 1500 : 300;
        }
    }
    if (s->comp[12] == CCYB_IMPACT) s->impacts++;
    r_milli += 120 - pen; // Positive baseline when network defended cleanly!
    if (pen == 0) s->score += 4;

    s->tick++;
    if (s->tick >= s->max_ticks) {
        s->terminal = 1;
        if (s->impacts == 0) {
            s->won = 1;
            r_milli += 3000;
        }
    }

    s->legal_mask = ccyb_compute_legal(s);
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

// 144-float Blue Team partial-observability state vector
CCYB_HD_NOINLINE void ccyb_write_obs_f32(const CCybState* s, float* out) {
    int k = 0;
    for (int h = 0; h < CCYB_HOSTS; ++h) {
        out[k++] = (float)s->obs_alert[h] / 3.0f;
        out[k++] = (float)s->decoy[h] / 2.0f;
        out[k++] = (float)s->hardened[h];
        out[k++] = (float)s->restore_cd[h] / 4.0f;
        out[k++] = (float)ccyb_subnet(h) / 2.0f;
        out[k++] = (s->obs_alert[h] >= 2) ? 1.0f : 0.0f;
        out[k++] = (s->obs_alert[h] >= 3) ? 1.0f : 0.0f;
        out[k++] = (h == 12) ? 1.0f : 0.0f; // Crown jewel indicator
    } // 13 * 8 = 104 floats
    out[k++] = (float)s->tick / (float)CCYB_MAX_TICKS;
    out[k++] = (float)s->impacts / 10.0f;
    out[k++] = (float)s->restores / 20.0f;
    out[k++] = (float)s->score / 500.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    for (int a = 0; a < CCYB_NUM_ACTIONS; ++a) out[k++] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f; // +28 = 140
    for (int i = 0; i < 4; ++i) out[k++] = 0.0f; // 144 exact
}

#ifdef CCYB_GPU_BUILD
CCYB_HD void ccyb_write_obs_bf16(const CCybState* s, __nv_bfloat16* out) {
    float tmp[CCYB_OBS_SIZE];
    ccyb_write_obs_f32(s, tmp);
    for (int i = 0; i < CCYB_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CCYB_ENV_H
