// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_BITOPS_H_
#define _MVX_BITOPS_H_

/****************************************************************************
 * Includes
 ****************************************************************************/

#include <linux/bug.h>
#include <linux/kernel.h>

/****************************************************************************
 * Static functions
 ****************************************************************************/

/**
 * mvx_set_bit() - Set a bit in the bitmask.
 * @bit:		Bit to be set.
 * @addr:		Pointer to bitmask.
 *
 * Works similar to set_bit but uses no locks, is not atomic and protects
 * agains overflow.
 */
static inline void mvx_set_bit(unsigned int bit, uint64_t *addr)
{
	BUG_ON(bit >= (sizeof(*addr) * 8));
	*addr |= 1ull << bit;
}

/**
 * mvx_clear_bit() - Clear a bit in the bitmask.
 * @bit:		Bit to be cleared.
 * @addr:		Pointer to bitmask.
 *
 * Works similar to clear_bit but uses no locks, is not atomic and protects
 * agains overflow.
 */
static inline void mvx_clear_bit(unsigned int bit, uint64_t *addr)
{
	BUG_ON(bit >= (sizeof(*addr) * 8));
	*addr &= ~(1ull << bit);
}

/**
 * mvx_test_bit() - Test a bit in the bitmask.
 * @bit:		Bit to be tested.
 * @addr:		Pointer to bitmask.
 *
 * Works similar to test_bit but uses no locks, is not atomic and protects
 * agains overflow.
 */
static inline bool mvx_test_bit(unsigned int bit, uint64_t *addr)
{
	BUG_ON(bit >= (sizeof(*addr) * 8));
	return 0 != (*addr & (1ull << bit));
}

#endif /* _MVX_BITOPS_H_ */
