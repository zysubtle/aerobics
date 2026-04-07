#ifndef _ML_AEROBICS_CORE_H_
#define _ML_AEROBICS_CORE_H_

#include "ml_aerobics.h"

typedef struct MLWalk16StageSummary {
    float durationSec;
    float distanceM;
    float representativeSpeedMps;
    float representativeHeartRate;
    float heartRateStdDev;
    float speedCv;
    uint8_t steadyState;
    uint8_t validSampleRatio;
    uint8_t qualityScore;
} ml_walk16_stage_summary_t;

typedef struct MLWalk16Anchor {
    float reserveRatio;
    float speedMps;
    float weight;
    uint8_t fromPrior;
} ml_walk16_anchor_t;

void ml_walk16_reset_result(ml_walk16_result_t *result);
uint8_t ml_walk16_validate_user(const ml_walk16_user_t *user);
uint8_t ml_walk16_validate_height(float heightM);
int ml_walk16_update_max_heart_rate(int maxHeartRate, int age);
float ml_walk16_get_prior_speed(int silentHeartRate, int maxHeartRate);
float ml_walk16_estimate_walk_step_length(float heightM, float cadenceSpm);
uint8_t ml_walk16_estimate_walk_motion_by_steps(float heightM,
    uint16_t deltaSteps, float dtSec, float *speedMps, float *distanceDeltaM);
float ml_walk16_smooth_aerobics(float currentAerobics, float lastAerobics);

void ml_walk16_clear_stage_stats(ml_walk16_stage_stats_t *stats);
void ml_walk16_append_stage_sample(ml_walk16_stage_stats_t *stats,
    uint8_t heartRate, float speedMps, float distanceDeltaM, float dtSec,
    uint8_t heartRateValid, uint8_t speedValid, uint8_t sqi);
uint8_t ml_walk16_finalize_stage_summary(const ml_walk16_stage_stats_t *stats,
    int silentHeartRate, ml_walk16_stage_summary_t *summary);

uint8_t ml_walk16_build_anchor_from_stage(
    const ml_walk16_stage_summary_t *summary, int silentHeartRate,
    int maxHeartRate, float weight, ml_walk16_anchor_t *anchor);
float ml_walk16_estimate_aerobics_from_anchors(
    const ml_walk16_anchor_t *anchors, uint8_t anchorCount);
uint8_t ml_walk16_finalize_result(const ml_walk16_user_t *user,
    float aerobicsRaw, uint8_t validStageCount, uint8_t averageQualityScore,
    uint8_t usedPrior, ml_walk16_termination_reason_t reason,
    ml_walk16_result_t *result);

#endif /* end of _ML_AEROBICS_CORE_H_ file */
