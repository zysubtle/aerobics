/**
* 有氧能力计算
* 1. calculate12minRun接收静息心率，距离，平均心率，最大心率，返回有氧能力
* 2. smoothAerobics接收当前结果和上一次结果对有氧能力输出作平滑.
* 3. calculateSportAge接收平滑后有氧能力和性别，输出身体年龄
*/

#include "ls_aerobics.h"
#include "SEGGER_RTT.h"

#ifdef ALGO_LS_AEROBICS_LOG_ENABLE
#define LOCAL_DEBUG(...) SEGGER_RTT_printf(__VA_ARGS__)
#else
#define LOCAL_DEBUG(...)
#endif


static float Calculate12minRun(int silentHeartRate, float distance,
    int meanHeartRate, int maxHeartRate) {
    float hrrest = silentHeartRate;
    float d12 = distance / 1000.0f;
    float hrmean = meanHeartRate;
    float hrmax = maxHeartRate;

    float vo2_init = hrmax / hrrest * 15.3f;
    float v_init = (vo2_init * 44.73f + 504.9f) * 5.0f / 3600.0f;
    float v_mean = d12 * 5.0f / 3.6f;
    float x[] = {0, v_mean, v_init};
    float y[] = {hrrest, hrmean, hrmax};
    float p1 = (3.0f * (x[0] * y[0] + x[1] * y[1] + x[2] * y[2]) -
        (x[0] + x[1] + x[2]) * (y[0] + y[1] + y[2])) / (3.0f * (x[0] * x[0] +
        x[1]*x[1]+x[2]*x[2])-(x[0]+x[1]+x[2])*(x[0]+x[1]+x[2]));
    float p2 = ((y[0] + y[1] + y[2]) - p1 * (x[0] + x[1] + x[2])) / 3.0f;
    float v = (hrmax - p2) / p1;
    float vo2max = (v * 3600.0f / 5.0f - 504.9f) / 44.73f;

    // 四舍五入保留两位
    float aerobics = ((int) (vo2max * 100.0f + 0.5f)) / 100.0f;

    return aerobics;
}

static float SmoothAerobics(float aerobics, float lastAerobics) {
    if (lastAerobics == LAST_AEROBICS_NONE || lastAerobics <= 0) {
        return LAST_AEROBICS_EXPCEPTION;
    }

    float g = 0.8;
    float smoothAerobics = lastAerobics * g + aerobics * (1 - g);

    return ((int) (smoothAerobics * 100.0f + 0.5f)) / 100.0f;
}


static int calculateSportAge(float aerobics, int sex) {
    float maxVo2FitnessMale[]   = {46.28, 45.7, 44.4, 42.4, 38.3, 35.53};
    float maxVo2FitnessFemale[] = {40.93, 39.5, 36.7, 35.1, 31.4, 29.07};
    float *maxVo2Fitness;

    int fitnessAge = 0;

    if (sex == 1) { // male
        maxVo2Fitness = maxVo2FitnessMale;
    } else if (sex == 2) { // female
        maxVo2Fitness = maxVo2FitnessFemale;
    } else {
        return fitnessAge;
    }

    int age[] = {20, 25, 35, 45, 55, 59};
    if (aerobics >= maxVo2Fitness[0]) {
        fitnessAge = 20;
    } else if (aerobics <= maxVo2Fitness[5]) {
        fitnessAge = 59;
    } else {
        int i;
        for (i = 1; i < sizeof(maxVo2Fitness) / sizeof(maxVo2Fitness)[0]; i++) {
            if (maxVo2Fitness[i] - aerobics < 0) {
                break;
            }
        }

        float ratio = (maxVo2Fitness[i-1] - aerobics) / (maxVo2Fitness[i-1] -
            maxVo2Fitness[i]);
        if (i == 1 || i == 5) {
            fitnessAge = age[i-1] + (int) (5.0f * ratio);
        } else {
            fitnessAge = age[i-1] + (int) (10.0f * ratio);
        }
    }

    return fitnessAge;
}

static int UpdateMaxHeartRate(int maxHeartRate, int age) {
    int newVal = 207 - 0.7 * age;
    
    // 如果实际测得最大心率大于设定值则采用前者.
    if (maxHeartRate >= newVal) {
        return maxHeartRate;
    } else {
        return newVal;
    }
}


static float FindMedian(uint8_t *nums, uint16_t numsSize) {
    int temp;
    int i, j;
    // Sort the array nums in ascending order
    for(i = 0; i < numsSize - 1; i++) {
        for(j = i + 1; j < numsSize; j++) {
            if(nums[j] < nums[i]) {
                // swap elements
                temp = nums[i];
                nums[i] = nums[j];
                nums[j] = temp;
            }
        }
    }

    if(numsSize % 2 == 0) {
        // If there is an even number of elements,
        // return mean of the two elements in the middle
        return((nums[numsSize/2] + nums[numsSize/2-1]) / 2.0);
    } else {
        // Else return the element in the middle
        return nums[numsSize/2];
    }
}


void ls_aerobics_get_result(input_t *info, output_t *result) {
    // 判断心率数组长度
    if (info->heartRatesSize != HEART_RATES_SIZE) {
        result->errMsg = ERR_MSG_HR_SIZE;
        return;
    } else {
			  result->errMsg = ERR_MSG_NORM;
    }

    if (info->distance > 5000.0f || info->distance < 822.0f) {
        result->errMsg = ERR_MSG_DISTANCE;
        return;
    }
    LOCAL_DEBUG("-----------ls_AlgoAerobic: --Aerobic-- ls_aerobics_get_result ! \n");
    // 更新最大心率
    uint8_t maxHeartRate = UpdateMaxHeartRate(info->maxHeartRate, info->age);
    LOCAL_DEBUG("-----------ls_AlgoAerobic: maxHeartRate == %d \n",maxHeartRate);
    // 计算平均心率
    uint8_t meanHeartRate = FindMedian(info->heartRates, info->heartRatesSize);
    LOCAL_DEBUG("-----------ls_AlgoAerobic: meanHeartRate == %d \n",meanHeartRate);
    // 计算有氧能力
    float aerobics = Calculate12minRun(info->silentHeartRate, info->distance,
        meanHeartRate, maxHeartRate);
    LOCAL_DEBUG("-----------ls_AlgoAerobic: aerobics == %f \n",aerobics);
    // 平滑有氧能力
    float avgAerobics = SmoothAerobics(aerobics, info->lastAerobics);
    LOCAL_DEBUG("-----------ls_AlgoAerobic: avgAerobics == %f \n",avgAerobics);
    // 计算身体年龄
    int fitnessAge;
    if (avgAerobics == LAST_AEROBICS_EXPCEPTION) {
        fitnessAge = calculateSportAge(aerobics, info->sex);
        result->aerobics = aerobics;
        LOCAL_DEBUG("-----------ls_AlgoAerobic: error aerobics == %f \n",aerobics);
    } else {
        fitnessAge = calculateSportAge(avgAerobics, info->sex);
        result->aerobics = avgAerobics;    
        LOCAL_DEBUG("-----------ls_AlgoAerobic: right avgAerobics == %f \n",avgAerobics);
    }
    result->fitnessAge = (uint8_t)(fitnessAge);
    LOCAL_DEBUG("-----------ls_AlgoAerobic: right fitnessAge == %d \n",(uint8_t)(fitnessAge));

    return;
}

