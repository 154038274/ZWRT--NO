#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <net/netfilter/nf_conntrack.h>
#include <net/net_namespace.h>

struct flow_counts {
	unsigned int hw, sw;
};

static DEFINE_MUTEX(sample_lock);
static struct flow_counts sample;
static unsigned long sampled;
static bool valid;
static struct proc_dir_entry *entry;

static int count_only(struct nf_conn *ct, void *data)
{
	struct flow_counts *counts = data;
	unsigned long status = READ_ONCE(ct->status);

	if (!(status & IPS_DYING)) {
		if (status & IPS_HW_OFFLOAD)
			counts->hw++;
		else if (status & IPS_OFFLOAD)
			counts->sw++;
	}
	/* The iterator deletes a connection on a nonzero return. */
	return 0;
}

static int counters_show(struct seq_file *seq, void *unused)
{
	struct nf_ct_iter_data args = { .net = &init_net, .data = &sample };

	mutex_lock(&sample_lock);
	if (!valid || time_after_eq(jiffies, sampled + HZ)) {
		sample = (struct flow_counts){};
		nf_ct_iterate_cleanup_net(count_only, &args);
		sampled = jiffies;
		valid = true;
	}
	seq_printf(seq, "%u %u\n", sample.hw, sample.sw);
	mutex_unlock(&sample_lock);
	return 0;
}

static int __init counters_init(void)
{
	if (!of_machine_is_compatible("skyworth,sk-d847"))
		return -ENODEV;
	entry = proc_create_single("d847_flowstats", 0444, NULL, counters_show);
	return entry ? 0 : -ENOMEM;
}

static void __exit counters_exit(void)
{
	proc_remove(entry);
}

module_init(counters_init);
module_exit(counters_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("SK-D847 hardware and software offloaded connection counters");
