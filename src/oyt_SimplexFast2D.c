#include "oyt_SimplexFast2D.h"

#define OYTN__F2   0.3660254037844386f
#define OYTN__G2   0.2113248654051870f
#define OYTN__2xG2 0.4226497308103741f
#define OYTN__SIMPLEX_2D_K 99.2f

#define OYTN__SIMPLEX_2D_K_SIMD simde_mm256_set1_ps(OYTN__SIMPLEX_2D_K)

#include <stdint.h>
#include <math.h>

#include "simde/avx.h"
#include "simde/avx2.h"
#include "simde/fma.h"

// Fix for when not using compiler options as my clang mingw compiler doesn't provide roundevenf()
#if defined(__MINGW32__) && !defined(__UCRT__)
__attribute__((weak)) float roundevenf(float x) {
	return rintf(x);
}
#endif


/*-----------------------------------------------Scalar Implementation-----------------------------------------------*/

#define OYTN__HASH_FAST_2D_X_MULTI 0x3504F333u
#define OYTN__HASH_FAST_2D_Y_MULTI 0xF1BBCDCBu
#define OYTN__HASH_FAST_2D_MULTI 741103597u

/**
 * @brief Hashes a seed and a 2d coordinate (all uint32_t)
 */
inline static uint32_t oytn__hashFast2D(uint32_t seed, uint32_t x, uint32_t y) {
	x *= OYTN__HASH_FAST_2D_X_MULTI;
	y *= OYTN__HASH_FAST_2D_Y_MULTI;

	uint32_t h = seed ^ x ^ y;
	h *= OYTN__HASH_FAST_2D_MULTI;
	h ^= h >> 16;
	
	return h;
}

#define OYTN__GRADIENTS_FAST_2D_X_MACRO    \
	OYTN__X(-1.0f,         +0.0f        ), \
	OYTN__X(+1.0f,         +0.0f        ), \
	OYTN__X(+0.0f,         +1.0f        ), \
	OYTN__X(+0.0f,         -1.0f        ), \
	OYTN__X(-0.707106769f, +0.707106769f), \
	OYTN__X(-0.707106769f, -0.707106769f), \
	OYTN__X(+0.707106769f, +0.707106769f), \
	OYTN__X(+0.707106769f, -0.707106769f)

/**
 * @brief Chooses a 2D unit vector given a hash value
 */
inline static void oytn__getGradientFast2D(uint32_t hash, float *gx, float *gy) {
#define OYTN__X(x, y) {x, y}
	const float LUT[8][2] = { OYTN__GRADIENTS_FAST_2D_X_MACRO };
#undef OYTN__X

	const uint32_t idx = hash & 7u;

	*gx = LUT[idx][0];
	*gy = LUT[idx][1];
}

/**
 * @brief Calculates the vectors from the sample point to the simplex vertices and chooses gradients for all three
 */
inline static void oytn__simplexVertexVectorsAndGradientsFast2D(
	uint32_t seed,
	float x, float y,
	float xi[3], float yi[3],
	float g[3][2]
) {
	// Skewing to get first simplex point
	const float skew = OYTN__F2 * (x + y);
	const int32_t i0 = (int32_t)floorf(x + skew);
	const int32_t j0 = (int32_t)floorf(y + skew);

	// Unskew back to world space
	const float unskew = OYTN__G2 * (i0 + j0);

	// Vector from first simplex point
	xi[0] = x - (i0 - unskew);
	yi[0] = y - (j0 - unskew);

	// Delta of second simplex point, depending on which triangle we are in
	const uint32_t i1 = (xi[0] > yi[0]), j1 = 1u - i1;

	// Vector from second simplex point
	xi[1] = xi[0] - i1 + OYTN__G2;
	yi[1] = yi[0] - j1 + OYTN__G2;

	// Vector from third simplex point
	xi[2] = xi[0] - 1.0f + OYTN__2xG2;
	yi[2] = yi[0] - 1.0f + OYTN__2xG2;

	// Gradients
	oytn__getGradientFast2D(oytn__hashFast2D(seed, (uint32_t)i0,      (uint32_t)j0     ), &g[0][0], &g[0][1]);
	oytn__getGradientFast2D(oytn__hashFast2D(seed, (uint32_t)i0 + i1, (uint32_t)j0 + j1), &g[1][0], &g[1][1]);
	oytn__getGradientFast2D(oytn__hashFast2D(seed, (uint32_t)i0 + 1u, (uint32_t)j0 + 1u), &g[2][0], &g[2][1]);
}

