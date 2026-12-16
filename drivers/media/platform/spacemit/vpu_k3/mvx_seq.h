// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_SEQ_H_
#define _MVX_SEQ_H_

/****************************************************************************
 * Defines
 ****************************************************************************/

#define mvx_seq_printf(s, tag, ind, fmt, ...)                                                                          \
	seq_printf(s, "%-*s%-*s: " fmt, (3 * (ind)), "", 30 - (3 * (ind)), tag, ##__VA_ARGS__)

/****************************************************************************
 * Types
 ****************************************************************************/

/**
 * struct mvx_seq_hash_it - Iterator over hash table.
 */
struct mvx_seq_hash_it {
	struct hlist_node *node;
	size_t i;
	struct device *dev;
};

/**
 * mvx_seq_hash_start() - Initialize iterator.
 * @dev:	Pointer to device.
 * @head:	Pointer to a head of a hash table.
 * @size:	Size of a hash table.
 * @pos:	Position to start.
 *
 * Iterator created by this function should be provided to
 * mvx_seq_hash_start and mvx_seq_hash_stop as the first parameter.
 *
 * Return: Pointer to an iterator on success or ERR_PTR().
 */
struct mvx_seq_hash_it *mvx_seq_hash_start(struct device *dev, struct hlist_head *head, size_t size, loff_t pos);

/**
 * mvx_seq_hash_next() - Move iterator to the next element.
 * @v:		Pointer to an iterator.
 * @head:	Pointer to a head of a hash table.
 * @size:	Size of a hash table.
 * @pos:	Position.
 *
 * Return: Iterator which points to a new element or NULL when the table
 * is over.
 */
struct mvx_seq_hash_it *mvx_seq_hash_next(void *v, struct hlist_head *head, size_t size, loff_t *pos);

/**
 * mvx_seq_hash_stop() - Close an iterator.
 * @v:		Pointer to an iterator.
 */
void mvx_seq_hash_stop(void *v);

#endif /* _MVX_SEQ_H_ */
