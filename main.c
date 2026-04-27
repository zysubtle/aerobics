#include <stdio.h>

#include "ml_aerobics.h"
#include "ml_walk16_demo_data.h"
#include "3308_aero_array.h"

static void PrintResult(const ml_walk16_result_t *result) {
    printf("aerobics: %.2f\n", result->aerobics);
    printf("aerobics_raw: %.2f\n", result->aerobicsRaw);
    printf("confidence: %u\n", result->confidence);
    printf("termination_reason: %s\n",
        ml_walk16_termination_reason_name(result->terminationReason));
    printf("valid_stage_count: %u\n", result->validStageCount);
    printf("errMsg: %u\n", result->errMsg);
}

// static void DemoWalk16BySampleData(void) {
//     ml_walk16_ctx_t ctx;
//     ml_walk16_result_t result;
//     size_t i;
//     size_t sampleCount;

//     sampleCount = sizeof(kWalk16DemoSpeedSamples) /
//         sizeof(kWalk16DemoSpeedSamples[0]);

//     (void)ml_walk16_init_with_speed(&ctx, &kWalk16DemoUser);
//     for (i = 0U; i < sampleCount; ++i) {
//         (void)ml_walk16_push_speed_sample(&ctx, &kWalk16DemoSpeedSamples[i]);
//         if (ml_walk16_is_finished(&ctx) != 0U) {
//             break;
//         }
//     }

//     (void)ml_walk16_get_result(&ctx, &result);

//     printf("=== 演示：1.6km快走真实样本数据 ===\n");
//     PrintResult(&result);
//     printf("sample_count_used: %zu\n\n", (i < sampleCount) ? (i + 1U) : i);
// }

static void DemoWalk16ByStepSampleData(void) {
    ml_walk16_ctx_t ctx;
    ml_walk16_result_t result;
    size_t i;
    size_t sampleCount;

    sampleCount = sizeof(kWalk16DemoStepSamples) /
        sizeof(kWalk16DemoStepSamples[0]);

    (void)ml_walk16_init_with_steps(&ctx, &kWalk16DemoStepUser,
        kWalk16DemoStepHeightM);
    for (i = 0U; i < sampleCount; ++i) {
        (void)ml_walk16_push_step_sample(&ctx, &kWalk16DemoStepSamples[i]);
        if (ml_walk16_is_finished(&ctx) != 0U) {
            break;
        }
    }

    (void)ml_walk16_get_result(&ctx, &result);

    printf("=== 演示：1.6km快走真实步数样本数据 ===\n");
    PrintResult(&result);
    printf("step_sample_count_used: %zu\n\n", (i < sampleCount) ? (i + 1U) : i);
}

int main(void) {
    // DemoWalk16BySampleData();
    DemoWalk16ByStepSampleData();
    return 0;
}
