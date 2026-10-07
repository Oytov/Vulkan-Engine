#ifndef oyt_Allocators_h
#define oyt_Allocators_h
#include <stddef.h>
#include <limits.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OYTA__BITS_IN_SIZE_T (sizeof(size_t) * CHAR_BIT)

struct oyt_AllocationFunctions {
	void *(*malloc)(size_t);
	void *(*realloc)(void *, size_t);
	void  (*free)(void *);
};

/**
 * @brief To set custom heap memory management functions
 *
 * OYT_ALLOCATORS_NO_STDLIB_H can be defined to not include <stdlib.h>
 */
void oyt_setAllocationFunctions(struct oyt_AllocationFunctions functions);


/*-----------------------------Bitmask Allocators----------------------------*/

/**
 * @brief Return value when any bitmask allocator's allocate function fails
 */
#define OYT_BITMASK_ALLOC_INVALID_ALLOC (~(size_t)0)

/**
 * @brief A two layer bitmask allocator.
 */
typedef struct {
	size_t bits;
	size_t bits2[OYTA__BITS_IN_SIZE_T];
} oyt_BitmaskAllocator;

/**
 * @brief Maximum allocations an oyt_BitmaskAllocator allows
 *
 * Should be 4096 on 64bit targets and 1024 on 32bit targets
 */
#define OYT_BITMASK_ALLOC_MAXIMUM_ALLOCATIONS (OYTA__BITS_IN_SIZE_T * OYTA__BITS_IN_SIZE_T)

/**
 * @brief Initialize an oyt_BitmaskAllocator
 *
 * @param[in]	pAlloc	A pointer to an oyt_BitmaskAllocator
 */
void oyt_BitmaskAllocator_init(oyt_BitmaskAllocator *pAlloc);

/**
 * @brief Allocate from an oyt_BitmaskAllocator
 *
 * @param[in]	pAlloc	A pointer to an oyt_BitmaskAllocator
 *
 * @return Allocation index, OYT_BITMASK_ALLOC_INVALID_ALLOC on failure
 */
size_t oyt_BitmaskAllocator_alloc(oyt_BitmaskAllocator *pAlloc);

/**
 * @brief Free an allocation from an oyt_BitmaskAllocator
 *
 * @param[in]	pAlloc	A pointer to an oyt_BitmaskAllocator
 * @param[in]	index	Allocation index
 */
void oyt_BitmaskAllocator_free(oyt_BitmaskAllocator *pAlloc, size_t index);


/*----------------------------Free List Allocators---------------------------*/

/**
 * @brief Forward type definition of an implicit free list allocator
 */
typedef struct oyt_FreeListAllocator oyt_FreeListAllocator;

/**
 * @brief Type returned when allocating from a oyt_FreeListAllocator
 */
typedef struct {
	size_t offset;
	unsigned int chunkIdx;
} oyt_FreeListAllocation;

#define OYTA__CHUNK_INDEX_WIDTH (sizeof(unsigned int) * CHAR_BIT - 1)
#define OYTA__INVALID_CHUNK_INDEX ( ~((unsigned int)1 << OYTA__CHUNK_INDEX_WIDTH) )

/**
 * @brief Failed allocation
 */
static const oyt_FreeListAllocation oyta__failedAllocation = {
	~(size_t)0,
	OYTA__INVALID_CHUNK_INDEX
};

/**
 * @brief Array type for exporting the implicit free list
 */
typedef struct {
	size_t offset, size;
	int occupied;
} oyt_FreeListChunk;

/**
 * @brief Macro to check if a free list allocation is valid
 */
#define OYT_IS_FREE_LIST_ALLOCATION_VALID(_allocation) ( (_allocation).chunkIdx != OYTA__INVALID_CHUNK_INDEX )

/**
 * @brief Allocation strategy type
 */
enum oyt_FreeListAllocationStrategy {
	OYT_FREE_LIST_ALLOCATION_STRATEGY_FIRST_FIT,
	OYT_FREE_LIST_ALLOCATION_STRATEGY_NEXT_FIT,
	OYT_FREE_LIST_ALLOCATION_STRATEGY_BEST_FIT,
	OYT_FREE_LIST_ALLOCATION_STRATEGY_WORST_FIT
};