float oyt_simplexFast2D(
	uint32_t seed,
	float x,
	float y
) {
	// Vectors from sample point to simplex vertices and gradients at the vertices
	float xi[3], yi[3];
	float g[3][2];
	oytn__simplexVertexVectorsAndGradientsFast2D(seed, x, y, xi, yi, g);

	// Calculate Contributions
	float out = 0.0f;

	// Calculate contributions by each simplex vertex
	for (int i = 0; i < 3; i++) {
		const float d = 0.5f - fmaf(xi[i], xi[i], yi[i]*yi[i]);

		if (d > 0.0f) {
			const float dSqr = d * d;
			const float dot = fmaf(g[i][0], xi[i], g[i][1]*yi[i]);

			out = fmaf(dot, dSqr*dSqr, out);
		}
	}

	return OYTN__SIMPLEX_2D_K * out;
}

float oyt_simplexFast2D_grad(
	uint32_t seed,
	float x,
	float y,
	float *pGradientX,
	float *pGradientY
) {
	// Vectors from sample point to simplex vertices and gradients at the vertices
	float xi[3], yi[3];
	float g[3][2];
	oytn__simplexVertexVectorsAndGradientsFast2D(seed, x, y, xi, yi, g);

	// Calculate Contributions
	float out = 0.0f, gx = 0.0f, gy = 0.0f;

	// Calculate contributions by each simplex vertex
	for (int i = 0; i < 3; i++) {
		const float d = 0.5f - fmaf(xi[i], xi[i], yi[i]*yi[i]);

		if (d > 0.0f) {
			const float dSqr = d * d;
			const float dot = fmaf(g[i][0], xi[i], g[i][1]*yi[i]);

			out = fmaf(dot, dSqr*dSqr, out);

			const float dCub = dSqr * d;
			gx = fmaf(
				dCub,
				fmaf(d, g[i][0], -8.0f * xi[i] * dot),
				gx
			);
			gy = fmaf(
				dCub,
				fmaf(d, g[i][1], -8.0f * yi[i] * dot),
				gy
			);
		}
	}

	*pGradientX =  gx * OYTN__SIMPLEX_2D_K;
	*pGradientY =  gy * OYTN__SIMPLEX_2D_K;
	return out * OYTN__SIMPLEX_2D_K;
}

float oyt_simplexFast2D_grad_laplacian(
	uint32_t seed,
	float x,
	float y,
	float *pGradientX,
	float *pGradientY,
	float *pLaplacian
) {
	// Vectors from sample point to simplex vertices and gradients at the vertices
	float xi[3], yi[3];
	float g[3][2];
	oytn__simplexVertexVectorsAndGradientsFast2D(seed, x, y, xi, yi, g);

	// Calculate Contributions
	float out = 0.0f, gx = 0.0f, gy = 0.0f, laplacian = 0.0f;

	// Calculate contributions by each simplex vertex
	for (int i = 0; i < 3; i++) {
		const float rSqr = fmaf(xi[i], xi[i], yi[i]*yi[i]);
		const float d = 0.5f - rSqr;

		if (d > 0.0f) {
			const float dSqr = d * d;
			const float dot = fmaf(g[i][0], xi[i], g[i][1]*yi[i]);

			out = fmaf(dot, dSqr*dSqr, out);

			const float dCub = dSqr * d;
			gx = fmaf(
				dCub,
				fmaf(d, g[i][0], -8.0f * xi[i] * dot),
				gx
			);
			gy = fmaf(
				dCub,
				fmaf(d, g[i][1], -8.0f * yi[i] * dot),
				gy
			);

			laplacian = fmaf(
				16.0f * dSqr * dot,
				fmaf(5.0f, rSqr, -1.0f),
				laplacian
			);
		}
	}

	*pGradientX = gx * OYTN__SIMPLEX_2D_K;
	*pGradientY = gy * OYTN__SIMPLEX_2D_K;
	*pLaplacian = laplacian * OYTN__SIMPLEX_2D_K;
	return out * OYTN__SIMPLEX_2D_K;
}


/*-----------------------------------------------Vector Implementation-----------------------------------------------*/

/**
 * @brief [SIMD Vectorised] Hashes a seed and a 2d coordinate (all uint32_t)
 */
