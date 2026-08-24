// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2020-2025, Renesas Electronics Corporation.
 */

#include <asm/io.h>
#include <dm.h>
#include <linux/delay.h>
#include <mailbox-uclass.h>

#define IICR		0x0	/* remote-to-us doorbell */
#define EICR		0x4	/* us-to-remote doorbell */
#define IIR		BIT(0)

struct mfis_priv {
	void __iomem	*base;
};

static int mfis_send(struct mbox_chan *chan, const void *data)
{
	struct mfis_priv *mfis = dev_get_priv(chan->dev);

	writel(IIR, mfis->base + EICR);

	/* Give the remote side some time. */
	mdelay(1);

	writel(0, mfis->base + EICR);

	return 0;
}

static int mfis_recv(struct mbox_chan *chan, void *data)
{
	struct mfis_priv *mfis = dev_get_priv(chan->dev);

	if (!(readl(mfis->base + IICR) & IIR))
		return -ENODATA;

	/* Consume the doorbell, or it fires as a spurious interrupt later */
	writel(0, mfis->base + IICR);

	return 0;
}

static const struct mbox_ops mfis_mbox_ops = {
	.send		= mfis_send,
	.recv		= mfis_recv,
};

static int mfis_mbox_probe(struct udevice *dev)
{
	struct mfis_priv *mbox = dev_get_priv(dev);

	mbox->base = dev_read_addr_index_ptr(dev, 0);
	if (!mbox->base)
		return -ENODEV;

	return 0;
}

static const struct udevice_id mfis_mbox_of_match[] = {
	{ .compatible = "renesas,mfis-mbox", },
	{},
};

U_BOOT_DRIVER(renesas_mfis) = {
	.name		= "renesas-mfis",
	.id		= UCLASS_MAILBOX,
	.of_match	= mfis_mbox_of_match,
	.probe		= mfis_mbox_probe,
	.priv_auto	= sizeof(struct mfis_priv),
	.ops		= &mfis_mbox_ops,
};
