#include "mrajg/volume.h"
#include "mrajg/kernels.h"

uint8_t mrajg_volume_up(uint8_t v)
{
    return (uint8_t)mrajg_clamp_i32((int32_t)v + 1, 0, (int32_t)MRAJG_VOLUME_MAX);
}

uint8_t mrajg_volume_down(uint8_t v)
{
    int32_t c = mrajg_clamp_i32((int32_t)v, 0, (int32_t)MRAJG_VOLUME_MAX);
    return (uint8_t)mrajg_clamp_i32(c - 1, 0, (int32_t)MRAJG_VOLUME_MAX);
}