static inline simde__m256i oytn__hashFast2D_SIMD(uint32_t seed, simde__m256i x, simde__m256i y) {
	x = simde_mm256_mullo_epi32(x, simde_mm256_set1_epi32(OYTN__HASH_FAST_2D_X_MULTI));
	y = simde_mm256_mullo_epi32(y, simde_mm256_set1_epi32(OYTN__HASH_FAST_2D_Y_MULTI));

	simde__m256i h = simde_mm256_xor_si256(simde_mm256_xor_si256(simde_mm256_set1_epi32(seed), x), y);
	h = simde_mm256_mullo_epi32(h, simde_mm256_set1_epi32(OYTN__HASH_FAST_2D_MULTI));
	h = simde_mm256_xor_si256(h, simde_mm256_srli_epi32(h, 16));
	return h;
}

/**
 * @brief [SIMD Vectorised] Chooses a 2D unit vector given a hash value
 */
static inline void oytn__getGradientFast2D_SIMD(simde__m256i hash, simde__m256 *gx, simde__m256 *gy) {
#define OYTN__X(x, y) x
	const simde__m256 LUTx = simde_mm256_setr_ps( OYTN__GRADIENTS_FAST_2D_X_MACRO );
#undef OYTN__X

#define OYTN__X(x, y) y
	const simde__m256 LUTy = simde_mm256_setr_ps( OYTN__GRADIENTS_FAST_2D_X_MACRO );
#undef OYTN__X

	const simde__m256i idx = simde_mm256_and_si256(hash, simde_mm256_set1_epi32(7));

	*gx = simde_mm256_permutevar8x32_ps(LUTx, idx);
	*gy = simde_mm256_permutevar8x32_ps(LUTy, idx);
}

/**
 * @brief [SIMD Vectorised] Calculates the vectors from the sample point to the simplex vertices and chooses gradients
 */
inline static void oytn__simplexVertexVectorsAndGradientsFast2D_SIMD(
	uint32_t seed,
	simde__m256 x, simde__m256 y,
	simde__m256 xi[3], simde__m256 yi[3],
	simde__m256 gxi[3], simde__m256 gyi[3]
) {
	const simde__m256 f2 = simde_mm256_set1_ps(OYTN__F2);
	const simde__m256 g2 = simde_mm256_set1_ps(OYTN__G2);
	const simde__m256 twoG2 = simde_mm256_set1_ps(OYTN__2xG2);
	const simde__m256 one = simde_mm256_set1_ps(1.0f);
	const simde__m256i oneI = simde_mm256_set1_epi32(1);

	// Skew into simplex space
	const simde__m256 skew = simde_mm256_mul_ps(f2, simde_mm256_add_ps(x, y));

	const simde__m256 i0f = simde_mm256_floor_ps(simde_mm256_add_ps(x, skew));
	const simde__m256 j0f = simde_mm256_floor_ps(simde_mm256_add_ps(y, skew));

	// Unskew back into world space
	const simde__m256 unskew = simde_mm256_mul_ps(g2, simde_mm256_add_ps(i0f, j0f));

	// Offset from sample point to first simplex corner
	xi[0] = simde_mm256_sub_ps(x, simde_mm256_sub_ps(i0f, unskew));
	yi[0] = simde_mm256_sub_ps(y, simde_mm256_sub_ps(j0f, unskew));

	const simde__m256i i0 = simde_mm256_cvttps_epi32(i0f);
	const simde__m256i j0 = simde_mm256_cvttps_epi32(j0f);

	oytn__getGradientFast2D_SIMD(
		oytn__hashFast2D_SIMD(seed, i0, j0),
		&gxi[0], &gyi[0]
	);

	// Second simplex corner
	const simde__m256 maskXGreaterThanY = simde_mm256_cmp_ps(xi[0], yi[0], SIMDE_CMP_GT_OQ);
	const simde__m256 i1f = simde_mm256_and_ps(maskXGreaterThanY, one);
	const simde__m256 j1f = simde_mm256_sub_ps(one, i1f);

	xi[1] = simde_mm256_add_ps(simde_mm256_sub_ps(xi[0], i1f), g2);
	yi[1] = simde_mm256_add_ps(simde_mm256_sub_ps(yi[0], j1f), g2);

	const simde__m256i i1 = simde_mm256_cvttps_epi32(i1f);
	const simde__m256i j1 = simde_mm256_cvttps_epi32(j1f);

	oytn__getGradientFast2D_SIMD(
		oytn__hashFast2D_SIMD(seed, simde_mm256_add_epi32(i0, i1), simde_mm256_add_epi32(j0, j1)),
		&gxi[1], &gyi[1]
	);

	// Third simplex corner
	xi[2] = simde_mm256_add_ps(simde_mm256_sub_ps(xi[0], one), twoG2);
	yi[2] = simde_mm256_add_ps(simde_mm256_sub_ps(yi[0], one), twoG2);

	oytn__getGradientFast2D_SIMD(
		oytn__hashFast2D_SIMD(seed, simde_mm256_add_epi32(i0, oneI), simde_mm256_add_epi32(j0, oneI)),
		&gxi[2], &gyi[2]
	);
}

