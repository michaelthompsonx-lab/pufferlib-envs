#ifndef CLOB_ENV_H
#define CLOB_ENV_H

#include "clob_types.h"
#include <math.h>

#ifdef CLOB_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA Limit Order Book (ABIDES / Market Making & Optimal Execution)
//   - 10-level Bid/Ask order book with price-time queue priority
//   - Self-exciting Hawkes buy/sell order arrival process & hidden fundamental value
//   - Maker rebates / taker fees, market impact, inventory quadratic risk penalty
//   - 4 quantitative trading regimes + "all" multi-task mode
// ============================================================================

CLOB_HD float clob_rand_u01(uint32_t* rng) {
    return (float)(clob_xorshift32(rng) & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

CLOB_HD_NOINLINE void clob_reset(CLobState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CLobState));
    s->rng = seed ? seed : 0x10B00001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CLOB_SCEN_ALL) ? scenario : CLOB_SCEN_MARKET_MAKING);
    s->active_scen = (s->scenario == CLOB_SCEN_ALL) ? (uint8_t)(clob_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_ticks = CLOB_MAX_TICKS;
    s->mid_price = 1000.0f;
    s->init_mid = 1000.0f;
    s->fair_price = 1000.0f;
    s->hawkes_buy = 1.0f;
    s->hawkes_sell = 1.0f;
    s->regime = (s->active_scen == CLOB_SCEN_FLASH_CRASH) ? 3 : 0;

    if (s->active_scen == CLOB_SCEN_OPTIMAL_EXEC) {
        s->inventory = 60; // Liquidate 60 lots down to 0 before close!
        s->target_inv = 0;
    } else {
        s->inventory = 0;
        s->target_inv = 0;
    }
    s->prev_equity = (float)s->inventory * s->mid_price;

    for (int l = 0; l < CLOB_LEVELS; ++l) {
        uint16_t base = (uint16_t)(12 + l * 6 + (clob_xorshift32(&s->rng) % 10u));
        s->bid_vol[l] = base;
        s->ask_vol[l] = (uint16_t)(12 + l * 6 + (clob_xorshift32(&s->rng) % 10u));
    }
}

