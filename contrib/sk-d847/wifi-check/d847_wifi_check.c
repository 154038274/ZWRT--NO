// SPDX-License-Identifier: GPL-2.0-only
#include <linux/module.h>
#include <linux/of.h>
#include <linux/rtnetlink.h>
#include <net/mac80211.h>
static int __init check_wifi(void)
{
	struct net_device *dev;
	if (!of_machine_is_compatible("skyworth,sk-d847"))
		return -ENODEV;
	rtnl_lock();
	for_each_netdev(&init_net, dev) {
		struct ieee80211_vif *vif;
		struct device *parent;
		u32 flags;
		if (!dev->ieee80211_ptr || dev->ieee80211_ptr->iftype != NL80211_IFTYPE_AP)
			continue;
		parent = wiphy_dev(dev->ieee80211_ptr->wiphy);
		if (!parent || strcmp(dev_driver_string(parent), "mt7915e"))
			continue;
		vif = wdev_to_ieee80211_vif(dev->ieee80211_ptr);
		if (!vif) continue;
		flags = READ_ONCE(vif->offload_flags);
		pr_info("d847_wifi: %s encap=%d decap=%d\n", dev->name,
			!!(flags & IEEE80211_OFFLOAD_ENCAP_ENABLED),
			!!(flags & IEEE80211_OFFLOAD_DECAP_ENABLED));
	}
	rtnl_unlock();
	return 0;
}
static void __exit done(void) {}
module_init(check_wifi);
module_exit(done);
MODULE_DESCRIPTION("Read D847 mt7915e mac80211 AP offload flags");
MODULE_LICENSE("GPL");
