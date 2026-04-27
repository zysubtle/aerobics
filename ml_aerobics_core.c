#include "ml_aerobics_core.h"

#include <math.h>
#include <stdio.h>

#define ML_WALK16_AEROBICS_SMOOTH_ALPHA_OLD  (0.8f)
#define ML_WALK16_AEROBICS_SMOOTH_ALPHA_NEW  (0.2f)
#define ML_WALK16_SECONDS_IN_12_MINUTES      (720.0f)
#define ML_WALK16_VO2_SPEED_SCALE            (44.73f)
#define ML_WALK16_VO2_SPEED_OFFSET           (504.9f)
#define ML_WALK16_VO2_PRIOR_SCALE            (15.3f)
#define ML_WALK16_WALK_CADENCE_MIN_SPM       (40.0f)
#define ML_WALK16_WALK_CADENCE_MAX_SPM       (220.0f)
#define ML_WALK16_WALK_STEP_RATIO_BASE       (0.38f)
#define ML_WALK16_WALK_STEP_RATIO_GAIN       (0.0007f)
#define ML_WALK16_WALK_STEP_RATIO_CENTER_SPM (100.0f)
#define ML_WALK16_WALK_STEP_RATIO_MIN        (0.36f)
#define ML_WALK16_WALK_STEP_RATIO_MAX        (0.48f)
#define ML_WALK16_WALK_SPEED_MAX_MPS         (3.20f)
#define ML_WALK16_FIT_WEIGHT_MEASURED        (4.0f)
#define ML_WALK16_FIT_WEIGHT_PRIOR           (1.0f)
#define ML_WALK16_FIT_RMID_MIN               (0.05f)
#define ML_WALK16_FIT_RMID_MAX               (0.98f)
#define ML_WALK16_AEROBICS_MIN               (15.0f)
#define ML_WALK16_AEROBICS_MAX               (80.0f)