CLOB_HD_NOINLINE float clob_step(CLobState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CLOB_NUM_ACTIONS) action = 0;

    // 1. Apply Trader Action (quotes or market orders)
    // Actions:
    //   0: Cancel all resting quotes
    //   1..9: Symmetric/asymmetric maker quotes: bid_off in {1,2,3}, ask_off in {1,2,3}
    //   10: Market Buy 2 lots (taker fee 0.3 ticks)
    //   11: Market Sell 2 lots (taker fee 0.3 ticks)
    //   12: Bid-only at touch (off=1, buy-side skew)
    //   13: Ask-only at touch (off=1, sell-side skew)
    //   14: Wide defensive quote (off=4/4)
    const float taker_fee = 0.30f;
    const float maker_rebate = 0.05f;
    int16_t new_bid = 0, new_ask = 0;

    if (action >= 1 && action <= 9) {
        int idx = action - 1;
        new_bid = (int16_t)(1 + (idx / 3));
        new_ask = (int16_t)(1 + (idx % 3));
    } else if (action == 10) {
        // Aggressive Market Buy 2 lots
        int qty = 2;
        float px = s->mid_price + 1.0f;
        s->cash -= (float)qty * (px + taker_fee);
        s->inventory += qty;
        s->fills++;
        s->hawkes_buy += 0.35f; // Market impact!
        if (s->ask_vol[0] > qty) s->ask_vol[0] -= (uint16_t)qty; else s->ask_vol[0] = 2;
    } else if (action == 11) {
        // Aggressive Market Sell 2 lots
        int qty = 2;
        float px = s->mid_price - 1.0f;
        s->cash += (float)qty * (px - taker_fee);
        s->inventory -= qty;
        s->fills++;
        s->vwap_num += (float)qty * px;
        s->vwap_den += (float)qty;
        s->hawkes_sell += 0.35f;
        if (s->bid_vol[0] > qty) s->bid_vol[0] -= (uint16_t)qty; else s->bid_vol[0] = 2;
    } else if (action == 12) {
        new_bid = 1; new_ask = 0;
    } else if (action == 13) {
        new_bid = 0; new_ask = 1;
    } else if (action == 14) {
        new_bid = 4; new_ask = 4;
    }

    if (new_bid != s->my_bid_off) {
        s->my_bid_off = new_bid;
        s->my_bid_q = (new_bid > 0) ? (uint16_t)(s->bid_vol[new_bid - 1] / 2) : 0;
    }
    if (new_ask != s->my_ask_off) {
        s->my_ask_off = new_ask;
        s->my_ask_q = (new_ask > 0) ? (uint16_t)(s->ask_vol[new_ask - 1] / 2) : 0;
    }

    // 2. Regime & Fundamental Fair-Price Evolution (Geometric/Additive Random Walk + Drift)
    if (s->active_scen == CLOB_SCEN_MULTI_REGIME && (s->tick % 32 == 0) && s->tick > 0) {
        s->regime = (uint8_t)(clob_xorshift32(&s->rng) & 3u);
    }
    float u1 = clob_rand_u01(&s->rng) + clob_rand_u01(&s->rng) - 1.0f; // triangular [-1, 1]
    float drift = (s->regime == 1) ? 0.25f : (s->regime == 2 ? -0.25f : (s->regime == 3 ? -0.40f : 0.0f));
    float vol   = (s->regime == 3 || s->active_scen == CLOB_SCEN_FLASH_CRASH) ? 2.2f : 0.85f;
    s->fair_price += drift + vol * u1;

    // 3. Hawkes Self-Exciting Order Flow (informed traders trade toward fair_price!)
    float mispricing = s->fair_price - s->mid_price;
    float decay = 0.72f;
    s->hawkes_buy  = 0.8f + decay * s->hawkes_buy  + (mispricing > 0.4f ? 0.45f * fminf(mispricing, 5.0f) : 0.0f);
    s->hawkes_sell = 0.8f + decay * s->hawkes_sell + (mispricing < -0.4f ? 0.45f * fminf(-mispricing, 5.0f) : 0.0f);

    int buy_flow  = (int)(s->hawkes_buy  * (1.5f + 3.0f * clob_rand_u01(&s->rng)));
    int sell_flow = (int)(s->hawkes_sell * (1.5f + 3.0f * clob_rand_u01(&s->rng)));

    // 4. Match Resting Maker Quotes (price-time queue priority + adverse selection!)
    if (s->my_bid_off > 0 && sell_flow > 0) {
        int needed = (int)s->my_bid_q + (s->my_bid_off - 1) * 8;
        if (sell_flow > needed) {
            int qty = 2;
            float fill_px = s->mid_price - (float)s->my_bid_off;
            s->cash -= (float)qty * (fill_px - maker_rebate);
            s->inventory += qty;
            s->fills++;
            s->my_bid_q = (uint16_t)(s->bid_vol[s->my_bid_off - 1] / 2);
        } else if (s->my_bid_q > sell_flow / 2) {
            s->my_bid_q -= (uint16_t)(sell_flow / 2);
        }
    }
    if (s->my_ask_off > 0 && buy_flow > 0) {
        int needed = (int)s->my_ask_q + (s->my_ask_off - 1) * 8;
        if (buy_flow > needed) {
            int qty = 2;
            float fill_px = s->mid_price + (float)s->my_ask_off;
            s->cash += (float)qty * (fill_px + maker_rebate);
            s->inventory -= qty;
            s->fills++;
            s->vwap_num += (float)qty * fill_px;
            s->vwap_den += (float)qty;
            s->my_ask_q = (uint16_t)(s->ask_vol[s->my_ask_off - 1] / 2);
        } else if (s->my_ask_q > buy_flow / 2) {
            s->my_ask_q -= (uint16_t)(buy_flow / 2);
        }
    }

    // 5. Update LOB Depths & Mid-Price from Order Imbalance
    float imb = (float)(buy_flow - sell_flow) * 0.14f;
    s->mid_price += imb;
    // Mean-revert mid gently toward fair price
    s->mid_price += 0.15f * (s->fair_price - s->mid_price);
    for (int l = 0; l < CLOB_LEVELS; ++l) {
        int bv = (int)s->bid_vol[l] - (l == 0 ? sell_flow / 2 : 0) + (int)(clob_xorshift32(&s->rng) % 7u);
        int av = (int)s->ask_vol[l] - (l == 0 ? buy_flow / 2 : 0) + (int)(clob_xorshift32(&s->rng) % 7u);
        if (bv < 2) bv = 4; if (bv > 120) bv = 120;
        if (av < 2) av = 4; if (av > 120) av = 120;
        s->bid_vol[l] = (uint16_t)bv;
        s->ask_vol[l] = (uint16_t)av;
    }

    // 6. Compute Mark-to-Market PnL & Inventory Risk Reward
    float equity = s->cash + (float)s->inventory * s->mid_price;
    float dpnl = equity - s->prev_equity;
    s->prev_equity = equity;

    float inv_pen = 0.002f * (float)(s->inventory * s->inventory);
    if (s->active_scen == CLOB_SCEN_OPTIMAL_EXEC) {
        // Execution scenario: reward liquidating inventory near arrival price!
        float r_exec = dpnl * 0.02f - 0.001f * (float)abs(s->inventory);
        int32_t rm = (int32_t)(r_exec * 1000.0f);
        s->tick++;
        if (s->inventory <= 0 || s->tick >= s->max_ticks) {
            s->terminal = 1;
            int32_t rem_pen = abs(s->inventory) * 80;
            rm -= rem_pen;
            if (s->inventory <= 2 && equity >= (float)60 * s->init_mid - 150.0f) { s->won = 1; rm += 2000; }
            s->score = (uint32_t)(s->fills * 10 + (s->won ? 200 : 0));
        }
        s->ep_return_milli += rm;
        return r_exec - (s->terminal ? (float)abs(s->inventory) * 0.08f - (s->won ? 2.0f : 0.0f) : 0.0f);
    }

    float r_mm = dpnl * 0.04f - inv_pen + 0.005f * (float)(s->fills > 0 ? 1 : 0);
    int32_t rm = (int32_t)(r_mm * 1000.0f);
    float r_out = r_mm;
    s->tick++;
    if (abs(s->inventory) > 80) {
        s->terminal = 1; s->won = 0; rm -= 2000; r_out -= 2.0f;
    } else if (s->tick >= s->max_ticks) {
        s->terminal = 1;
        if (equity > 0.0f && s->fills >= 10) { s->won = 1; rm += 2000; r_out += 2.0f; }
        int32_t sc = (int32_t)(equity + 200.0f);
        s->score = (uint32_t)(sc > 0 ? sc : 0);
    }
    s->ep_return_milli += rm;
    return r_out;
}

