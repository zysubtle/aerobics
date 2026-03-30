#include <stdio.h>
#include "ml_aerobics.h"

int main(void) {
    struct MLAerobicsInput info;
    struct MLAerobicsOutput result;
    uint8_t heartRates[HEART_RATES_SIZE];
    uint16_t i;

    for (i = 0; i < HEART_RATES_SIZE; ++i) {
        if (i < 40U) {
            heartRates[i] = (uint8_t)(138U + (i % 3U));
        } else if (i < 320U) {
            heartRates[i] = (uint8_t)(148U + (i % 6U));
        } else {
            heartRates[i] = (uint8_t)(154U + (i % 4U));
        }
    }

    info.silentHeartRate = 60;            // 静息心率
    info.distance        = 2200.0f;       // 12 分钟跑距离，单位 m
    info.heartRates      = heartRates;    // 心率数组
    info.heartRatesSize  = HEART_RATES_SIZE;
    info.maxHeartRate    = 184;           // 最大心率
    info.age             = 34;
    info.sex             = 1;             // 性别男
    info.lastAerobics    = LAST_AEROBICS_NONE;  // 首次计算，无历史值

    ml_aerobics_get_result(&info, &result);

    printf("aerobics: %.2f\n", result.aerobics);
    printf("fitnessAge: %u\n", result.fitnessAge);
    printf("errMsg: %u\n", result.errMsg);

    return 0;
}