/**
 * @brief Create a oyt_FreeListAllocator
 *
 * @param[in]	size				Size of the pool
 * @param[in]	allocationStrategy	Allocation strategy
 *
 * @return Pointer-handle for a oyt_FreeListAllocator
 */
oyt_FreeListAllocator *oyt_FreeListAllocator_create(
	size_t size,
	enum oyt_FreeListAllocationStrategy allocationStrategy
);

/**
 * @brief Destroys a oyt_FreeListAllocator
 *
 * @param[in]	allocator	oyt_FreeListAllocator handle
 */
void oyt_FreeListAllocator_destroy(oyt_FreeListAllocator *allocator);

/**
 * @brief Allocate from a oyt_FreeListAllocator
 *
 * @param[in]	allocator	oyt_FreeListAllocator handle
 * @param[in]	size		Size of allocation
 * @param[in]	alignment	Required alignment
 *
 * @return Allocation information
 *
 * @note .chunkIdx is to be ignored by the user, it is used by the oyt_FreeListAllocator_free(..).	
 */
oyt_FreeListAllocation oyt_FreeListAllocator_alloc(
	oyt_FreeListAllocator *allocator,
	size_t size,
	size_t alignment
);

/**
 * @brief Free an allocation
 *
 * @param[in]	allocator	oyt_FreeListAllocator handle
 * @param[in]	allocation	Allocation struct
 *
 * @note The function checks .offset for validity and then only uses .chunkIdx.
 */
void oyt_FreeListAllocator_free(
	oyt_FreeListAllocator *allocator,
	oyt_FreeListAllocation allocation
);

/**
 * @brief Export the chunks / the free list
 *
 * Works in two modes:
 *  1. Get number of chunks: pChunks is NULL. Chunk count is stored to pChunkCount.
 *  2. Export the chunks: pChunks is a valid pointer. *pChunkCount is used as the maximum length.
 *
 * @param[in]		allocator		oyt_FreeListAllocator handle
 * @param[in, out]	pChunkCount		Pointer to the number of chunks
 * @param[in]		pChunks			[Optional] Pointer to memory for the chunks
 *
 * @return Nonzero if successful
 */
int oyt_FreeListAllocator_exportChunks(
	oyt_FreeListAllocator *allocator,
	size_t *pChunkCount,
	oyt_FreeListChunk *pChunks
);

#ifdef __cplusplus
}
#endif

#endif /* oyt_Allocators_h */


#ifdef OYT_ALLOCATORS_IMPLEMENTATION

#ifndef OYT_ALLOCATORS_NO_STDLIB_H
	#include <stdlib.h>
#endif

static struct oyt_AllocationFunctions oyta__allocationFunctions =
#ifndef OYT_ALLOCATORS_NO_STDLIB_H
	{malloc, realloc, free};
#else
	{NULL, NULL, NULL};
#endif

void oyt_setAllocationFunctions(struct oyt_AllocationFunctions functions) {
	oyta__allocationFunctions = functions;
}

#if  __STDC_VERSION__ >= 199901L || defined(__cplusplus)
	#define OYTA__INLINE inline
#else
	#define OYTA__INLINE
#endif

#if defined(__has_builtin)
	#define OYTA__HAS_BUILTIN(x) __has_builtin(x)
#else
	#define OYTA__HAS_BUILTIN(x) 0
#endif


/*-----------------------------Bitmask Allocators----------------------------*/

#if __cplusplus >= 202002L
	#include <bit>
#elif __STDC_VERSION__ >= 202311L && defined(__has_include)
	#if __has_include(<stdbit.h>)
		#include <stdbit.h>
	#endif
#elif _MSC_VER >= 1400
	#include <intrin.h>
#endif