void oyt_simplexFast2D_SIMD(
	uint32_t seed,
	size_t pointCount,
	const float pSamplePointsX[],
	const float pSamplePointsY[],
	float pValues[]
) {
	size_t idx = 0;
	for (; idx + 8 <= pointCount; idx += 8) {
		simde__m256 xi[3], yi[3], gxi[3], gyi[3];
		oytn__simplexVertexVectorsAndGradientsFast2D_SIMD(
			seed,
			simde_mm256_loadu_ps(pSamplePointsX + idx), simde_mm256_loadu_ps(pSamplePointsY + idx),
			xi, yi,
			gxi, gyi
		);

		simde__m256 out = simde_mm256_setzero_ps();

		for (int i = 0; i < 3; i++) {
			const simde__m256 d = simde_mm256_max_ps(simde_mm256_sub_ps(
				simde_mm256_set1_ps(0.5f),
				simde_mm256_fmadd_ps(xi[i], xi[i], simde_mm256_mul_ps(yi[i], yi[i]))
			), simde_mm256_setzero_ps());
			const simde__m256 dSqr = simde_mm256_mul_ps(d, d);

			const simde__m256 dot = simde_mm256_fmadd_ps(gxi[i], xi[i], simde_mm256_mul_ps(gyi[i], yi[i]));
			out = simde_mm256_fmadd_ps(dot, simde_mm256_mul_ps(dSqr, dSqr), out);
		}

		out = simde_mm256_mul_ps(out, OYTN__SIMPLEX_2D_K_SIMD);
		simde_mm256_storeu_ps(pValues + idx, out);
	}

	for (; idx < pointCount; idx++) {
		pValues[idx] = oyt_simplexFast2D(seed, pSamplePointsX[idx], pSamplePointsY[idx]);
	}
}

void oyt_simplexFast2D_SIMD_grad(
	uint32_t seed,
	size_t pointCount,
	const float pSamplePointsX[],
	const float pSamplePointsY[],
	float pValues[],
	float pGradientsX[],
	float pGradientsY[]
) {
	size_t idx = 0;
	for (; idx + 8 <= pointCount; idx += 8) {
		simde__m256 xi[3], yi[3], gxi[3], gyi[3];
		oytn__simplexVertexVectorsAndGradientsFast2D_SIMD(
			seed,
			simde_mm256_loadu_ps(pSamplePointsX + idx), simde_mm256_loadu_ps(pSamplePointsY + idx),
			xi, yi,
			gxi, gyi
		);

		simde__m256 out = simde_mm256_setzero_ps();
		simde__m256 gx = simde_mm256_setzero_ps();
		simde__m256 gy = simde_mm256_setzero_ps();

		for (int i = 0; i < 3; i++) {
			const simde__m256 d = simde_mm256_max_ps(simde_mm256_sub_ps(
				simde_mm256_set1_ps(0.5f),
				simde_mm256_fmadd_ps(xi[i], xi[i], simde_mm256_mul_ps(yi[i], yi[i]))
			), simde_mm256_setzero_ps());
			const simde__m256 dSqr = simde_mm256_mul_ps(d, d);

			const simde__m256 dot = simde_mm256_fmadd_ps(gxi[i], xi[i], simde_mm256_mul_ps(gyi[i], yi[i]));
			out = simde_mm256_fmadd_ps(dot, simde_mm256_mul_ps(dSqr, dSqr), out);

			const simde__m256 dCub = simde_mm256_mul_ps(d, dSqr);
			const simde__m256 negative8xDot = simde_mm256_mul_ps(simde_mm256_set1_ps(-8.0f), dot);
			gx = simde_mm256_fmadd_ps(
				dCub,
				simde_mm256_fmadd_ps(d, gxi[i], simde_mm256_mul_ps(xi[i], negative8xDot)),
				gx
			);
			gy = simde_mm256_fmadd_ps(
				dCub,
				simde_mm256_fmadd_ps(d, gyi[i], simde_mm256_mul_ps(yi[i], negative8xDot)),
				gy
			);
		}

		gx = simde_mm256_mul_ps(gx, OYTN__SIMPLEX_2D_K_SIMD);
		simde_mm256_storeu_ps(pGradientsX + idx, gx);

		gy = simde_mm256_mul_ps(gy, OYTN__SIMPLEX_2D_K_SIMD);
		simde_mm256_storeu_ps(pGradientsY + idx, gy);

		out = simde_mm256_mul_ps(out, OYTN__SIMPLEX_2D_K_SIMD);
		simde_mm256_storeu_ps(pValues + idx, out);
	}

	for (; idx < pointCount; idx++) {
		pValues[idx] = oyt_simplexFast2D_grad(seed, pSamplePointsX[idx], pSamplePointsY[idx], &pGradientsX[idx], &pGradientsY[idx]);
	}
}

