#include "ml_aerobics_core.h"
#include "ml_aerobics_session.h"

#include <stdio.h>

static uint8_t IsStageValid(const ml_walk16_stage_summary_t *summary) {
    if (summary == NULL) {
        return 0U;
    }

    if (summary->steadyState == 0U) {
        printf("stage invalid: steadyState=%u\n", summary->steadyState);
    }
    if (summary->durationSec < 90.0f) {
        printf("stage invalid: durationSec=%.2f\n", summary->durationSec);
    }
    if (summary->qualityScore < 55U) {
        printf("stage invalid: qualityScore=%u\n", summary->qualityScore);
    }
    if (summary->validSampleRatio < 70U) {
        printf("stage invalid: validSampleRatio=%u\n",
            summary->validSampleRatio);
    }
    if (summary->distanceM < ML_WALK16_STAGE_SPLIT_DISTANCE_M) {
        printf("stage invalid: distanceM=%.2f\n", summary->distanceM);
    }

    return (summary->steadyState != 0U) &&
        (summary->durationSec >= 90.0f) &&
        (summary->qualityScore >= 55U) &&
        (summary->validSampleRatio >= 70U) &&
        (summary->distanceM >= ML_WALK16_STAGE_SPLIT_DISTANCE_M) ? 1U : 0U;
}

static uint8_t IsJointSampleValid(uint8_t heartRateValid, uint8_t speedValid,
    uint8_t sqi) {
    return ((heartRateValid != 0U) && (speedValid != 0U) &&
        (sqi >= 50U)) ? 1U : 0U;
}

static uint8_t ShouldStartBackStageCandidate(uint8_t heartRateValid,
    uint8_t speedValid, uint8_t sqi, float distanceDeltaM) {
    return (IsJointSampleValid(heartRateValid, speedValid, sqi) != 0U) &&
        (distanceDeltaM > 0.0f) ? 1U : 0U;
}

static void ResetBackStageCandidate(ml_walk16_ctx_t *ctx) {
    if (ctx == NULL) {
        return;
    }

    ml_walk16_clear_stage_stats(&ctx->backStage);
}

static uint8_t ResolveTerminationReason(const ml_walk16_ctx_t *ctx) {
    if (ctx->terminationReason != ML_WALK16_TERMINATION_NONE) {
        return ctx->terminationReason;
    }
    if ((ctx->backStageLocked != 0U) ||
        (ctx->motionDistanceM >= ML_WALK16_TARGET_DISTANCE_M)) {
        return ML_WALK16_TERMINATION_COMPLETED;
    }
    if (ctx->elapsedSec > 0.0f) {
        return ML_WALK16_TERMINATION_USER_STOPPED;
    }
    return ML_WALK16_TERMINATION_INSUFFICIENT_DATA;
}

static void AppendMotionSample(ml_walk16_ctx_t *ctx, uint8_t heartRate,
    float speedMps, float distanceDeltaM, float dtSec, uint8_t heartRateValid,
    uint8_t speedValid, uint8_t sqi) {
    ml_walk16_stage_stats_t *stageStats;

    if (ctx->frontStageLocked == 0U) {
        stageStats = &ctx->frontStage;
    } else if (ctx->backStageLocked == 0U) {
        if ((ctx->backStageGapSatisfied == 0U) &&
            (ShouldStartBackStageCandidate(heartRateValid, speedValid, sqi,
            distanceDeltaM) == 0U)) {
            stageStats = NULL;
        } else {
            ctx->backStageGapSatisfied = 1U;
            stageStats = &ctx->backStage;
        }
    } else {
        stageStats = NULL;
    }

    if (stageStats != NULL) {
        printf("stageStats=%p\n", (void *)stageStats);
        printf("stageStats members: totalSamples=%u, validJointSamples=%u, "
            "heartRateCount=%u, speedCount=%u, sqiSum=%u, durationSec=%.2f, "
            "distanceM=%.2f, heartRateSum=%.2f, heartRateSumSq=%.2f, "
            "speedSum=%.2f, speedSumSq=%.2f\n",
            stageStats->totalSamples, stageStats->validJointSamples,
            stageStats->heartRateCount, stageStats->speedCount,
            stageStats->sqiSum, stageStats->durationSec,
            stageStats->distanceM, stageStats->heartRateSum,
            stageStats->heartRateSumSq, stageStats->speedSum,
            stageStats->speedSumSq);
        ml_walk16_append_stage_sample(stageStats, heartRate, speedMps,
            distanceDeltaM, dtSec, heartRateValid, speedValid, sqi);
    }
}