OYTA__INLINE static size_t oyta__clz(size_t x) {
#if __cpp_lib_bitops >= 201907L

	/* C++20 */
	return (size_t)std::countl_zero(x);

#elif defined(__STDC_VERSION_STDBIT_H__)

	/* C23 */
	return (size_t)stdc_leading_zeros(x);

#elif OYTA__HAS_BUILTIN(__builtin_clzg)

	/* Newer gnuc compilers */
	return (size_t)__builtin_clzg(x, (int)OYTA__BITS_IN_SIZE_T);

#elif __GNUC__ >= 4 || defined (__GNUC__) && \
	OYTA__HAS_BUILTIN(__builtin_clz) && \
	OYTA__HAS_BUILTIN(__builtin_clzl) && \
	OYTA__HAS_BUILTIN(__builtin_clzll) && \
	defined(__SIZEOF_SIZE_T__) && __SIZEOF_SIZE_T__ <= __SIZEOF_LONG_LONG__

	/* Older gnuc compilers */
	if (x == 0) return OYTA__BITS_IN_SIZE_T;

	#if __SIZEOF_SIZE_T__ <= __SIZEOF_INT__
		return (size_t)__builtin_clz((unsigned int)x)
			- (__SIZEOF_INT__ * CHAR_BIT - OYTA__BITS_IN_SIZE_T);
	#elif __SIZEOF_SIZE_T__ == __SIZEOF_LONG__
		return (size_t)__builtin_clzl((unsigned long)x);
	#elif __SIZEOF_SIZE_T__ == __SIZEOF_LONG_LONG__
		return (size_t)__builtin_clzll(__extension__(unsigned long long)x);
	#endif

#elif _MSC_VER >= 1400 && (defined(_M_X64) || defined(_M_ARM64))

	/* 64 bit MSVC */
	unsigned long index;
	if (_BitScanReverse64(&index, (unsigned __int64)x))
		return (size_t)(OYTA__BITS_IN_SIZE_T - 1 - index);

	return OYTA__BITS_IN_SIZE_T;

#elif _MSC_VER >= 1400 && (defined(_M_IX86) || defined(_M_ARM))

	/* 32 bit MSVC */
	unsigned long index;
	if (_BitScanReverse(&index, (unsigned long)x))
		return (size_t)(OYTA__BITS_IN_SIZE_T - 1 - index);

	return OYTA__BITS_IN_SIZE_T;

#else

	#warning "The portable fallback is being used. " \
		"You can ignore or remove this warning. " \
		"Or write a better implementation for your compiler."

	/* Portable fallback */
	size_t mask = ((size_t)1) << (OYTA__BITS_IN_SIZE_T - 1);

	size_t count = 0;
	for (; count < OYTA__BITS_IN_SIZE_T; count++) {
		if (mask & x) break;
		mask >>= 1;
	}

	return count;

#endif
}

OYTA__INLINE static size_t oyta__mask(size_t index) {
	return ((size_t)1) << (OYTA__BITS_IN_SIZE_T - 1 - index);
}


void oyt_BitmaskAllocator_init(oyt_BitmaskAllocator *pAlloc) {
	size_t i;

	pAlloc->bits = ~(size_t)0;
	for (i = 0; i < OYTA__BITS_IN_SIZE_T; i++) {
		pAlloc->bits2[i] = ~(size_t)0;
	}
}

size_t oyt_BitmaskAllocator_alloc(oyt_BitmaskAllocator *pAlloc) {
	const size_t idx = oyta__clz(pAlloc->bits);
	size_t idx2, mask, mask2;

	if (idx == OYTA__BITS_IN_SIZE_T)
		return OYT_BITMASK_ALLOC_INVALID_ALLOC;

	idx2 = oyta__clz(pAlloc->bits2[idx]);

	mask2 = ~oyta__mask(idx2);
	pAlloc->bits2[idx] &= mask2;

	if (pAlloc->bits2[idx] == 0) {
		mask = ~oyta__mask(idx);
		pAlloc->bits &= mask;
	}

	return idx * OYTA__BITS_IN_SIZE_T + idx2;
}

void oyt_BitmaskAllocator_free(oyt_BitmaskAllocator *pAlloc, size_t index) {
	const size_t bits2Idx = index / OYTA__BITS_IN_SIZE_T;
	const size_t mask = oyta__mask(bits2Idx);
	const size_t mask2 = oyta__mask(index % OYTA__BITS_IN_SIZE_T);
	pAlloc->bits |= mask;
	pAlloc->bits2[bits2Idx] |= mask2;
}


/*----------------------------Free List Allocators---------------------------*/