void oyt_simplexFast2D_SIMD_grad_laplacian(
	uint32_t seed,
	size_t pointCount,
	const float pSamplePointsX[],
	const float pSamplePointsY[],
	float pValues[],
	float pGradientsX[],
	float pGradientsY[],
	float pLaplacians[]
) {
	size_t idx = 0;
	for (; idx + 8 <= pointCount; idx += 8) {
		simde__m256 xi[3], yi[3], gxi[3], gyi[3];
		oytn__simplexVertexVectorsAndGradientsFast2D_SIMD(
			seed,
			simde_mm256_loadu_ps(pSamplePointsX + idx), simde_mm256_loadu_ps(pSamplePointsY + idx),
			xi, yi,
			gxi, gyi
		);

		simde__m256 out = simde_mm256_setzero_ps();
		simde__m256 gx = simde_mm256_setzero_ps();
		simde__m256 gy = simde_mm256_setzero_ps();
		simde__m256 laplacian = simde_mm256_setzero_ps();

		for (int i = 0; i < 3; i++) {
			const simde__m256 rSqr = simde_mm256_fmadd_ps(xi[i], xi[i], simde_mm256_mul_ps(yi[i], yi[i]));
			const simde__m256 d = simde_mm256_max_ps(simde_mm256_sub_ps( simde_mm256_set1_ps(0.5f), rSqr ), simde_mm256_setzero_ps());
			const simde__m256 dSqr = simde_mm256_mul_ps(d, d);

			const simde__m256 dot = simde_mm256_fmadd_ps(gxi[i], xi[i], simde_mm256_mul_ps(gyi[i], yi[i]));
			out = simde_mm256_fmadd_ps(dot, simde_mm256_mul_ps(dSqr, dSqr), out);

			const simde__m256 dCub = simde_mm256_mul_ps(d, dSqr);
			const simde__m256 negative8xDot = simde_mm256_mul_ps(simde_mm256_set1_ps(-8.0f), dot);
			gx = simde_mm256_fmadd_ps(
				dCub,
				simde_mm256_fmadd_ps(d, gxi[i], simde_mm256_mul_ps(xi[i], negative8xDot)),
				gx
			);
			gy = simde_mm256_fmadd_ps(
				dCub,
				simde_mm256_fmadd_ps(d, gyi[i], simde_mm256_mul_ps(yi[i], negative8xDot)),
				gy
			);

			laplacian = simde_mm256_fmadd_ps(
				simde_mm256_mul_ps(simde_mm256_mul_ps(simde_mm256_set1_ps(16.0f), dSqr), dot),
				simde_mm256_fmadd_ps(simde_mm256_set1_ps(5.0f), rSqr, simde_mm256_set1_ps(-1.0f)),
				laplacian
			);
		}

		gx = simde_mm256_mul_ps(gx, OYTN__SIMPLEX_2D_K_SIMD);
		simde_mm256_storeu_ps(pGradientsX + idx, gx);

		gy = simde_mm256_mul_ps(gy, OYTN__SIMPLEX_2D_K_SIMD);
		simde_mm256_storeu_ps(pGradientsY + idx, gy);

		laplacian = simde_mm256_mul_ps(laplacian, OYTN__SIMPLEX_2D_K_SIMD);
		simde_mm256_storeu_ps(pLaplacians + idx, laplacian);

		out = simde_mm256_mul_ps(out, OYTN__SIMPLEX_2D_K_SIMD);
		simde_mm256_storeu_ps(pValues + idx, out);
	}

	for (; idx < pointCount; idx++) {
		pValues[idx] = oyt_simplexFast2D_grad(seed, pSamplePointsX[idx], pSamplePointsY[idx], &pGradientsX[idx], &pGradientsY[idx]);
	}
}