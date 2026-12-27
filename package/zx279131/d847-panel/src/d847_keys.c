// SPDX-License-Identifier: GPL-2.0-only
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>

static void __iomem *base;
static struct proc_dir_entry *entry;

static int show_keys(struct seq_file *s, void *unused)
{
	/* Requesting GPIO0.1 through pinctrl changes the D847 LED key's mux. */
	u16 a = ~readw(base + 0x14) & ~readw(base);
	u16 b = ~readw(base + 0x114) & ~readw(base + 0x100);

	seq_printf(s, "%lu\n", (a & 3) | ((b & BIT(6)) >> 4) | ((b & BIT(9)) >> 6));
	return 0;
}

static int __init keys_init(void)
{
	if (!of_machine_is_compatible("skyworth,sk-d847"))
		return -ENODEV;
	base = ioremap(0x10d10000, 0x140);
	if (!base)
		return -ENOMEM;
	entry = proc_create_single("d847_keys", 0400, NULL, show_keys);
	if (!entry) {
		iounmap(base);
		return -ENOMEM;
	}
	return 0;
}

static void __exit keys_exit(void)
{
	proc_remove(entry);
	iounmap(base);
}
module_init(keys_init);
module_exit(keys_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("SK-D847 panel button inputs");
