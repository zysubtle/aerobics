# 1.6km 快走有氧能力算法

## 项目简介

本项目已经收敛为单一场景：`1.6km 快走` 有氧能力估算。

当前版本只保留两条输入链路：

1. `速度输入`
  - 固件直接提供 `heartRate + speedMps + distanceDeltaM + dtSec`
2. `步数输入`
  - 固件提供 `heartRate + deltaSteps + dtSec`
  - 算法内部基于身高估算速度和距离

外部接口统一使用 `ml_walk16_*`，不再暴露多协议配置。

## 对外接口

调用方只需要包含：

```c
#include "ml_aerobics.h"
```

主要接口如下：

```c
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
```

## 用户信息

```c
typedef struct MLWalk16User {
    uint8_t age;
    uint8_t sex;
    uint8_t silentHeartRate;
    uint16_t maxHeartRate;
    float lastAerobics;
} ml_walk16_user_t;
```

说明：

- `sex`：`1` 男，`2` 女
- `lastAerobics`：如果没有历史值，传 `ML_WALK16_LAST_AEROBICS_NONE`

## 速度输入样本

```c
typedef struct MLWalk16SpeedSample {
    uint8_t heartRate;
    float speedMps;
    float distanceDeltaM;
    float dtSec;
    uint8_t heartRateValid;
    uint8_t speedValid;
    uint8_t sqi;
} ml_walk16_speed_sample_t;
```

## 步数输入样本

```c
typedef struct MLWalk16StepSample {
    uint8_t heartRate;
    uint16_t deltaSteps;
    float dtSec;
    uint8_t heartRateValid;
    uint8_t stepValid;
    uint8_t sqi;
} ml_walk16_step_sample_t;
```

步数模式下，算法内部会估算：

- `cadenceSpm = deltaSteps * 60 / dtSec`
- `stepLengthM = heightM * ratioWalk`
- `distanceDeltaM = deltaSteps * stepLengthM`
- `speedMps = distanceDeltaM / dtSec`

## 输出结果

```c
typedef struct MLWalk16Result {
    float aerobics;
    float aerobicsRaw;
    uint8_t confidence;
    uint8_t validStageCount;
    uint8_t errMsg;
    ml_walk16_termination_reason_t terminationReason;
} ml_walk16_result_t;
```

字段说明：

- `aerobics`：平滑后的最终结果
- `aerobicsRaw`：平滑前的原始结果
- `confidence`：结果置信度，范围 `0~100`
- `validStageCount`：有效阶段数，通常为 `0/1/2`
- `terminationReason`：结束原因

## 调用示例

### 速度输入

```c
#include "ml_walk16_demo_data.h"

ml_walk16_ctx_t ctx;
ml_walk16_result_t result;
size_t i;
size_t sampleCount;

sampleCount = sizeof(kWalk16DemoSpeedSamples) /
    sizeof(kWalk16DemoSpeedSamples[0]);

ml_walk16_init_with_speed(&ctx, &kWalk16DemoUser);
for (i = 0U; i < sampleCount; ++i) {
    ml_walk16_push_speed_sample(&ctx, &kWalk16DemoSpeedSamples[i]);
    if (ml_walk16_is_finished(&ctx) != 0U) {
        break;
    }
}

ml_walk16_get_result(&ctx, &result);
```

### 步数输入

```c
#include "ml_walk16_demo_data.h"

ml_walk16_ctx_t ctx;
ml_walk16_result_t result;
size_t i;
size_t sampleCount;

sampleCount = sizeof(kWalk16DemoStepSamples) /
    sizeof(kWalk16DemoStepSamples[0]);

ml_walk16_init_with_steps(&ctx, &kWalk16DemoStepUser,
    kWalk16DemoStepHeightM);
for (i = 0U; i < sampleCount; ++i) {
    ml_walk16_push_step_sample(&ctx, &kWalk16DemoStepSamples[i]);
    if (ml_walk16_is_finished(&ctx) != 0U) {
        break;
    }
}

ml_walk16_get_result(&ctx, &result);
```

## 结束条件

当前只保留以下结束条件：

- 到达 `1600m`
- 达到心率储备上限
- 信号质量持续过差
- 达到最大时长
- 用户提前停止后主动取结果

## 输入要求

- `age` 范围：`10~90`
- `silentHeartRate` 范围：`35~120`
- `maxHeartRate` 范围：`120~230`
- 必须满足：`silentHeartRate < maxHeartRate`
- 步数模式下 `heightM` 范围：`1.20~2.20`
- 推荐固定周期上报样本，例如 `1Hz`
- `distanceDeltaM` 传本周期增量，不要传累计距离

## 编译与运行

```bash
make clean all
./aerobics_demo
```

`main.c` 当前包含 2 个演示：

- 从 `ml_walk16_demo_data.h` 读取一组更接近真实快走过程的速度样本
- 从 `ml_walk16_demo_data.h` 读取一组更接近真实快走过程的步数样本