// 128-float LOB microstructure observation
CLOB_HD_NOINLINE void clob_write_obs_f32(const CLobState* s, float* out) {
    int k = 0;
    for (int l = 0; l < CLOB_LEVELS; ++l) out[k++] = (float)s->bid_vol[l] / 120.0f;
    for (int l = 0; l < CLOB_LEVELS; ++l) out[k++] = (float)s->ask_vol[l] / 120.0f;
    for (int l = 0; l < CLOB_LEVELS; ++l) {
        float tot = (float)(s->bid_vol[l] + s->ask_vol[l]);
        out[k++] = tot > 0.0f ? ((float)s->bid_vol[l] - (float)s->ask_vol[l]) / tot : 0.0f;
    } // 30 floats
    out[k++] = (s->mid_price - s->init_mid) / 50.0f;
    out[k++] = (s->fair_price - s->mid_price) / 10.0f; // noisy alpha / orderflow signal
    out[k++] = s->hawkes_buy / 10.0f;
    out[k++] = s->hawkes_sell / 10.0f;
    out[k++] = (s->hawkes_buy - s->hawkes_sell) / 10.0f;
    out[k++] = (float)s->inventory / 60.0f;
    out[k++] = (float)s->my_bid_off / 5.0f;
    out[k++] = (float)s->my_ask_off / 5.0f;
    out[k++] = (float)s->my_bid_q / 60.0f;
    out[k++] = (float)s->my_ask_q / 60.0f;
    out[k++] = (float)s->fills / 100.0f;
    out[k++] = (s->cash + (float)s->inventory * s->mid_price) / 500.0f;
    out[k++] = (float)s->tick / (float)CLOB_MAX_TICKS;
    for (int rg = 0; rg < 4; ++rg) out[k++] = (s->regime == rg) ? 1.0f : 0.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    while (k < CLOB_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CLOB_GPU_BUILD
CLOB_HD void clob_write_obs_bf16(const CLobState* s, __nv_bfloat16* out) {
    float tmp[CLOB_OBS_SIZE];
    clob_write_obs_f32(s, tmp);
    for (int i = 0; i < CLOB_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CLOB_ENV_H