#define OYTA__FREE_LIST_INITIAL_AVAILABLE_CHUNKS 32

/**
 * @brief Chunk/block metadata of the free list
 */
struct oyta__Chunk {
	size_t offset, size;
	unsigned int occupied: 1;
	unsigned int prevIdx : OYTA__CHUNK_INDEX_WIDTH;
	unsigned int nextIdx : OYTA__CHUNK_INDEX_WIDTH;
};

struct oyt_FreeListAllocator {
	oyt_BitmaskAllocator chunkAllocator;
	size_t chunksAvailable;
	struct oyta__Chunk *pChunks;

	enum oyt_FreeListAllocationStrategy allocationStrategy;
	unsigned int rover;
};

oyt_FreeListAllocator *oyt_FreeListAllocator_create(
	size_t size,
	enum oyt_FreeListAllocationStrategy allocationStrategy
) {
	oyt_FreeListAllocator *out = (oyt_FreeListAllocator*)oyta__allocationFunctions.malloc(
		sizeof(struct oyt_FreeListAllocator)
	);
	if (out == NULL) return NULL;

	out->pChunks = (struct oyta__Chunk*)oyta__allocationFunctions.malloc(
		sizeof(struct oyta__Chunk) * OYTA__FREE_LIST_INITIAL_AVAILABLE_CHUNKS
	);
	if (out->pChunks == NULL) {
		oyta__allocationFunctions.free(out);
		return NULL;
	}

	oyt_BitmaskAllocator_init(&out->chunkAllocator);
	out->chunksAvailable = OYTA__FREE_LIST_INITIAL_AVAILABLE_CHUNKS;

	oyt_BitmaskAllocator_alloc(&out->chunkAllocator);
	out->pChunks[0].occupied = 0;
	out->pChunks[0].prevIdx = OYTA__INVALID_CHUNK_INDEX;
	out->pChunks[0].nextIdx = OYTA__INVALID_CHUNK_INDEX;
	out->pChunks[0].offset = 0;
	out->pChunks[0].size   = size;

	out->allocationStrategy = allocationStrategy;
	out->rover = 0;

	return out;
}

void oyt_FreeListAllocator_destroy(oyt_FreeListAllocator *allocator) {
	if (allocator == NULL)
		return;

	oyta__allocationFunctions.free(allocator->pChunks);
	oyta__allocationFunctions.free(allocator);
}

#define OYTA__ALLOC_UPDATE_ROVER() do { \
	if (allocator->allocationStrategy == OYT_FREE_LIST_ALLOCATION_STRATEGY_NEXT_FIT) \
		allocator->rover = (pAllocFromChunk->nextIdx == OYTA__INVALID_CHUNK_INDEX) ? 0 : pAllocFromChunk->nextIdx; \
	} while(0)