static uint8_t EvaluateStageCandidate(const ml_walk16_ctx_t *ctx,
    ml_walk16_stage_stats_t *stats,
    uint8_t *lockedFlag) {
    ml_walk16_stage_summary_t summary;

    if ((ctx == NULL) || (stats == NULL) || (lockedFlag == NULL) ||
        (*lockedFlag != 0U)) {
        return 0U;
    }
    if (stats->distanceM < ML_WALK16_STAGE_SPLIT_DISTANCE_M) {
        return 0U;
    }

    (void)memset(&summary, 0, sizeof(summary));
    if (ml_walk16_finalize_stage_summary(stats, (int)ctx->user.silentHeartRate,
        &summary) != ERR_MSG_NORM) {
        return 2U;
    }
    if (IsStageValid(&summary) == 0U) {
        return 2U;
    }

    *lockedFlag = 1U;
    return 1U;
}

static void UpdateStageLockState(ml_walk16_ctx_t *ctx) {
    uint8_t stageStatus;

    if (ctx == NULL) {
        return;
    }

    if (ctx->frontStageLocked == 0U) {
        stageStatus = EvaluateStageCandidate(ctx, &ctx->frontStage,
            &ctx->frontStageLocked);
        if (stageStatus == 1U) {
            ResetBackStageCandidate(ctx);
            ctx->stageGapSec = 0.0f;
            ctx->backStageGapSatisfied = 0U;
            ctx->backStageRetryCount = 0U;
        } else if (stageStatus == 2U) {
            ml_walk16_clear_stage_stats(&ctx->frontStage);
        }
        return;
    }

    if (ctx->backStageLocked == 0U) {
        stageStatus = EvaluateStageCandidate(ctx, &ctx->backStage,
            &ctx->backStageLocked);
        if (stageStatus == 1U) {
            ctx->state = ML_WALK16_STATE_FINISHED;
            ctx->terminationReason = ML_WALK16_TERMINATION_COMPLETED;
        } else if (stageStatus == 2U) {
            if (ctx->backStageRetryCount == 0U) {
                ctx->backStageRetryCount = 1U;
                ResetBackStageCandidate(ctx);
            } else {
                ctx->state = ML_WALK16_STATE_FINISHED;
                ctx->terminationReason = ML_WALK16_TERMINATION_INSUFFICIENT_DATA;
            }
        }
    }
}

static int FinalizeFromAnchors(const ml_walk16_ctx_t *ctx,
    const ml_walk16_anchor_t *anchors, uint8_t anchorCount,
    uint8_t validStageCount, uint8_t averageQualityScore,
    ml_walk16_termination_reason_t reason, ml_walk16_result_t *result) {
    float aerobicsRaw;
    uint8_t usedPrior = 0U;
    uint8_t i;

    for (i = 0U; i < anchorCount; ++i) {
        if (anchors[i].fromPrior != 0U) {
            usedPrior = 1U;
            break;
        }
    }

    aerobicsRaw = ml_walk16_estimate_aerobics_from_anchors(anchors, anchorCount);
    return ml_walk16_finalize_result(&ctx->user, aerobicsRaw, validStageCount,
        averageQualityScore, usedPrior, reason, result);
}

int ml_walk16_init_with_speed(ml_walk16_ctx_t *ctx,
    const ml_walk16_user_t *user) {
    uint8_t errMsg;

    if (ctx == NULL) {
        return ERR_MSG_NULL_INFO;
    }

    errMsg = ml_walk16_validate_user(user);
    if (errMsg != ERR_MSG_NORM) {
        return errMsg;
    }

    (void)memset(ctx, 0, sizeof(*ctx));
    ctx->state = ML_WALK16_STATE_RUNNING;
    ctx->inputMode = ML_WALK16_INPUT_SPEED;
    ctx->user = *user;
    return ERR_MSG_NORM;
}

