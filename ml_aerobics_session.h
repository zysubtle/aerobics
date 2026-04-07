#ifndef _ML_AEROBICS_SESSION_H_
#define _ML_AEROBICS_SESSION_H_

#include "ml_aerobics.h"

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

#endif /* end of _ML_AEROBICS_SESSION_H_ file */
