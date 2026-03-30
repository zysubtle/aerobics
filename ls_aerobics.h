#ifndef _LS_AEROBICS_H_
#define _LS_AEROBICS_H_
//#include "main.h"
#include "rtos.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
//#include "ls_log.h"

//debug output
#define ALGO_LS_AEROBICS_LOG_ENABLE

#define HEART_RATES_SIZE            (360)  // 计算心率中位数的数组大小，6 * 60 = 360
#define LAST_AEROBICS_NONE          (-1.0f)   // 平滑时如果不存在上一次有氧能力值
#define LAST_AEROBICS_EXPCEPTION    (-2.0f)   // 平滑时如果传入了错误的有氧能力值
#define ERR_MSG_NORM                (0)    // 无错误
#define ERR_MSG_HR_SIZE             (1)   // 心率数组长度错误
#define ERR_MSG_DISTANCE            (2)   // 距离错误


// 输入结构体
typedef struct LSAerobicsInput{
    uint8_t silentHeartRate; // 静息心率
    float distance; // 12分钟跑距离
    uint8_t* heartRates; // 6分钟心率数组
    uint16_t heartRatesSize; // 数组长度
    uint16_t maxHeartRate; // 最大心率
    uint8_t age; // 年龄
    uint8_t sex; // 性别
    float lastAerobics; // 上一次有氧能力值
} input_t;


// 输出结构体
typedef struct LSAerobicsOutput{
    float aerobics; // 有氧能力值
    uint8_t fitnessAge; // 身体年龄
    uint8_t errMsg; 
} output_t;


// 调用接口
void ls_aerobics_get_result(input_t *info, output_t *result);

#endif/*end of _LS_AEROBICS_H_ file*/