/* Todo: padding bytes are being wasted */
oyt_FreeListAllocation oyt_FreeListAllocator_alloc(
	oyt_FreeListAllocator *allocator,
	size_t size,
	size_t alignment
) {
	unsigned int allocFromChunkIdx = OYTA__INVALID_CHUNK_INDEX;
	size_t paddingSize, requiredSize;

	alignment = (alignment == 0) ? 1 : alignment;

	{ /* Find a chunk to allocate from */
	unsigned int iterChunkIdx, searchStartIndex = allocator->rover, searchEndIndex = OYTA__INVALID_CHUNK_INDEX;
	size_t allocationStrategyParameter = 0;

	if (allocator->allocationStrategy == OYT_FREE_LIST_ALLOCATION_STRATEGY_BEST_FIT) 
		allocationStrategyParameter = ~allocationStrategyParameter;

	FreeListSearchStart:
	for (
		iterChunkIdx = searchStartIndex;
		iterChunkIdx != searchEndIndex;
		iterChunkIdx = allocator->pChunks[iterChunkIdx].nextIdx
	) {
		struct oyta__Chunk *pIterChunk = &allocator->pChunks[iterChunkIdx];
		paddingSize = ( alignment - (pIterChunk->offset % alignment) ) % alignment;
		requiredSize = paddingSize + size;

		if (pIterChunk->occupied || pIterChunk->size < requiredSize)
			continue;

		switch (allocator->allocationStrategy) {
		case OYT_FREE_LIST_ALLOCATION_STRATEGY_FIRST_FIT:
		case OYT_FREE_LIST_ALLOCATION_STRATEGY_NEXT_FIT:
			allocFromChunkIdx = iterChunkIdx;
			goto FreeListSearchEndOfLoop;

		case OYT_FREE_LIST_ALLOCATION_STRATEGY_BEST_FIT:
			if (pIterChunk->size - requiredSize >= allocationStrategyParameter)
				break;

			allocationStrategyParameter = pIterChunk->size - requiredSize;
			allocFromChunkIdx = iterChunkIdx;

			if (allocationStrategyParameter == 0)
				goto FreeListSearchEndOfLoop;

			break;

		case OYT_FREE_LIST_ALLOCATION_STRATEGY_WORST_FIT:
			if (pIterChunk->size - requiredSize < allocationStrategyParameter)
				break;

			allocationStrategyParameter = pIterChunk->size - requiredSize;
			allocFromChunkIdx = iterChunkIdx;
			break;
		}
	}
	FreeListSearchEndOfLoop:

	if (allocFromChunkIdx == OYTA__INVALID_CHUNK_INDEX) {
		if (
			allocator->allocationStrategy == OYT_FREE_LIST_ALLOCATION_STRATEGY_NEXT_FIT &&
			searchStartIndex != 0
		) {
			searchStartIndex = 0;
			searchEndIndex = allocator->rover;
			goto FreeListSearchStart;
		}

		return oyta__failedAllocation;
	}

	if (
		allocator->allocationStrategy == OYT_FREE_LIST_ALLOCATION_STRATEGY_BEST_FIT ||
		allocator->allocationStrategy == OYT_FREE_LIST_ALLOCATION_STRATEGY_WORST_FIT
	) {
		struct oyta__Chunk *pChunk = &allocator->pChunks[allocFromChunkIdx];
		paddingSize = ( alignment - (pChunk->offset % alignment) ) % alignment;
		requiredSize = paddingSize + size;
	}
	}

	{/* Allocate */
	struct oyta__Chunk *pAllocFromChunk = &allocator->pChunks[allocFromChunkIdx], *pNewChunk;
	size_t newChunkIdx;
	oyt_FreeListAllocation out;

	/* Chunk of exact size found */
	if (pAllocFromChunk->size == requiredSize) {
		pAllocFromChunk->occupied = 1;

		OYTA__ALLOC_UPDATE_ROVER();

		out.offset = pAllocFromChunk->offset + paddingSize;
		out.chunkIdx = allocFromChunkIdx;
		return out;
	}

	/* Chunk is of a greater size than required */
	newChunkIdx = oyt_BitmaskAllocator_alloc(&allocator->chunkAllocator);
	if (newChunkIdx == OYT_BITMASK_ALLOC_INVALID_ALLOC)
		return oyta__failedAllocation;

	/* Allocate more list nodes (if needed) */
	if (newChunkIdx >= allocator->chunksAvailable) {
		const size_t newChunksAvailable = allocator->chunksAvailable * 2;

		struct oyta__Chunk *newPChunks = (struct oyta__Chunk*)oyta__allocationFunctions.realloc(
			allocator->pChunks,
			sizeof(struct oyta__Chunk) * newChunksAvailable
		);
		if (newPChunks == NULL) {
			oyt_BitmaskAllocator_free(&allocator->chunkAllocator, newChunkIdx);
			return oyta__failedAllocation;
		}

		allocator->pChunks = newPChunks;
		allocator->chunksAvailable = newChunksAvailable;

		pAllocFromChunk = &allocator->pChunks[allocFromChunkIdx];
	}

	/* Populate the new chunk (to the right) */
	pNewChunk = &allocator->pChunks[newChunkIdx];
	pNewChunk->occupied = 0;
	pNewChunk->nextIdx = pAllocFromChunk->nextIdx;
	pNewChunk->prevIdx = allocFromChunkIdx;
	pNewChunk->offset = pAllocFromChunk->offset + requiredSize;
	pNewChunk->size   = pAllocFromChunk->size - requiredSize;

	/* Update the allocated-from chunk (on the left) */
	pAllocFromChunk->occupied = 1;
	pAllocFromChunk->nextIdx = newChunkIdx;
	pAllocFromChunk->size   = requiredSize;

	if (pNewChunk->nextIdx != OYTA__INVALID_CHUNK_INDEX)
		allocator->pChunks[pNewChunk->nextIdx].prevIdx = newChunkIdx;

	OYTA__ALLOC_UPDATE_ROVER();

	out.offset = pAllocFromChunk->offset + paddingSize;
	out.chunkIdx = allocFromChunkIdx;
	return out;
	}
}

