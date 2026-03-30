/**
 * 有氧能力计算
 * 1. 通过截尾均值得到代表性心率，不修改原始心率数组。
 * 2. 在心率储备域中使用三点加权约束拟合，估计有氧能力。
 * 3. 可选地与上一次结果做平滑，再映射为身体年龄。
 */

#include "ml_aerobics.h"

#if defined(ALGO_ML_AEROBICS_LOG_ENABLE) && defined(__has_include)
#if __has_include("SEGGER_RTT.h")
#include "SEGGER_RTT.h"
#define LOCAL_DEBUG(...) SEGGER_RTT_printf(0, __VA_ARGS__)
#else
#define LOCAL_DEBUG(...) ((void)0)
#endif
#else
#define LOCAL_DEBUG(...) ((void)0)
#endif

#define AEROBICS_SMOOTH_ALPHA_OLD   (0.8f)
#define AEROBICS_SMOOTH_ALPHA_NEW   (0.2f)
#define FITNESS_TABLE_SIZE          (6)
#define SECONDS_IN_12_MINUTES       (720.0f)
#define VO2_SPEED_SCALE             (44.73f)
#define VO2_SPEED_OFFSET            (504.9f)
#define VO2_PRIOR_SCALE             (15.3f)

static float ClampFloat(float value, float minValue, float maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

static int ClampInt(int value, int minValue, int maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

static float RoundTo2Decimals(float value) {
    return ((int)(value * 100.0f + 0.5f)) / 100.0f;
}

static void SetErrorResult(output_t *result, uint8_t errMsg) {
    result->aerobics = 0.0f;
    result->fitnessAge = 0U;
    result->errMsg = errMsg;
}

/* 原始思路仍为 207 - 0.7 * age，并与输入最大心率取较大值，再做边界保护。 */
static int UpdateMaxHeartRate(int maxHeartRate, int age) {
    float estimatedByAge = 207.0f - 0.7f * (float)age;
    int estimatedMaxHeartRate = (int)(estimatedByAge + 0.5f);
    int measuredMaxHeartRate = ClampInt(maxHeartRate,
        (int)MIN_MAX_HEART_RATE, (int)MAX_MAX_HEART_RATE);

    if (measuredMaxHeartRate >= estimatedMaxHeartRate) {
        return measuredMaxHeartRate;
    }

    return ClampInt(estimatedMaxHeartRate,
        (int)MIN_MAX_HEART_RATE, (int)MAX_MAX_HEART_RATE);
}

/* 使用截尾均值作为代表性心率：排序后去掉前后各 10%，不足时退化为普通均值。 */
static float CalculateTrimmedMeanHeartRate(const uint8_t *heartRates, int size) {
    uint8_t sortedHeartRates[HEART_RATES_SIZE];
    int trimCount;
    int startIndex;
    int endIndex;
    int i;
    unsigned int sum = 0U;

    if ((heartRates == NULL) || (size <= 0) || (size > (int)HEART_RATES_SIZE)) {
        return 0.0f;
    }

    for (i = 0; i < size; ++i) {
        sortedHeartRates[i] = heartRates[i];
    }

    for (i = 1; i < size; ++i) {
        uint8_t key = sortedHeartRates[i];
        int j = i - 1;

        while ((j >= 0) && (sortedHeartRates[j] > key)) {
            sortedHeartRates[j + 1] = sortedHeartRates[j];
            --j;
        }
        sortedHeartRates[j + 1] = key;
    }

    trimCount = (int)((float)size * HR_REP_TRIM_RATIO);
    if ((trimCount <= 0) || ((size - trimCount * 2) <= 0)) {
        startIndex = 0;
        endIndex = size;
    } else {
        startIndex = trimCount;
        endIndex = size - trimCount;
    }

    for (i = startIndex; i < endIndex; ++i) {
        sum += sortedHeartRates[i];
    }

    return (float)sum / (float)(endIndex - startIndex);
}

/*
 * 在心率储备域做三点加权约束拟合：
 * Q0=(0,0)       : 静息点
 * Q1=(r_mid,v_mean): 实测中间点
 * Q2=(1,v_prior) : 经验先验最大点
 * 模型为 v = Vmax * r，只估计一个参数 Vmax。
 */
static float CalculateAerobicsByReserveFit(float distance,
    float representativeHeartRate, int silentHeartRate, int maxHeartRate) {
    float hrRest = (float)silentHeartRate;
    float hrMax = (float)maxHeartRate;
    float heartRateReserve;
    float rMid;
    float vMean;
    float vo2Prior;
    float vPrior;
    float numerator;
    float denominator;
    float vMax;
    float aerobics;

    if (hrMax <= hrRest) {
        return 0.0f;
    }

    heartRateReserve = hrMax - hrRest;
    rMid = (representativeHeartRate - hrRest) / heartRateReserve;
    rMid = ClampFloat(rMid, FIT_RMID_MIN, FIT_RMID_MAX);

    vMean = distance / SECONDS_IN_12_MINUTES;
    vo2Prior = (hrMax / hrRest) * VO2_PRIOR_SCALE;
    vPrior = (vo2Prior * VO2_SPEED_SCALE + VO2_SPEED_OFFSET) /
        SECONDS_IN_12_MINUTES;

    numerator = FIT_WEIGHT_MEASURED * rMid * vMean + FIT_WEIGHT_PRIOR * vPrior;
    denominator = FIT_WEIGHT_MEASURED * rMid * rMid + FIT_WEIGHT_PRIOR;
    if (denominator <= 0.0f) {
        return 0.0f;
    }

    vMax = numerator / denominator;
    aerobics = (vMax * SECONDS_IN_12_MINUTES - VO2_SPEED_OFFSET) /
        VO2_SPEED_SCALE;

    return RoundTo2Decimals(ClampFloat(aerobics, AEROBICS_MIN, AEROBICS_MAX));
}

/* 历史值平滑：降低单次测试抖动，保留上次结果 80%，本次结果 20%。 */
static float SmoothAerobics(float currentAerobics, float lastAerobics) {
    float smoothAerobics;

    if ((lastAerobics == LAST_AEROBICS_NONE) || (lastAerobics <= 0.0f)) {
        return LAST_AEROBICS_EXPCEPTION;
    }

    smoothAerobics = lastAerobics * AEROBICS_SMOOTH_ALPHA_OLD +
        currentAerobics * AEROBICS_SMOOTH_ALPHA_NEW;

    return RoundTo2Decimals(smoothAerobics);
}

/* 按固定阈值表将 VO2max 近似值分段映射到身体年龄。 */
static int calculateSportAge(float aerobics, int sex) {
    static const float kMaxVo2FitnessMale[FITNESS_TABLE_SIZE] =
        {46.28f, 45.70f, 44.40f, 42.40f, 38.30f, 35.53f};
    static const float kMaxVo2FitnessFemale[FITNESS_TABLE_SIZE] =
        {40.93f, 39.50f, 36.70f, 35.10f, 31.40f, 29.07f};
    static const int kFitnessAgeBands[FITNESS_TABLE_SIZE] =
        {20, 25, 35, 45, 55, 59};

    const float *maxVo2Fitness = NULL;
    const int n = FITNESS_TABLE_SIZE;
    int fitnessAge = 0;
    int i;

    if (sex == 1) {
        maxVo2Fitness = kMaxVo2FitnessMale;
    } else if (sex == 2) {
        maxVo2Fitness = kMaxVo2FitnessFemale;
    } else {
        return fitnessAge;
    }

    if (aerobics >= maxVo2Fitness[0]) {
        return kFitnessAgeBands[0];
    }

    if (aerobics <= maxVo2Fitness[n - 1]) {
        return kFitnessAgeBands[n - 1];
    }

    for (i = 1; i < n; ++i) {
        if (aerobics > maxVo2Fitness[i]) {
            float ratio = (maxVo2Fitness[i - 1] - aerobics) /
                (maxVo2Fitness[i - 1] - maxVo2Fitness[i]);

            if ((i == 1) || (i == (n - 1))) {
                fitnessAge = kFitnessAgeBands[i - 1] + (int)(5.0f * ratio);
            } else {
                fitnessAge = kFitnessAgeBands[i - 1] + (int)(10.0f * ratio);
            }
            return fitnessAge;
        }
    }

    return kFitnessAgeBands[n - 1];
}

void ml_aerobics_get_result(input_t *info, output_t *result) {
    int updatedMaxHeartRate;
    float representativeHeartRate;
    float currentAerobics;
    float outputAerobics;
    float smoothAerobics;
    int fitnessAge;

    if (result == NULL) {
        return;
    }

    SetErrorResult(result, ERR_MSG_NORM);

    if (info == NULL) {
        SetErrorResult(result, ERR_MSG_NULL_INFO);
        return;
    }

    if (info->heartRates == NULL) {
        SetErrorResult(result, ERR_MSG_NULL_HEART_RATES);
        return;
    }

    if (info->heartRatesSize != HEART_RATES_SIZE) {
        SetErrorResult(result, ERR_MSG_HR_SIZE);
        return;
    }

    if ((info->distance < MIN_DISTANCE) || (info->distance > MAX_DISTANCE)) {
        SetErrorResult(result, ERR_MSG_DISTANCE);
        return;
    }

    if ((info->age < MIN_AGE) || (info->age > MAX_AGE)) {
        SetErrorResult(result, ERR_MSG_AGE);
        return;
    }

    if ((info->sex != 1U) && (info->sex != 2U)) {
        SetErrorResult(result, ERR_MSG_SEX);
        return;
    }

    if ((info->silentHeartRate < MIN_SILENT_HEART_RATE) ||
        (info->silentHeartRate > MAX_SILENT_HEART_RATE)) {
        SetErrorResult(result, ERR_MSG_SILENT_HR);
        return;
    }

    if ((info->maxHeartRate < MIN_MAX_HEART_RATE) ||
        (info->maxHeartRate > MAX_MAX_HEART_RATE)) {
        SetErrorResult(result, ERR_MSG_MAX_HR);
        return;
    }

    if (info->silentHeartRate >= info->maxHeartRate) {
        SetErrorResult(result, ERR_MSG_HR_RANGE);
        return;
    }

    LOCAL_DEBUG("-----------ml_AlgoAerobic: --Aerobic-- ml_aerobics_get_result ! \n");

    updatedMaxHeartRate = UpdateMaxHeartRate((int)info->maxHeartRate,
        (int)info->age);
    LOCAL_DEBUG("-----------ml_AlgoAerobic: updatedMaxHeartRate == %d \n",
        updatedMaxHeartRate);

    if (updatedMaxHeartRate <= (int)info->silentHeartRate) {
        SetErrorResult(result, ERR_MSG_HR_RANGE);
        return;
    }

    representativeHeartRate = CalculateTrimmedMeanHeartRate(info->heartRates,
        (int)info->heartRatesSize);
    LOCAL_DEBUG("-----------ml_AlgoAerobic: representativeHeartRate == %f \n",
        representativeHeartRate);

    if ((representativeHeartRate <= (float)info->silentHeartRate) ||
        (representativeHeartRate >= (float)updatedMaxHeartRate)) {
        SetErrorResult(result, ERR_MSG_REPRESENTATIVE_HR);
        return;
    }

    currentAerobics = CalculateAerobicsByReserveFit(info->distance,
        representativeHeartRate, (int)info->silentHeartRate,
        updatedMaxHeartRate);
    LOCAL_DEBUG("-----------ml_AlgoAerobic: currentAerobics == %f \n",
        currentAerobics);

    if ((currentAerobics < AEROBICS_MIN) || (currentAerobics > AEROBICS_MAX)) {
        SetErrorResult(result, ERR_MSG_AEROBICS);
        return;
    }

    smoothAerobics = SmoothAerobics(currentAerobics, info->lastAerobics);
    if (smoothAerobics == LAST_AEROBICS_EXPCEPTION) {
        outputAerobics = currentAerobics;
    } else {
        outputAerobics = smoothAerobics;
    }

    fitnessAge = calculateSportAge(outputAerobics, (int)info->sex);

    result->aerobics = outputAerobics;
    result->fitnessAge = (uint8_t)fitnessAge;
    result->errMsg = ERR_MSG_NORM;

    LOCAL_DEBUG("-----------ml_AlgoAerobic: outputAerobics == %f \n",
        outputAerobics);
    LOCAL_DEBUG("-----------ml_AlgoAerobic: fitnessAge == %u \n",
        result->fitnessAge);
}

