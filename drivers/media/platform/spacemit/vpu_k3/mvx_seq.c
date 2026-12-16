// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#include <linux/device.h>
#include <linux/seq_file.h>
#include "mvx_seq.h"

struct mvx_seq_hash_it *mvx_seq_hash_start(struct device *dev, struct hlist_head *head, size_t size, loff_t pos)
{
	struct mvx_seq_hash_it *it;
	size_t i;

	it = devm_kzalloc(dev, sizeof(*it), GFP_KERNEL);
	if (it == NULL)
		return ERR_PTR(-ENOMEM);

	it->dev = dev;
	for (i = 0; i < size; ++i) {
		it->i = i;
		hlist_for_each(it->node, &head[i])
		{
			if (pos-- == 0)
				return it;
		}
	}

	devm_kfree(dev, it);
	return NULL;
}

struct mvx_seq_hash_it *mvx_seq_hash_next(void *v, struct hlist_head *head, size_t size, loff_t *pos)
{
	struct mvx_seq_hash_it *it = v;

	++*pos;
	it->node = it->node->next;

	if (it->node != NULL)
		return it;

	do {
		++it->i;
	} while ((it->i < size) && hlist_empty(&head[it->i]));

	if (it->i == size) {
		devm_kfree(it->dev, it);
		return NULL;
	}

	it->node = head[it->i].first;
	return it;
}

void mvx_seq_hash_stop(void *v)
{
	struct mvx_seq_hash_it *it = v;

	if (it == NULL)
		return;

	devm_kfree(it->dev, it);
}
