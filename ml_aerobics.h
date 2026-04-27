#ifndef _ML_AEROBICS_H_
#define _ML_AEROBICS_H_

#include <stdint.h>
#include <string.h>

#define ML_WALK16_TARGET_DISTANCE_M     (1600.0f)
#define ML_WALK16_STAGE_SPLIT_DISTANCE_M (800.0f)
#define ML_WALK16_STAGE_MAX_GAP_SEC      (30.0f)
#define ML_WALK16_MIN_AGE               (10U)
#define ML_WALK16_MAX_AGE               (90U)
#define ML_WALK16_MIN_SILENT_HR         (35U)
#define ML_WALK16_MAX_SILENT_HR         (120U)
#define ML_WALK16_MIN_MAX_HR            (120U)
#define ML_WALK16_MAX_MAX_HR            (230U)
#define ML_WALK16_MIN_HEIGHT_M          (1.20f)
#define ML_WALK16_MAX_HEIGHT_M          (2.20f)
#define ML_WALK16_MAX_DURATION_SEC      (1200.0f)
#define ML_WALK16_MIN_DURATION_SEC      (300.0f)
#define ML_WALK16_HR_RESERVE_LIMIT      (0.78f)
#define ML_WALK16_LAST_AEROBICS_NONE    (-1.0f)
#define ML_WALK16_LAST_AEROBICS_UNUSED  (-2.0f)

#define ERR_MSG_NORM                    (0U)
#define ERR_MSG_NULL_INFO               (1U)
#define ERR_MSG_AGE                     (2U)
#define ERR_MSG_SEX                     (3U)
#define ERR_MSG_SILENT_HR               (4U)
#define ERR_MSG_MAX_HR                  (5U)
#define ERR_MSG_HR_RANGE                (6U)
#define ERR_MSG_AEROBICS                (7U)
#define ERR_MSG_STAGE_COUNT             (8U)
#define ERR_MSG_STAGE_EMPTY             (9U)
#define ERR_MSG_STAGE_SAMPLE_MISSING    (10U)
#define ERR_MSG_STAGE_HR_INVALID        (11U)
#define ERR_MSG_STAGE_ANCHOR_MISSING    (12U)
#define ERR_MSG_SESSION_STATE           (13U)
#define ERR_MSG_SIGNAL_QUALITY          (14U)
#define ERR_MSG_HEIGHT                  (15U)
#define ERR_MSG_SAMPLE_INTERVAL         (16U)

typedef enum MLWalk16State {
    ML_WALK16_STATE_IDLE = 0,
    ML_WALK16_STATE_RUNNING = 1,
    ML_WALK16_STATE_FINISHED = 2
} ml_walk16_state_t;

typedef enum MLWalk16InputMode {
    ML_WALK16_INPUT_NONE = 0,
    ML_WALK16_INPUT_SPEED = 1,
    ML_WALK16_INPUT_STEPS = 2
} ml_walk16_input_mode_t;

typedef enum MLWalk16TerminationReason {
    ML_WALK16_TERMINATION_NONE = 0,
    ML_WALK16_TERMINATION_COMPLETED = 1,
    ML_WALK16_TERMINATION_USER_STOPPED = 2,
    ML_WALK16_TERMINATION_HR_LIMIT = 3,
    ML_WALK16_TERMINATION_POOR_SIGNAL = 4,
    ML_WALK16_TERMINATION_MAX_DURATION = 5,
    ML_WALK16_TERMINATION_INSUFFICIENT_DATA = 6
} ml_walk16_termination_reason_t;

typedef struct MLWalk16User {
    uint8_t age;
    uint8_t sex;
    uint8_t silentHeartRate;
    uint16_t maxHeartRate;
    float lastAerobics;
} ml_walk16_user_t;

typedef struct MLWalk16SpeedSample {
    uint8_t heartRate;
    float speedMps;
    float distanceDeltaM;
    float dtSec;
    uint8_t heartRateValid;
    uint8_t speedValid;
    uint8_t sqi;
} ml_walk16_speed_sample_t;

typedef struct MLWalk16StepSample {
    uint8_t heartRate;
    uint16_t deltaSteps;
    float dtSec;
    uint8_t heartRateValid;
    uint8_t stepValid;
    uint8_t sqi;
} ml_walk16_step_sample_t;

typedef struct MLWalk16Result {
    float aerobics;
    float aerobicsRaw;
    uint8_t confidence;
    uint8_t validStageCount;
    uint8_t errMsg;
    ml_walk16_termination_reason_t terminationReason;
} ml_walk16_result_t;

typedef struct MLWalk16StageStats {
    uint16_t totalSamples;
    uint16_t validJointSamples;
    uint16_t heartRateCount;
    uint16_t speedCount;
    uint32_t sqiSum;
    float durationSec;
    float distanceM;
    float heartRateSum;
    float heartRateSumSq;
    float speedSum;
    float speedSumSq;
} ml_walk16_stage_stats_t;

typedef struct MLWalk16Context {
    ml_walk16_state_t state;
    ml_walk16_input_mode_t inputMode;
    ml_walk16_user_t user;
    float walkHeightM;
    float elapsedSec;
    float motionDistanceM;
    float stageGapSec;
    uint8_t frontStageLocked;
    uint8_t backStageLocked;
    uint8_t backStageGapSatisfied;
    uint8_t backStageRetryCount;
    uint16_t poorSignalStreak;
    ml_walk16_termination_reason_t terminationReason;
    ml_walk16_stage_stats_t frontStage;
    ml_walk16_stage_stats_t backStage;
} ml_walk16_ctx_t;

int ml_walk16_init_with_speed(ml_walk16_ctx_t *ctx,
    const ml_walk16_user_t *user);
int ml_walk16_init_with_steps(ml_walk16_ctx_t *ctx,
    const ml_walk16_user_t *user, float heightM);
int ml_walk16_push_speed_sample(ml_walk16_ctx_t *ctx,
    const ml_walk16_speed_sample_t *sample);
int ml_walk16_push_step_sample(ml_walk16_ctx_t *ctx,
    const ml_walk16_step_sample_t *sample);
int ml_walk16_get_result(ml_walk16_ctx_t *ctx,
    ml_walk16_result_t *result);
uint8_t ml_walk16_is_finished(const ml_walk16_ctx_t *ctx);
const char *ml_walk16_termination_reason_name(
    ml_walk16_termination_reason_t reason);

#endif /* end of _ML_AEROBICS_H_ file */