static float ClampFloat(float value, float minValue, float maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

static uint8_t ClampU8(int value) {
    if (value < 0) {
        return 0U;
    }
    if (value > 100) {
        return 100U;
    }
    return (uint8_t)value;
}

static float RoundTo2Decimals(float value) {
    return ((int)(value * 100.0f + 0.5f)) / 100.0f;
}

static float SafeStdDev(float sum, float sumSq, uint16_t count) {
    float mean;
    float variance;

    if (count <= 1U) {
        return 0.0f;
    }

    mean = sum / (float)count;
    variance = sumSq / (float)count - mean * mean;
    if (variance < 0.0f) {
        variance = 0.0f;
    }

    return sqrtf(variance);
}

static uint8_t CalculateConfidence(uint8_t validStageCount,
    uint8_t averageQualityScore, uint8_t usedPrior,
    ml_walk16_termination_reason_t reason) {
    int confidence = 0;

    switch (reason) {
        case ML_WALK16_TERMINATION_COMPLETED:
            confidence += 25;
            break;
        case ML_WALK16_TERMINATION_HR_LIMIT:
            confidence += 18;
            break;
        case ML_WALK16_TERMINATION_USER_STOPPED:
            confidence += 14;
            break;
        case ML_WALK16_TERMINATION_MAX_DURATION:
            confidence += 12;
            break;
        case ML_WALK16_TERMINATION_POOR_SIGNAL:
            confidence += 6;
            break;
        default:
            break;
    }

    if (validStageCount >= 2U) {
        confidence += 30;
    } else if (validStageCount == 1U) {
        confidence += 16;
    }

    confidence += usedPrior ? 10 : 20;
    confidence += averageQualityScore / 4;

    return ClampU8(confidence);
}

void ml_walk16_reset_result(ml_walk16_result_t *result) {
    if (result == NULL) {
        return;
    }

    result->aerobics = 0.0f;
    result->aerobicsRaw = 0.0f;
    result->confidence = 0U;
    result->validStageCount = 0U;
    result->errMsg = ERR_MSG_NORM;
    result->terminationReason = ML_WALK16_TERMINATION_NONE;
}

uint8_t ml_walk16_validate_user(const ml_walk16_user_t *user) {
    if (user == NULL) {
        return ERR_MSG_NULL_INFO;
    }
    if ((user->age < ML_WALK16_MIN_AGE) || (user->age > ML_WALK16_MAX_AGE)) {
        return ERR_MSG_AGE;
    }
    if ((user->sex != 1U) && (user->sex != 2U)) {
        return ERR_MSG_SEX;
    }
    if ((user->silentHeartRate < ML_WALK16_MIN_SILENT_HR) ||
        (user->silentHeartRate > ML_WALK16_MAX_SILENT_HR)) {
        return ERR_MSG_SILENT_HR;
    }
    if ((user->maxHeartRate < ML_WALK16_MIN_MAX_HR) ||
        (user->maxHeartRate > ML_WALK16_MAX_MAX_HR)) {
        return ERR_MSG_MAX_HR;
    }
    if (user->silentHeartRate >= user->maxHeartRate) {
        return ERR_MSG_HR_RANGE;
    }
    return ERR_MSG_NORM;
}

uint8_t ml_walk16_validate_height(float heightM) {
    return ((heightM < ML_WALK16_MIN_HEIGHT_M) ||
        (heightM > ML_WALK16_MAX_HEIGHT_M)) ? ERR_MSG_HEIGHT : ERR_MSG_NORM;
}

int ml_walk16_update_max_heart_rate(int maxHeartRate, int age) {
    float estimatedByAge = 207.0f - 0.7f * (float)age;
    int estimatedMaxHeartRate = (int)(estimatedByAge + 0.5f);

    if (estimatedMaxHeartRate < (int)ML_WALK16_MIN_MAX_HR) {
        estimatedMaxHeartRate = (int)ML_WALK16_MIN_MAX_HR;
    }
    if (estimatedMaxHeartRate > (int)ML_WALK16_MAX_MAX_HR) {
        estimatedMaxHeartRate = (int)ML_WALK16_MAX_MAX_HR;
    }
    if (maxHeartRate >= estimatedMaxHeartRate) {
        return maxHeartRate;
    }
    return estimatedMaxHeartRate;
}

float ml_walk16_get_prior_speed(int silentHeartRate, int maxHeartRate) {
    float hrRest = (float)silentHeartRate;
    float hrMax = (float)maxHeartRate;
    float vo2Prior = (hrMax / hrRest) * ML_WALK16_VO2_PRIOR_SCALE;

    return (vo2Prior * ML_WALK16_VO2_SPEED_SCALE + ML_WALK16_VO2_SPEED_OFFSET) /
        ML_WALK16_SECONDS_IN_12_MINUTES;
}

float ml_walk16_estimate_walk_step_length(float heightM, float cadenceSpm) {
    float ratioWalk = ML_WALK16_WALK_STEP_RATIO_BASE +
        ML_WALK16_WALK_STEP_RATIO_GAIN *
        (cadenceSpm - ML_WALK16_WALK_STEP_RATIO_CENTER_SPM);
    float stepLengthM;

    ratioWalk = ClampFloat(ratioWalk, ML_WALK16_WALK_STEP_RATIO_MIN,
        ML_WALK16_WALK_STEP_RATIO_MAX);
    stepLengthM = heightM * ratioWalk;
    // printf("stepLengthM=%.4f\n", stepLengthM);
    return stepLengthM;
}

uint8_t ml_walk16_estimate_walk_motion_by_steps(float heightM,
    uint16_t deltaSteps, float dtSec, float *speedMps, float *distanceDeltaM) {
    float cadenceSpm;
    float stepLengthM;
    float estimatedDistanceM;
    float estimatedSpeedMps;

    if ((speedMps == NULL) || (distanceDeltaM == NULL)) {
        return 0U;
    }

    *speedMps = 0.0f;
    *distanceDeltaM = 0.0f;

    if (ml_walk16_validate_height(heightM) != ERR_MSG_NORM) {
        return 0U;
    }
    if ((dtSec <= 0.0f) || (dtSec > 10.0f)) {
        return 0U;
    }
    if (deltaSteps == 0U) {
        return 1U;
    }

    cadenceSpm = (float)deltaSteps * 60.0f / dtSec;
    if ((cadenceSpm < ML_WALK16_WALK_CADENCE_MIN_SPM) ||
        (cadenceSpm > ML_WALK16_WALK_CADENCE_MAX_SPM)) {
        return 0U;
    }

    stepLengthM = ml_walk16_estimate_walk_step_length(heightM, cadenceSpm);
    estimatedDistanceM = (float)deltaSteps * stepLengthM;
    estimatedSpeedMps = estimatedDistanceM / dtSec;
    estimatedSpeedMps = ClampFloat(estimatedSpeedMps, 0.0f,
        ML_WALK16_WALK_SPEED_MAX_MPS);
    estimatedDistanceM = estimatedSpeedMps * dtSec;

    *speedMps = estimatedSpeedMps;
    *distanceDeltaM = estimatedDistanceM;
    return 1U;
}

float ml_walk16_smooth_aerobics(float currentAerobics, float lastAerobics) {
    float smoothAerobics;

    if ((lastAerobics == ML_WALK16_LAST_AEROBICS_NONE) ||
        (lastAerobics <= 0.0f)) {
        return ML_WALK16_LAST_AEROBICS_UNUSED;
    }

    smoothAerobics = lastAerobics * ML_WALK16_AEROBICS_SMOOTH_ALPHA_OLD +
        currentAerobics * ML_WALK16_AEROBICS_SMOOTH_ALPHA_NEW;
    return RoundTo2Decimals(smoothAerobics);
}

void ml_walk16_clear_stage_stats(ml_walk16_stage_stats_t *stats) {
    if (stats == NULL) {
        return;
    }
    (void)memset(stats, 0, sizeof(*stats));
}

void ml_walk16_append_stage_sample(ml_walk16_stage_stats_t *stats,
    uint8_t heartRate, float speedMps, float distanceDeltaM, float dtSec,
    uint8_t heartRateValid, uint8_t speedValid, uint8_t sqi) {
    if (stats == NULL) {
        return;
    }

    ++stats->totalSamples;
    stats->durationSec += dtSec;
    stats->distanceM += distanceDeltaM;
    stats->sqiSum += sqi;

    if (heartRateValid != 0U) {
        ++stats->heartRateCount;
        stats->heartRateSum += (float)heartRate;
        stats->heartRateSumSq += (float)heartRate * (float)heartRate;
    }
    if ((speedValid != 0U) && (speedMps >= 0.0f)) {
        ++stats->speedCount;
        stats->speedSum += speedMps;
        stats->speedSumSq += speedMps * speedMps;
    }
    if ((heartRateValid != 0U) && (speedValid != 0U) && (sqi >= 50U)) {
        ++stats->validJointSamples;
    }
}

uint8_t ml_walk16_finalize_stage_summary(const ml_walk16_stage_stats_t *stats,
    int silentHeartRate, ml_walk16_stage_summary_t *summary) {
    float representativeHeartRate;
    float representativeSpeed;
    float heartRateStdDev;
    float speedStdDev;
    float speedCv;
    float avgSqi;
    float hrStabilityScore;
    float speedStabilityScore;
    float stabilityScore;
    int qualityScore;
    int validRatio;

    if ((stats == NULL) || (summary == NULL) || (stats->totalSamples == 0U)) {
        return ERR_MSG_STAGE_EMPTY;
    }
    if ((stats->heartRateCount == 0U) || (stats->speedCount == 0U)) {
        return ERR_MSG_STAGE_SAMPLE_MISSING;
    }

    representativeHeartRate = stats->heartRateSum / (float)stats->heartRateCount;
    representativeSpeed = stats->speedSum / (float)stats->speedCount;
    heartRateStdDev = SafeStdDev(stats->heartRateSum, stats->heartRateSumSq,
        stats->heartRateCount);
    speedStdDev = SafeStdDev(stats->speedSum, stats->speedSumSq,
        stats->speedCount);
    speedCv = (representativeSpeed > 0.1f) ? (speedStdDev / representativeSpeed)
        : 0.0f;
    validRatio = (int)((100U * stats->validJointSamples) / stats->totalSamples);
    avgSqi = (float)stats->sqiSum / (float)stats->totalSamples;

    hrStabilityScore = 100.0f - heartRateStdDev * 10.0f;
    speedStabilityScore = 100.0f - speedCv * 250.0f;
    if (hrStabilityScore < 0.0f) {
        hrStabilityScore = 0.0f;
    }
    if (speedStabilityScore < 0.0f) {
        speedStabilityScore = 0.0f;
    }
    stabilityScore = (hrStabilityScore + speedStabilityScore) * 0.5f;
    qualityScore = (int)(validRatio * 0.4f + avgSqi * 0.3f +
        stabilityScore * 0.3f + 0.5f);

    summary->durationSec = RoundTo2Decimals(stats->durationSec);
    summary->distanceM = RoundTo2Decimals(stats->distanceM);
    summary->representativeSpeedMps = RoundTo2Decimals(representativeSpeed);
    summary->representativeHeartRate = RoundTo2Decimals(representativeHeartRate);
    summary->heartRateStdDev = RoundTo2Decimals(heartRateStdDev);
    summary->speedCv = RoundTo2Decimals(speedCv);
    summary->validSampleRatio = ClampU8(validRatio);
    summary->qualityScore = ClampU8(qualityScore);
    if (summary->durationSec < 60.0f) {
        printf("steadyState invalid: durationSec=%.2f\n", summary->durationSec);
    }
    if (summary->validSampleRatio < 70U) {
        printf("steadyState invalid: validSampleRatio=%u\n",
            summary->validSampleRatio);
    }
    if (avgSqi < 60.0f) {
        printf("steadyState invalid: avgSqi=%.2f\n", avgSqi);
    }
    if (summary->heartRateStdDev > 8.5f) {
        printf("steadyState invalid: heartRateStdDev=%.2f\n",
            summary->heartRateStdDev);
    }
    if (summary->speedCv > 0.45f) {
        printf("steadyState invalid: speedCv=%.2f\n", summary->speedCv);
    }
    if (summary->representativeHeartRate <= (float)(silentHeartRate + 5)) {
        printf("steadyState invalid: representativeHeartRate=%.2f\n",
            summary->representativeHeartRate);
    }
    if (summary->representativeSpeedMps < 0.6f) {
        printf("steadyState invalid: representativeSpeedMps=%.2f\n",
            summary->representativeSpeedMps);
    }

    summary->steadyState =
        (summary->durationSec >= 60.0f) &&
        (summary->validSampleRatio >= 70U) &&
        (avgSqi >= 60.0f) &&
        (summary->heartRateStdDev <= 8.5f) &&
        (summary->speedCv <= 0.45f) &&
        (summary->representativeHeartRate > (float)(silentHeartRate + 5)) &&
        (summary->representativeSpeedMps >= 0.6f) ? 1U : 0U;

    return ERR_MSG_NORM;
}

uint8_t ml_walk16_build_anchor_from_stage(
    const ml_walk16_stage_summary_t *summary, int silentHeartRate,
    int maxHeartRate, float weight, ml_walk16_anchor_t *anchor) {
    float reserve;
    float ratio;

    if ((summary == NULL) || (anchor == NULL)) {
        return ERR_MSG_STAGE_ANCHOR_MISSING;
    }
    if (maxHeartRate <= silentHeartRate) {
        return ERR_MSG_HR_RANGE;
    }
    if (summary->representativeHeartRate <= (float)silentHeartRate) {
        return ERR_MSG_STAGE_HR_INVALID;
    }
    if (summary->representativeHeartRate >= (float)maxHeartRate) {
        return ERR_MSG_STAGE_HR_INVALID;
    }

    reserve = (float)(maxHeartRate - silentHeartRate);
    ratio = (summary->representativeHeartRate - (float)silentHeartRate) / reserve;

    anchor->reserveRatio = ClampFloat(ratio, ML_WALK16_FIT_RMID_MIN,
        ML_WALK16_FIT_RMID_MAX);
    anchor->speedMps = summary->representativeSpeedMps;
    anchor->weight = weight;
    anchor->fromPrior = 0U;
    return ERR_MSG_NORM;
}

float ml_walk16_estimate_aerobics_from_anchors(
    const ml_walk16_anchor_t *anchors, uint8_t anchorCount) {
    uint8_t i;
    float numerator = 0.0f;
    float denominator = 0.0f;
    float vmax;
    float aerobics;

    if ((anchors == NULL) || (anchorCount == 0U)) {
        return 0.0f;
    }

    for (i = 0U; i < anchorCount; ++i) {
        numerator += anchors[i].weight * anchors[i].reserveRatio *
            anchors[i].speedMps;
        denominator += anchors[i].weight * anchors[i].reserveRatio *
            anchors[i].reserveRatio;
    }

    if (denominator <= 0.0f) {
        return 0.0f;
    }

    vmax = numerator / denominator;
    aerobics = (vmax * ML_WALK16_SECONDS_IN_12_MINUTES -
        ML_WALK16_VO2_SPEED_OFFSET) / ML_WALK16_VO2_SPEED_SCALE;

    return RoundTo2Decimals(ClampFloat(aerobics, ML_WALK16_AEROBICS_MIN,
        ML_WALK16_AEROBICS_MAX));
}

uint8_t ml_walk16_finalize_result(const ml_walk16_user_t *user,
    float aerobicsRaw, uint8_t validStageCount, uint8_t averageQualityScore,
    uint8_t usedPrior, ml_walk16_termination_reason_t reason,
    ml_walk16_result_t *result) {
    float smoothAerobics;

    if ((user == NULL) || (result == NULL)) {
        return ERR_MSG_NULL_INFO;
    }
    if ((aerobicsRaw < ML_WALK16_AEROBICS_MIN) ||
        (aerobicsRaw > ML_WALK16_AEROBICS_MAX)) {
        ml_walk16_reset_result(result);
        result->terminationReason = ML_WALK16_TERMINATION_INSUFFICIENT_DATA;
        result->errMsg = ERR_MSG_AEROBICS;
        return ERR_MSG_AEROBICS;
    }

    ml_walk16_reset_result(result);
    result->aerobicsRaw = aerobicsRaw;
    smoothAerobics = ml_walk16_smooth_aerobics(aerobicsRaw,
        user->lastAerobics);
    result->aerobics = (smoothAerobics == ML_WALK16_LAST_AEROBICS_UNUSED) ?
        aerobicsRaw : smoothAerobics;
    result->confidence = CalculateConfidence(validStageCount,
        averageQualityScore, usedPrior, reason);
    result->validStageCount = validStageCount;
    result->terminationReason = reason;
    result->errMsg = ERR_MSG_NORM;

    return ERR_MSG_NORM;
}
