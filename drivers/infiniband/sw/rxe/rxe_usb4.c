// SPDX-License-Identifier: GPL-2.0 OR Linux-OpenIB
/*
 * Auto-create RXE devices on top of thunderbolt_net interfaces.
 */

#include <linux/if_arp.h>
#include <linux/netdevice.h>
#include <linux/printk.h>
#include <linux/string.h>
#include <net/net_namespace.h>

#include "rxe.h"
#include "rxe_net.h"
#include "rxe_usb4.h"

static bool rxe_usb4_is_thunderbolt_net(struct net_device *ndev)
{
	if (ndev->type != ARPHRD_ETHER || ndev->addr_len != ETH_ALEN)
		return false;

	return str_has_prefix(ndev->name, "thunderbolt");
}

static void rxe_usb4_attach(struct net_device *ndev)
{
	struct rxe_dev *rxe;
	int err;

	if (!rxe_usb4_is_thunderbolt_net(ndev))
		return;

	rxe = rxe_get_dev_from_net(ndev);
	if (rxe) {
		ib_device_put(&rxe->ib_dev);
		return;
	}

	err = rxe_net_add("usb4rdma%d", ndev);
	if (err)
		pr_warn("rxe: failed to attach to %s (%d)\n",
			ndev->name, err);
	else
		pr_info("rxe: attached to %s as usb4rdma\n", ndev->name);
}

static int rxe_usb4_netdev_event(struct notifier_block *nb,
				 unsigned long event,
				 void *data)
{
	struct net_device *ndev = netdev_notifier_info_to_dev(data);

	(void)nb;

	if (event == NETDEV_REGISTER)
		rxe_usb4_attach(ndev);

	return NOTIFY_OK;
}

static struct notifier_block rxe_usb4_notifier = {
	.notifier_call = rxe_usb4_netdev_event,
};

int rxe_usb4_init(void)
{
	struct net_device *ndev;
	int err;

	err = register_netdevice_notifier(&rxe_usb4_notifier);
	if (err)
		return err;

	rtnl_lock();
	for_each_netdev(&init_net, ndev)
		rxe_usb4_attach(ndev);
	rtnl_unlock();

	return 0;
}

void rxe_usb4_exit(void)
{
	unregister_netdevice_notifier(&rxe_usb4_notifier);
}
