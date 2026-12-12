#ifndef RELOCATION_COMPAT_H
#define RELOCATION_COMPAT_H

#include <stdint.h>

typedef struct {
	uint32_t offset;
	uint32_t info;
} PspRelocation;

typedef int (*ApplyPspRelSection)(uint32_t *, uint32_t *, uint32_t *, int,
                                 const PspRelocation *, int);

static int ApplySingleSegmentGpRelocations(ApplyPspRelSection apply,
		uint32_t *bases, uint32_t *addresses, uint32_t *sizes, int segments,
		const PspRelocation *relocations, int count)
{
	int first = 0;
	int found = 0;

	if (segments != 1 || count <= 0)
		return apply(bases, addresses, sizes, segments, relocations, count);

	for (int i = 0; i < count; i++) {
		if ((relocations[i].info & 0xff) != 7)
			continue;
		if (relocations[i].info != 7 || sizes[0] < 4 ||
		    relocations[i].offset > sizes[0] - 4 ||
		    (i > 0 && (relocations[i - 1].info & 0xff) == 5))
			return apply(bases, addresses, sizes, segments, relocations, count);
		found = 1;
	}

	if (!found)
		return apply(bases, addresses, sizes, segments, relocations, count);

	/* In one segment, GP and its target move by the same amount. */
	for (int i = 0; i < count; i++) {
		if ((relocations[i].info & 0xff) != 7)
			continue;
		if (i > first) {
			int result = apply(bases, addresses, sizes, segments,
			                   relocations + first, i - first);
			if (result < 0)
				return result;
		}
		first = i + 1;
	}
	if (first < count)
		return apply(bases, addresses, sizes, segments,
		             relocations + first, count - first);
	return 0;
}

#endif
