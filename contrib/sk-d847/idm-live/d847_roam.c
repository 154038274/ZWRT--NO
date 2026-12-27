// SPDX-License-Identifier: GPL-2.0-only
#include <linux/etherdevice.h>
#include <linux/if_bridge.h>
#include <linux/module.h>
#include <linux/netfilter.h>
#include <linux/of.h>
#include <linux/rtnetlink.h>
#include <linux/rhashtable.h>
#include <net/netfilter/nf_flow_table.h>
#include <net/switchdev.h>

struct move_event {
	struct work_struct work;
	u8 addr[ETH_ALEN];
	int ifindex;
};

static struct workqueue_struct *roam_wq;
static atomic_t events = ATOMIC_INIT(0);
static atomic_t retired = ATOMIC_INIT(0);

static void retire_old_path(struct nf_flowtable *ft, int old, const u8 *addr)
{
	struct flow_offload_tuple_rhash *th;
	struct rhashtable_iter iter;

	rhashtable_walk_enter(&ft->rhashtable, &iter);
	rhashtable_walk_start(&iter);
	while ((th = rhashtable_walk_next(&iter))) {
		struct flow_offload *flow;
		int dir;

		if (IS_ERR(th)) {
			if (PTR_ERR(th) == -EAGAIN)
				continue;
			break;
		}
		if (th->tuple.dir != FLOW_OFFLOAD_DIR_ORIGINAL)
			continue;
		flow = container_of(th, struct flow_offload, tuplehash[0]);
		if (test_bit(NF_FLOW_TEARDOWN, &flow->flags))
			continue;
		for (dir = 0; dir < FLOW_OFFLOAD_DIR_MAX; dir++) {
			const struct flow_offload_tuple *t = &flow->tuplehash[dir].tuple;

			if (t->xmit_type != FLOW_OFFLOAD_XMIT_DIRECT ||
			    t->out.ifidx != old || !ether_addr_equal(t->out.h_dest, addr))
				continue;
			flow_offload_teardown(flow);
			atomic_inc(&retired);
			break;
		}
	}
	rhashtable_walk_stop(&iter);
	rhashtable_walk_exit(&iter);
}

static void check_move(struct work_struct *work)
{
	struct move_event *ev = container_of(work, struct move_event, work);
	struct net_device *dev, *br, *old;
	const struct nf_hook_entries *hooks;
	struct nf_hook_ops **ops;
	int i, before;

	rtnl_lock();
	dev = __dev_get_by_index(&init_net, ev->ifindex);
	if (!dev || !dev->ieee80211_ptr || !netif_running(dev))
		goto out;
	br = netdev_master_upper_dev_get(dev);
	if (!br || !netif_is_bridge_master(br) || br_fdb_find_port(br, ev->addr, 0) != dev)
		goto out;
	old = __dev_get_by_name(&init_net, !strcmp(dev->name, "phy0-ap0") ?
				"phy1-ap0" : "phy0-ap0");
	if (!old || !old->ieee80211_ptr || netdev_master_upper_dev_get(old) != br)
		goto out;
	before = atomic_read(&retired);
	rcu_read_lock();
	hooks = rcu_dereference(old->nf_hooks_ingress);
	if (hooks) {
		ops = nf_hook_entries_get_hook_ops(hooks);
		for (i = 0; i < hooks->num_hook_entries; i++) {
			const struct nf_hook_ops *op = READ_ONCE(ops[i]);

			if (op->hook_ops_type == NF_HOOK_OP_NFT_FT && op->priv)
				retire_old_path(op->priv, old->ifindex, ev->addr);
		}
	}
	rcu_read_unlock();
	if (atomic_read(&retired) != before)
		pr_info("d847_roam: %s to %s retired %d stale flows\n",
			old->name, dev->name, atomic_read(&retired) - before);
out:
	rtnl_unlock();
	kfree(ev);
}

static int fdb_event(struct notifier_block *nb, unsigned long event, void *data)
{
	const struct switchdev_notifier_fdb_info *fdb = data;
	struct net_device *dev;
	struct move_event *ev;

	if (event != SWITCHDEV_FDB_ADD_TO_DEVICE)
		return NOTIFY_DONE;
	dev = switchdev_notifier_info_to_dev(&fdb->info);
	if (!net_eq(dev_net(dev), &init_net) || !dev->ieee80211_ptr || fdb->vid ||
	    fdb->is_local || !is_valid_ether_addr(fdb->addr) ||
	    (strcmp(dev->name, "phy0-ap0") && strcmp(dev->name, "phy1-ap0")))
		return NOTIFY_DONE;
	ev = kmalloc(sizeof(*ev), GFP_ATOMIC);
	if (!ev)
		return NOTIFY_DONE;
	INIT_WORK(&ev->work, check_move);
	ev->ifindex = dev->ifindex;
	ether_addr_copy(ev->addr, fdb->addr);
	atomic_inc(&events);
	queue_work(roam_wq, &ev->work);
	return NOTIFY_DONE;
}

static struct notifier_block listener = { .notifier_call = fdb_event };

static int __init d847_roam_init(void)
{
	int ret;

	if (!of_machine_is_compatible("skyworth,sk-d847"))
		return -ENODEV;
	roam_wq = alloc_ordered_workqueue("d847_roam", 0);
	if (!roam_wq)
		return -ENOMEM;
	ret = register_switchdev_notifier(&listener);
	if (ret)
		destroy_workqueue(roam_wq);
	return ret;
}

static void __exit d847_roam_exit(void)
{
	unregister_switchdev_notifier(&listener);
	destroy_workqueue(roam_wq);
	pr_info("d847_roam: events=%d retired=%d\n", atomic_read(&events),
		atomic_read(&retired));
}
module_init(d847_roam_init);
module_exit(d847_roam_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("SK-D847 retire stale wireless flow paths on bridge FDB moves");