int ml_walk16_init_with_steps(ml_walk16_ctx_t *ctx,
    const ml_walk16_user_t *user, float heightM) {
    int errMsg;

    errMsg = ml_walk16_init_with_speed(ctx, user);
    if (errMsg != ERR_MSG_NORM) {
        return errMsg;
    }

    errMsg = ml_walk16_validate_height(heightM);
    if (errMsg != ERR_MSG_NORM) {
        ctx->state = ML_WALK16_STATE_IDLE;
        return errMsg;
    }

    ctx->inputMode = ML_WALK16_INPUT_STEPS;
    ctx->walkHeightM = heightM;
    return ERR_MSG_NORM;
}

int ml_walk16_push_speed_sample(ml_walk16_ctx_t *ctx,
    const ml_walk16_speed_sample_t *sample) {
    int updatedMaxHeartRate;
    uint8_t trackBackGap = 0U;

    if ((ctx == NULL) || (sample == NULL)) {
        return ERR_MSG_NULL_INFO;
    }
    if (ctx->state != ML_WALK16_STATE_RUNNING) {
        return ERR_MSG_SESSION_STATE;
    }
    if ((ctx->inputMode != ML_WALK16_INPUT_SPEED) &&
        (ctx->inputMode != ML_WALK16_INPUT_STEPS)) {
        return ERR_MSG_SESSION_STATE;
    }
    if ((sample->dtSec <= 0.0f) || (sample->dtSec > 10.0f)) {
        return ERR_MSG_SAMPLE_INTERVAL;
    }
    trackBackGap = (ctx->frontStageLocked != 0U) &&
        (ctx->backStageLocked == 0U) &&
        (ctx->backStageGapSatisfied == 0U) ? 1U : 0U;

    AppendMotionSample(ctx, sample->heartRate, sample->speedMps,
        sample->distanceDeltaM, sample->dtSec, sample->heartRateValid,
        sample->speedValid, sample->sqi);

    ctx->elapsedSec += sample->dtSec;
    ctx->motionDistanceM += sample->distanceDeltaM;
    printf("motionDistanceM=%.2f\n", ctx->motionDistanceM);

    if ((sample->heartRateValid == 0U) || (sample->speedValid == 0U) ||
        (sample->sqi < 40U)) {
        ++ctx->poorSignalStreak;
    } else {
        ctx->poorSignalStreak = 0U;
    }

    if ((trackBackGap != 0U) && (ctx->backStageGapSatisfied == 0U)) {
        ctx->stageGapSec += sample->dtSec;
        if (ctx->stageGapSec > ML_WALK16_STAGE_MAX_GAP_SEC) {
            ctx->state = ML_WALK16_STATE_FINISHED;
            ctx->terminationReason = ML_WALK16_TERMINATION_INSUFFICIENT_DATA;
            return ERR_MSG_NORM;
        }
    }

    UpdateStageLockState(ctx);
    if (ctx->state == ML_WALK16_STATE_FINISHED) {
        return ERR_MSG_NORM;
    }

    if (ctx->poorSignalStreak >= 20U) {
        ctx->state = ML_WALK16_STATE_FINISHED;
        ctx->terminationReason = ML_WALK16_TERMINATION_POOR_SIGNAL;
        return ERR_MSG_NORM;
    }

    updatedMaxHeartRate = ml_walk16_update_max_heart_rate(
        (int)ctx->user.maxHeartRate, (int)ctx->user.age);
    if ((sample->heartRateValid != 0U) &&
        (updatedMaxHeartRate > (int)ctx->user.silentHeartRate)) {
        float reserveRatio = ((float)sample->heartRate -
            (float)ctx->user.silentHeartRate) /
            (float)(updatedMaxHeartRate - ctx->user.silentHeartRate);

        if ((reserveRatio >= ML_WALK16_HR_RESERVE_LIMIT) &&
            (ctx->elapsedSec >= ML_WALK16_MIN_DURATION_SEC)) {
            ctx->state = ML_WALK16_STATE_FINISHED;
            ctx->terminationReason = ML_WALK16_TERMINATION_HR_LIMIT;
            return ERR_MSG_NORM;
        }
    }

    if (ctx->motionDistanceM >= ML_WALK16_TARGET_DISTANCE_M) {
        ctx->state = ML_WALK16_STATE_FINISHED;
        ctx->terminationReason = ML_WALK16_TERMINATION_COMPLETED;
        return ERR_MSG_NORM;
    }

    if (ctx->elapsedSec >= ML_WALK16_MAX_DURATION_SEC) {
        ctx->state = ML_WALK16_STATE_FINISHED;
        ctx->terminationReason = ML_WALK16_TERMINATION_MAX_DURATION;
        return ERR_MSG_NORM;
    }

    return ERR_MSG_NORM;
}

