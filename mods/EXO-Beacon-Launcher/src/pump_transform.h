#ifndef EXO_PUMP_TRANSFORM_H
#define EXO_PUMP_TRANSFORM_H

#include <math.h>
#include <string.h>

/* Column-major affine matrices use 12..14 for their world translation.
 * Scale, shear and mirrored bases are supported; a singular basis is not.
 * The double determinant avoids rejecting finite float scales solely because
 * their determinant would overflow or underflow float. It does not change the
 * float arithmetic used for the native world-position formula below.
 */
static inline int qp_transform_valid(const float matrix[16])
{
    unsigned i;
    double determinant;
    if (!matrix) return 0;
    for (i = 0; i < 16; ++i)
        if (!isfinite(matrix[i])) return 0;
    if (fabsf(matrix[3]) > 0.00001f ||
        fabsf(matrix[7]) > 0.00001f ||
        fabsf(matrix[11]) > 0.00001f ||
        fabsf(matrix[15] - 1.0f) > 0.00001f) return 0;

    determinant =
        (double)matrix[0] * ((double)matrix[5] * matrix[10] -
                             (double)matrix[9] * matrix[6]) -
        (double)matrix[4] * ((double)matrix[1] * matrix[10] -
                             (double)matrix[9] * matrix[2]) +
        (double)matrix[8] * ((double)matrix[1] * matrix[6] -
                             (double)matrix[5] * matrix[2]);
    return isfinite(determinant) && determinant != 0.0;
}

/* Returns 1 on success, 0 for unsupported input or nonfinite output. On
 * failure out is unchanged. out may alias local or any part of parent.
 */
static inline int qp_world_position(const float parent[16], const float local[3],
                                    float out[3])
{
    float position[3];
    unsigned i;
    if (!out || !local || !qp_transform_valid(parent)) return 0;
    for (i = 0; i < 3; ++i)
        if (!isfinite(local[i])) return 0;

    position[0] = parent[0] * local[0] + parent[4] * local[1] +
                  parent[8] * local[2] + parent[12];
    position[1] = parent[1] * local[0] + parent[5] * local[1] +
                  parent[9] * local[2] + parent[13];
    position[2] = parent[2] * local[0] + parent[6] * local[1] +
                  parent[10] * local[2] + parent[14];
    for (i = 0; i < 3; ++i)
        if (!isfinite(position[i])) return 0;
    memcpy(out, position, sizeof(position));
    return 1;
}

/* Copy current bit for bit, replacing only 12..14 with parent * base.
 * The caller supplies C-owned samples and output storage. All inputs may
 * overlap out, including current == parent == out; failure leaves the
 * complete output unchanged.
 */
static inline int qp_neutral_pose(const float parent[16], const float current[16],
                                  const float base[3], float out[16])
{
    float position[3];
    float result[16];
    if (!out || !qp_transform_valid(current) ||
        !qp_world_position(parent, base, position)) return 0;
    memcpy(result, current, sizeof(result));
    memcpy(&result[12], position, sizeof(position));
    memcpy(out, result, sizeof(result));
    return 1;
}

#endif
