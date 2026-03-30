#include <stdio.h>
#include "ls_aerobics.h"

int main() {
    struct LSAerobicsInput info;
    struct LSAerobicsOutput result;
    int heartRates[] = {126, 127, 128, 129, 130, 131, 132, 133, 134};

    info.silentHeartRate = 60;            // 静息心率
    info.distance        = 1670;          // 距离
    info.heartRates      = heartRates;    // 心率数组
    info.heartRatesSize  = 9;             // 心率数组尺寸
    info.maxHeartRate    = 184;           // 最大心率
    info.age             = 34;
    info.sex             = 1;             // 性别男 
    info.lastAerobics    = LAST_AEROBICS_NONE;  // 上一次有氧能力不存在

    ls_aerobics_get_result(&info, &result);

    printf("aerobics: %f, fitnessAge: %d, errMsg: %d\n",
        result.aerobics, result.fitnessAge, result.errMsg);

    return 0;
}