int ml_walk16_push_step_sample(ml_walk16_ctx_t *ctx,
    const ml_walk16_step_sample_t *sample) {
    ml_walk16_speed_sample_t convertedSample;
    uint8_t speedValid = 0U;

    if ((ctx == NULL) || (sample == NULL)) {
        return ERR_MSG_NULL_INFO;
    }
    if (ctx->inputMode != ML_WALK16_INPUT_STEPS) {
        return ERR_MSG_SESSION_STATE;
    }

    convertedSample.heartRate = sample->heartRate;
    convertedSample.heartRateValid = sample->heartRateValid;
    convertedSample.sqi = sample->sqi;
    convertedSample.dtSec = sample->dtSec;
    convertedSample.speedMps = 0.0f;
    convertedSample.distanceDeltaM = 0.0f;

    if (sample->stepValid != 0U) {
        speedValid = ml_walk16_estimate_walk_motion_by_steps(ctx->walkHeightM,
            sample->deltaSteps, sample->dtSec, &convertedSample.speedMps,
            &convertedSample.distanceDeltaM);
    }
    convertedSample.speedValid = speedValid;
    printf("speedValid=%u\n", convertedSample.speedValid);

    return ml_walk16_push_speed_sample(ctx, &convertedSample);
}

int ml_walk16_get_result(ml_walk16_ctx_t *ctx, ml_walk16_result_t *result) {
    ml_walk16_stage_summary_t frontSummary;
    ml_walk16_stage_summary_t backSummary;
    ml_walk16_anchor_t anchors[2];
    ml_walk16_termination_reason_t reason;
    int updatedMaxHeartRate;
    uint8_t frontValid = 0U;
    uint8_t backValid = 0U;
    uint8_t anchorCount = 0U;
    uint8_t validStageCount = 0U;
    uint8_t averageQualityScore = 0U;
    uint8_t stageErr = ERR_MSG_STAGE_COUNT;

    if ((ctx == NULL) || (result == NULL)) {
        return ERR_MSG_NULL_INFO;
    }
    if (ctx->state == ML_WALK16_STATE_IDLE) {
        ml_walk16_reset_result(result);
        result->errMsg = ERR_MSG_SESSION_STATE;
        return ERR_MSG_SESSION_STATE;
    }

    reason = (ml_walk16_termination_reason_t)ResolveTerminationReason(ctx);
    ctx->state = ML_WALK16_STATE_FINISHED;
    ctx->terminationReason = reason;

    (void)memset(&frontSummary, 0, sizeof(frontSummary));
    (void)memset(&backSummary, 0, sizeof(backSummary));

    if (((ctx->frontStageLocked != 0U) || (ctx->frontStage.totalSamples > 0U)) &&
        (ml_walk16_finalize_stage_summary(&ctx->frontStage,
        (int)ctx->user.silentHeartRate, &frontSummary) == ERR_MSG_NORM)) {
        frontValid = (ctx->frontStageLocked != 0U) ? 1U
            : IsStageValid(&frontSummary);
        printf("frontValid=%u\n", frontValid);
    }

    if (((ctx->backStageLocked != 0U) || (ctx->backStage.totalSamples > 0U)) &&
        (ml_walk16_finalize_stage_summary(&ctx->backStage,
        (int)ctx->user.silentHeartRate, &backSummary) == ERR_MSG_NORM)) {
        backValid = (ctx->backStageLocked != 0U) ? 1U
            : IsStageValid(&backSummary);
        printf("backValid=%u\n", backValid);
    }

    updatedMaxHeartRate = ml_walk16_update_max_heart_rate(
        (int)ctx->user.maxHeartRate, (int)ctx->user.age);

    if ((frontValid != 0U) && (backValid != 0U)) {
        if (ml_walk16_build_anchor_from_stage(&frontSummary,
            (int)ctx->user.silentHeartRate, updatedMaxHeartRate, 2.0f,
            &anchors[anchorCount]) == ERR_MSG_NORM) {
            ++anchorCount;
        }
        if (ml_walk16_build_anchor_from_stage(&backSummary,
            (int)ctx->user.silentHeartRate, updatedMaxHeartRate, 4.0f,
            &anchors[anchorCount]) == ERR_MSG_NORM) {
            ++anchorCount;
        }
        validStageCount = 2U;
        averageQualityScore = (uint8_t)((frontSummary.qualityScore +
            backSummary.qualityScore) / 2U);
    }
    validStageCount = (uint8_t)((frontValid != 0U ? 1U : 0U) +
        (backValid != 0U ? 1U : 0U));

    if (anchorCount == 0U) {
        if ((ctx->frontStage.totalSamples == 0U) && (ctx->backStage.totalSamples == 0U)) {
            stageErr = ERR_MSG_STAGE_EMPTY;
        } else if (((ctx->frontStage.totalSamples > 0U) &&
            ((ctx->frontStage.heartRateCount == 0U) ||
            (ctx->frontStage.speedCount == 0U))) ||
            ((ctx->backStage.totalSamples > 0U) &&
            ((ctx->backStage.heartRateCount == 0U) ||
            (ctx->backStage.speedCount == 0U)))) {
            stageErr = ERR_MSG_STAGE_SAMPLE_MISSING;
        } else if (((ctx->frontStage.heartRateCount > 0U) &&
            ((ctx->frontStage.heartRateSum / (float)ctx->frontStage.heartRateCount) <=
            (float)ctx->user.silentHeartRate)) ||
            ((ctx->backStage.heartRateCount > 0U) &&
            ((ctx->backStage.heartRateSum / (float)ctx->backStage.heartRateCount) <=
            (float)ctx->user.silentHeartRate))) {
            stageErr = ERR_MSG_STAGE_HR_INVALID;
        } else if (validStageCount < 2U) {
            stageErr = ERR_MSG_STAGE_COUNT;
        }

        ml_walk16_reset_result(result);
        result->terminationReason = ML_WALK16_TERMINATION_INSUFFICIENT_DATA;
        result->errMsg = stageErr;
        result->validStageCount = validStageCount;
        return stageErr;
    }

    return FinalizeFromAnchors(ctx, anchors, anchorCount, validStageCount,
        averageQualityScore, reason, result);
}

uint8_t ml_walk16_is_finished(const ml_walk16_ctx_t *ctx) {
    if (ctx == NULL) {
        return 0U;
    }
    return (ctx->state == ML_WALK16_STATE_FINISHED) ? 1U : 0U;
}

const char *ml_walk16_termination_reason_name(
    ml_walk16_termination_reason_t reason) {
    switch (reason) {
        case ML_WALK16_TERMINATION_COMPLETED:
            return "正常完成";
        case ML_WALK16_TERMINATION_USER_STOPPED:
            return "用户主动结束";
        case ML_WALK16_TERMINATION_HR_LIMIT:
            return "达到心率储备上限";
        case ML_WALK16_TERMINATION_POOR_SIGNAL:
            return "信号质量过差";
        case ML_WALK16_TERMINATION_MAX_DURATION:
            return "达到最大时长";
        case ML_WALK16_TERMINATION_INSUFFICIENT_DATA:
            return "有效信息不足";
        case ML_WALK16_TERMINATION_NONE:
        default:
            return "未结束";
    }
}
