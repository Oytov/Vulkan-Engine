#ifndef oyt_SimplexF2D_h
#define oyt_SimplexF2D_h
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*------------------------------------------------Scalar Declarations------------------------------------------------*/

/**
 * @brief Evalues simplex noise in 2D
 *
 * @param[in]   seed  uint32 seed
 * @param[in]   x     X coordinate of sample point
 * @param[in]   y     Y coordinate of sample point
 *
 * @return Value of simplex noise at that point in range (-1, +1)
 */
float oyt_simplexFast2D(
	uint32_t seed,
	float x,
	float y
);

/**
 * @brief Evalues simplex noise in 2D and its gradient
 *
 * @param[in]   seed        uint32 seed
 * @param[in]   x           X coordinate of sample point
 * @param[in]   y           Y coordinate of sample point
 * @param[out]  pGradientX  X component of gradient
 * @param[out]  pGradientY  Y component of gradient
 *
 * @return Value of simplex noise at that point in range (-1, +1)
 */
float oyt_simplexFast2D_grad(
	uint32_t seed,
	float x,
	float y,
	float *pGradientX,
	float *pGradientY
);

/**
 * @brief Evalues simplex noise in 2D, its gradient and laplacian
 *
 * @param[in]   seed        uint32 seed
 * @param[in]   x           X coordinate of sample point
 * @param[in]   y           Y coordinate of sample point
 * @param[out]  pGradientX  X component of gradient
 * @param[out]  pGradientY  Y component of gradient
 * @param[out]  pGradientY  Laplacian
 *
 * @return Value of simplex noise at that point in range (-1, +1)
 */
float oyt_simplexFast2D_grad_laplacian(
	uint32_t seed,
	float x,
	float y,
	float *pGradientX,
	float *pGradientY,
	float *pLaplacian
);


/*------------------------------------------------Vector Declarations------------------------------------------------*/

/**
 * @brief Evalues simplex noise in 2D
 *
 * Vectorised with SIMDe using avx, avx2 and fma intrinsics
 *
 * @param[in]   seed            uint32 seed
 * @param[in]   pointCount      Number of points to evaluate
 * @param[in]   pSamplePointsX  Sample points' x coordinate
 * @param[in]   pSamplePointsY  Sample points' y coordinate
 * @param[out]  pValues         Values
 */
void oyt_simplexFast2D_SIMD(
	uint32_t seed,
	size_t pointCount,
	const float pSamplePointsX[],
	const float pSamplePointsY[],
	float pValues[]
);

/**
 * @brief Evalues simplex noise in 2D and its gradient
 *
 * Vectorised with SIMDe using avx, avx2 and fma intrinsics
 *
 * @param[in]   seed            uint32 seed
 * @param[in]   pointCount      Number of points to evaluate
 * @param[in]   pSamplePointsX  Sample points' x coordinate
 * @param[in]   pSamplePointsY  Sample points' y coordinate
 * @param[out]  pValues         Values
 * @param[out]  pGradientsX     X component of gradients
 * @param[out]  pGradientsY     Y component of gradients
 */
void oyt_simplexFast2D_SIMD_grad(
	uint32_t seed,
	size_t pointCount,
	const float pSamplePointsX[],
	const float pSamplePointsY[],
	float pValues[],
	float pGradientsX[],
	float pGradientsY[]
);

/**
 * @brief Evalues simplex noise in 2D, its gradient and laplacian
 *
 * Vectorised with SIMDe using avx, avx2 and fma intrinsics
 *
 * @param[in]   seed            uint32 seed
 * @param[in]   pointCount      Number of points to evaluate
 * @param[in]   pSamplePointsX  Sample points' x coordinate
 * @param[in]   pSamplePointsY  Sample points' y coordinate
 * @param[out]  pValues         Values
 * @param[out]  pGradientsX     X component of gradients
 * @param[out]  pGradientsY     Y component of gradients
 * @param[out]  pLaplacians     Laplacians
 */
void oyt_simplexFast2D_SIMD_grad_laplacian(
	uint32_t seed,
	size_t pointCount,
	const float pSamplePointsX[],
	const float pSamplePointsY[],
	float pValues[],
	float pGradientsX[],
	float pGradientsY[],
	float pLaplacians[]
);

#ifdef __cplusplus
}
#endif

#endif // oyt_SimplexF2D_h