OYTA__INLINE static void oyta__tryCoalesceWithNext(oyt_FreeListAllocator *allocator, unsigned int leftChunkIdx) {
	struct oyta__Chunk *pChunkL = &allocator->pChunks[leftChunkIdx], *pChunkR;
	const unsigned int rightChunkIdx = pChunkL->nextIdx;

	if (pChunkL->nextIdx == OYTA__INVALID_CHUNK_INDEX)
		return;

	pChunkR = &allocator->pChunks[rightChunkIdx];

	if (
		pChunkL->occupied || pChunkR->occupied ||
		pChunkL->offset + pChunkL->size != pChunkR->offset
	) return;

	/* Modify the left chunk */
	pChunkL->nextIdx = pChunkR->nextIdx;
	pChunkL->size += pChunkR->size;

	/* Modify the right chunk's next chunk */
	if (pChunkR->nextIdx != OYTA__INVALID_CHUNK_INDEX) 
		allocator->pChunks[pChunkR->nextIdx].prevIdx = leftChunkIdx;

	oyt_BitmaskAllocator_free(&allocator->chunkAllocator, rightChunkIdx);

	/* Fix rover */
	if (
		allocator->allocationStrategy == OYT_FREE_LIST_ALLOCATION_STRATEGY_NEXT_FIT &&
		allocator->rover == rightChunkIdx
	) allocator->rover = leftChunkIdx;
}

void oyt_FreeListAllocator_free(
	oyt_FreeListAllocator *allocator,
	oyt_FreeListAllocation allocation
) {
	struct oyta__Chunk *pChunk;

	if (
		!OYT_IS_FREE_LIST_ALLOCATION_VALID(allocation) ||
		allocation.chunkIdx >= allocator->chunksAvailable ||
		!allocator->pChunks[allocation.chunkIdx].occupied
	) return;

	pChunk = &allocator->pChunks[allocation.chunkIdx];
	pChunk->occupied = 0;

	oyta__tryCoalesceWithNext(allocator, allocation.chunkIdx);
	if (pChunk->prevIdx != OYTA__INVALID_CHUNK_INDEX)
		oyta__tryCoalesceWithNext(allocator, pChunk->prevIdx);
}

int oyt_FreeListAllocator_exportChunks(
	oyt_FreeListAllocator *allocator,
	size_t *pChunkCount,
	oyt_FreeListChunk *pChunks
) {
	if (pChunkCount == NULL) return 0;

	/* Get count */
	if (pChunks == NULL) {
		size_t chunkCount;
		unsigned int iterChunkIdx;

		for (
			iterChunkIdx = 0, chunkCount = 0;
			iterChunkIdx != OYTA__INVALID_CHUNK_INDEX;
			iterChunkIdx = allocator->pChunks[iterChunkIdx].nextIdx, chunkCount++
		);

		*pChunkCount = chunkCount;
	}

	/* Export */
	else {
		size_t chunkCount;
		unsigned int iterChunkIdx;

		for (
			iterChunkIdx = 0, chunkCount = 0;
			iterChunkIdx != OYTA__INVALID_CHUNK_INDEX && chunkCount < *pChunkCount;
			iterChunkIdx = allocator->pChunks[iterChunkIdx].nextIdx, chunkCount++
		) {
			pChunks[chunkCount].occupied = allocator->pChunks[iterChunkIdx].occupied;
			pChunks[chunkCount].offset = allocator->pChunks[iterChunkIdx].offset;
			pChunks[chunkCount].size   = allocator->pChunks[iterChunkIdx].size;
		}

		*pChunkCount = chunkCount;
	}

	return 1;
}

#endif