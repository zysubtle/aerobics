#ifndef _ML_AEROBICS_H_
#define _ML_AEROBICS_H_
#include <stdint.h>
#include <string.h>

// debug output
#define ALGO_ML_AEROBICS_LOG_ENABLE

#define HEART_RATES_SIZE            (360U)   // 代表性心率所需采样点数
#define MIN_DISTANCE                (822.0f) // 12 分钟跑有效距离下限，单位 m
#define MAX_DISTANCE                (5000.0f)// 12 分钟跑有效距离上限，单位 m
#define MIN_AGE                     (10U)    // 合法年龄下限
#define MAX_AGE                     (90U)    // 合法年龄上限
#define MIN_SILENT_HEART_RATE       (35U)    // 静息心率下限
#define MAX_SILENT_HEART_RATE       (120U)   // 静息心率上限
#define MIN_MAX_HEART_RATE          (120U)   // 最大心率下限
#define MAX_MAX_HEART_RATE          (230U)   // 最大心率上限
#define HR_REP_TRIM_RATIO           (0.10f)  // 代表性心率截尾比例
#define FIT_WEIGHT_MEASURED         (4.0f)   // 拟合时实测点权重
#define FIT_WEIGHT_PRIOR            (1.0f)   // 拟合时先验点权重
#define FIT_RMID_MIN                (0.05f)  // 心率储备比例下限保护
#define FIT_RMID_MAX                (0.98f)  // 心率储备比例上限保护
#define AEROBICS_MIN                (15.0f)  // 有氧能力结果下限保护
#define AEROBICS_MAX                (80.0f)  // 有氧能力结果上限保护
#define LAST_AEROBICS_NONE          (-1.0f)  // 不存在上一次有氧能力值
#define LAST_AEROBICS_EXPCEPTION    (-2.0f)  // 平滑逻辑未使用历史值

// 错误码定义
#define ERR_MSG_NORM                (0U)  // 无错误
#define ERR_MSG_HR_SIZE             (1U)  // 心率数组长度错误
#define ERR_MSG_DISTANCE            (2U)  // 距离不在有效范围内
#define ERR_MSG_NULL_INFO           (3U)  // 输入结构体为空
#define ERR_MSG_AGE                 (4U)  // 年龄不在有效范围内
#define ERR_MSG_SEX                 (5U)  // 性别值非法，只能为 1 或 2
#define ERR_MSG_SILENT_HR           (6U)  // 静息心率不在有效范围内
#define ERR_MSG_MAX_HR              (7U)  // 最大心率不在有效范围内
#define ERR_MSG_HR_RANGE            (8U)  // 静息心率必须小于最大心率
#define ERR_MSG_NULL_HEART_RATES    (9U)  // 心率数组指针为空
#define ERR_MSG_REPRESENTATIVE_HR   (10U) // 代表性心率非法
#define ERR_MSG_AEROBICS            (11U) // 有氧能力结果非法


// 输入结构体
typedef struct MLAerobicsInput{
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
typedef struct MLAerobicsOutput{
    float aerobics; // 有氧能力值
    uint8_t fitnessAge; // 身体年龄
    uint8_t errMsg; 
} output_t;


// 调用接口
void ml_aerobics_get_result(input_t *info, output_t *result);

#endif/*end of _ML_AEROBICS_H_ file*/

